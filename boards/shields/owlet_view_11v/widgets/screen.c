// 2026-12-22：竖屏旋转改为按 1bit 打包操作（LV_COLOR_DEPTH=1，TRUE_COLOR 每像素1bit）。
// 修复"半幅内容+半幅反相图标"：旧版按每像素1字节读写导致 stride 错位/越界。
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/battery.h>
#include <zmk/ble.h>
#include <zmk/display.h>
#include <zmk/endpoints.h>
#include <zmk/keymap.h>
#include <zmk/usb.h>
#include "battery.h"
#include "layer.h"
#include "output.h"
#include "screen.h"
#include "screen_charge.h"
#include "owlet_charger_event.h"

static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);
static struct owlet_charger_state_changed current_charger_state = {0};

static void draw_separator(lv_obj_t *canvas) {
	lv_draw_rect_dsc_t dsc;
	init_rect_dsc(&dsc, LVGL_FOREGROUND);
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	lv_canvas_draw_rect(canvas, 4, 66, 60, 1, &dsc);
	lv_canvas_draw_rect(canvas, 4, 126, 60, 1, &dsc);
#else
	lv_canvas_draw_rect(canvas, 53, 4, 1, 61, &dsc);
	lv_canvas_draw_rect(canvas, 106, 4, 1, 61, &dsc);
#endif
}

#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
/* 1-bit 打包读写：stride=(w+7)/8，MSB-first */
#define SRC_STRIDE ((LAYOUT_W + 7) / 8)
#define DST_STRIDE ((SCREEN_CANVAS_W + 7) / 8)
static inline int src_bit(const uint8_t *s, int sx, int sy) {
	return (s[sy * SRC_STRIDE + (sx >> 3)] >> (7 - (sx & 7))) & 1;
}
static inline void dst_bit(uint8_t *d, int x, int y, int v) {
	int idx = y * DST_STRIDE + (x >> 3);
	uint8_t mask = (uint8_t)(1u << (7 - (x & 7)));
	if (v) d[idx] |= mask; else d[idx] &= (uint8_t)~mask;
}
/* 顺时针90°：横屏左=竖屏上。dst 160x68, src 68x160 */
static void rotate_cw(lv_obj_t *dst, lv_obj_t *src) {
	const uint8_t *s = (const uint8_t *)lv_canvas_get_img(src)->data;
	uint8_t *d = (uint8_t *)lv_canvas_get_img(dst)->data;
	for (int x = 0; x < SCREEN_CANVAS_W; x++)
		for (int y = 0; y < SCREEN_CANVAS_H; y++)
			dst_bit(d, x, y, src_bit(s, y, LAYOUT_H - 1 - x));
}
/* 备用逆时针90° */
static void rotate_ccw(lv_obj_t *dst, lv_obj_t *src) {
	const uint8_t *s = (const uint8_t *)lv_canvas_get_img(src)->data;
	uint8_t *d = (uint8_t *)lv_canvas_get_img(dst)->data;
	for (int x = 0; x < SCREEN_CANVAS_W; x++)
		for (int y = 0; y < SCREEN_CANVAS_H; y++)
			dst_bit(d, x, y, src_bit(s, LAYOUT_W - 1 - y, x));
}
#endif

static void draw_all(lv_obj_t *widget_obj, struct zmk_widget_screen *w) {
	lv_obj_t *vis = lv_obj_get_child(widget_obj, 0);
	lv_obj_t *t = vis;
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	t = w->vcanvas;
#endif
	fill_background(t);
	if (w->current_screen == SCREEN_0) {
		draw_battery_status(t, &w->state);
		draw_output_status(t, &w->state);
		draw_layer_status(t, &w->state);
		draw_separator(t);
	} else {
		draw_charge_screen(t, &current_charger_state);
	}
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	rotate_cw(vis, t);   /* 方向反改 rotate_ccw(vis, t); */
#endif
	lv_obj_invalidate(widget_obj);
}

static void swap_work_handler(struct k_work *work) {
	struct zmk_widget_screen *w;
	SYS_SLIST_FOR_EACH_CONTAINER(&widgets, w, node) {
		w->current_screen = (w->current_screen == SCREEN_0) ? SCREEN_1 : SCREEN_0;
		w->user_override = (w->current_screen == SCREEN_0 && current_charger_state.is_charging);
		draw_all(w->obj, w);
	}
}
static K_WORK_DEFINE(swap_work, swap_work_handler);
void zmk_widget_screen_toggle(void) { k_work_submit_to_queue(zmk_display_work_q(), &swap_work); }

static void charger_status_update_cb(struct owlet_charger_state_changed state) {
	current_charger_state = state;
	struct zmk_widget_screen *w;
	if (state.is_charging) {
		SYS_SLIST_FOR_EACH_CONTAINER(&widgets, w, node) {
			if (!w->user_override) w->current_screen = SCREEN_1;
			draw_all(w->obj, w);
		}
	} else {
		SYS_SLIST_FOR_EACH_CONTAINER(&widgets, w, node) {
			w->user_override = false; w->current_screen = SCREEN_0; draw_all(w->obj, w);
		}
	}
}
static struct owlet_charger_state_changed charger_status_get_state(const zmk_event_t *eh) {
	struct owlet_charger_state_changed empty = {0};
	if (!eh) return empty;
	const struct owlet_charger_state_changed *ev = as_owlet_charger_state_changed(eh);
	return ev ? *ev : empty;
}
ZMK_DISPLAY_WIDGET_LISTENER(widget_charger_status, struct owlet_charger_state_changed, charger_status_update_cb, charger_status_get_state);
ZMK_SUBSCRIPTION(widget_charger_status, owlet_charger_state_changed);

static void set_battery_status(struct zmk_widget_screen *w, struct battery_status_state s) {
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
	w->state.charging = s.usb_present;
#endif
	w->state.battery = s.level;
	draw_all(w->obj, w);
}
static void battery_status_update_cb(struct battery_status_state s) {
	struct zmk_widget_screen *w;
	SYS_SLIST_FOR_EACH_CONTAINER(&widgets, w, node) set_battery_status(w, s);
}
static struct battery_status_state battery_status_get_state(const zmk_event_t *eh) {
	const struct zmk_battery_state_changed *ev = as_zmk_battery_state_changed(eh);
	uint8_t level = ev ? ev->state_of_charge : zmk_battery_state_of_charge();
	return (struct battery_status_state){ .level = level,
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
		.usb_present = zmk_usb_is_powered(),
#endif
	};
}
ZMK_DISPLAY_WIDGET_LISTENER(widget_battery_status, struct battery_status_state, battery_status_update_cb, battery_status_get_state);
ZMK_SUBSCRIPTION(widget_battery_status, zmk_battery_state_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(widget_battery_status, zmk_usb_conn_state_changed);
#endif

static void set_layer_status(struct zmk_widget_screen *w, struct layer_status_state s) {
	w->state.layer_index = s.index; w->state.layer_mask = s.layer_mask; draw_all(w->obj, w);
}
static void layer_status_update_cb(struct layer_status_state s) {
	struct zmk_widget_screen *w;
	SYS_SLIST_FOR_EACH_CONTAINER(&widgets, w, node) set_layer_status(w, s);
}
static struct layer_status_state layer_status_get_state(const zmk_event_t *eh) {
	uint8_t index = zmk_keymap_highest_layer_active();
	uint32_t mask = zmk_keymap_layer_state();
	mask |= (1U << zmk_keymap_layer_default()); mask |= (1U << index);
	return (struct layer_status_state){ .index = index, .layer_mask = mask };
}
ZMK_DISPLAY_WIDGET_LISTENER(widget_layer_status, struct layer_status_state, layer_status_update_cb, layer_status_get_state);
ZMK_SUBSCRIPTION(widget_layer_status, zmk_layer_state_changed);

static void set_output_status(struct zmk_widget_screen *w, const struct output_status_state *s) {
	w->state.selected_endpoint = s->selected_endpoint;
	w->state.active_profile_index = s->active_profile_index;
	w->state.active_profile_connected = s->active_profile_connected;
	w->state.active_profile_bonded = s->active_profile_bonded;
	w->state.usb_hid_ready = s->usb_hid_ready;
	draw_all(w->obj, w);
}
static void output_status_update_cb(struct output_status_state s) {
	struct zmk_widget_screen *w;
	SYS_SLIST_FOR_EACH_CONTAINER(&widgets, w, node) set_output_status(w, &s);
}
static struct output_status_state output_status_get_state(const zmk_event_t *_eh) {
	return (struct output_status_state){
		.selected_endpoint = zmk_endpoints_selected(),
		.active_profile_index = zmk_ble_active_profile_index(),
		.active_profile_connected = zmk_ble_active_profile_is_connected(),
		.active_profile_bonded = !zmk_ble_active_profile_is_open(),
		.usb_hid_ready = zmk_usb_is_hid_ready(),
	};
}
ZMK_DISPLAY_WIDGET_LISTENER(widget_output_status, struct output_status_state, output_status_update_cb, output_status_get_state);
ZMK_SUBSCRIPTION(widget_output_status, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(widget_output_status, zmk_usb_conn_state_changed);
#endif
#if defined(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(widget_output_status, zmk_ble_active_profile_changed);
#endif

int zmk_widget_screen_init(struct zmk_widget_screen *w, lv_obj_t *parent) {
	w->obj = lv_obj_create(parent);
	lv_obj_set_size(w->obj, SCREEN_CANVAS_W, SCREEN_CANVAS_H);
	w->current_screen = SCREEN_0; w->user_override = false;
	lv_obj_t *canvas = lv_canvas_create(w->obj);
	lv_obj_align(canvas, LV_ALIGN_TOP_LEFT, 0, 0);
	lv_canvas_set_buffer(canvas, w->cbuf, SCREEN_CANVAS_W, SCREEN_CANVAS_H, LV_IMG_CF_TRUE_COLOR);
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	w->vcanvas = lv_canvas_create(NULL);
	lv_canvas_set_buffer(w->vcanvas, w->vbuf, LAYOUT_W, LAYOUT_H, LV_IMG_CF_TRUE_COLOR);
#endif
	sys_slist_append(&widgets, &w->node);
	widget_battery_status_init(); widget_layer_status_init(); widget_output_status_init(); widget_charger_status_init();
	struct status_state init = {0};
	uint8_t lvl = zmk_battery_state_of_charge();
	init.battery = lvl;
	init.layer_index = zmk_keymap_highest_layer_active();
	init.layer_mask = (1U << zmk_keymap_layer_default()) | (1U << init.layer_index);
	w->state = init;
	draw_all(w->obj, w);
	return 0;
}
lv_obj_t *zmk_widget_screen_obj(struct zmk_widget_screen *w) { return w->obj; }
