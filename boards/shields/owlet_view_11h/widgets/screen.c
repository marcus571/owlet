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
#include "screen_diag.h"
#include "screen_summary.h"
#include "owlet_charger_event.h"
#include "owlet_gauge_bq27441.h"

static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);
static struct owlet_charger_state_changed current_charger_state = {0};
static struct charge_summary summary = {0};
static uint8_t prev_chrg_stat = 0;

static void draw_separator(lv_obj_t *canvas) {
	lv_draw_rect_dsc_t dsc;
	init_rect_dsc(&dsc, LVGL_FOREGROUND);
	lv_canvas_draw_rect(canvas, 53, 4, 1, 61, &dsc);
	lv_canvas_draw_rect(canvas, 106, 4, 1, 61, &dsc);
}

static void draw_all(lv_obj_t *widget_obj, struct zmk_widget_screen *w) {
	lv_obj_t *c = lv_obj_get_child(widget_obj, 0);
	fill_background(c);
	if (w->current_screen == SCREEN_0) {
		draw_battery_status(c, &w->state);
		draw_output_status(c, &w->state);
		draw_layer_status(c, &w->state);
		draw_separator(c);
	} else if (w->current_screen == SCREEN_1) {
		draw_charge_screen(c, &current_charger_state);
	} else if (w->current_screen == SCREEN_2) {
		draw_diag(c);
	} else {
		draw_charge_summary(c, &summary);
	}
	lv_obj_invalidate(widget_obj);
}

static void swap_work_handler(struct k_work *work) {
	struct zmk_widget_screen *w;
	SYS_SLIST_FOR_EACH_CONTAINER(&widgets, w, node) {
		w->current_screen = (enum screen_id)((w->current_screen + 1) % 4);
		w->user_override = true;
		draw_all(w->obj, w);
	}
}
static K_WORK_DEFINE(swap_work, swap_work_handler);
void zmk_widget_screen_toggle(void) { k_work_submit_to_queue(zmk_display_work_q(), &swap_work); }

static void latch_summary(const struct owlet_charger_state_changed *s) {
	summary.duration_s = s->charge_duration_s;
	summary.charged_mah = s->charged_mah;
	summary.design_mah =
#if IS_ENABLED(CONFIG_OWLET_GAUGE_BQ27441)
		owlet_gauge_bq27441_design();
#else
		0;
#endif
	summary.soh =
#if IS_ENABLED(CONFIG_OWLET_GAUGE_BQ27441)
		owlet_gauge_bq27441_soh();
#else
		0;
#endif
}

static void charger_status_update_cb(struct owlet_charger_state_changed state) {
	current_charger_state = state;
	struct zmk_widget_screen *w;
	if (state.is_charging) {
		bool just_full = (state.chrg_stat == 3 && prev_chrg_stat != 3);
		if (just_full) latch_summary(&state);
		SYS_SLIST_FOR_EACH_CONTAINER(&widgets, w, node) {
			if (!w->user_override)
				w->current_screen = (state.chrg_stat == 3) ? SCREEN_3 : SCREEN_1;
			draw_all(w->obj, w);
		}
	} else {
		SYS_SLIST_FOR_EACH_CONTAINER(&widgets, w, node) {
			w->user_override = false; w->current_screen = SCREEN_0; draw_all(w->obj, w);
		}
	}
	prev_chrg_stat = state.chrg_stat;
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
