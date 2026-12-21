#include <zephyr/kernel.h>
#include "output.h"
#include "../assets/custom_fonts.h"
LV_IMG_DECLARE(bt_large_connected); LV_IMG_DECLARE(bt_large_disconnected);
LV_IMG_DECLARE(bt_large_searching); LV_IMG_DECLARE(usb);

#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
#define CENTER_X 34
#define BT_Y 70
#define DOTS_Y 102
#define USB_Y 111
#else
#define CENTER_X 79
#define BT_Y 7
#define DOTS_Y 43
#define USB_Y 52
#endif
#define DOT_COUNT 5
#define DOT_SIZE 5
#define DOT_GAP 4
#define DOTS_TOTAL_W (DOT_COUNT * DOT_SIZE + (DOT_COUNT - 1) * DOT_GAP)
#define DOTS_X (CENTER_X - DOTS_TOTAL_W / 2)

static void draw_centered_img(lv_obj_t *c, const lv_img_dsc_t *img, int y) {
	lv_draw_img_dsc_t d; lv_draw_img_dsc_init(&d);
	lv_canvas_draw_img(c, CENTER_X - img->header.w / 2, y, img, &d);
}
static void draw_bt_large(lv_obj_t *c, const struct status_state *s, int y) {
	const lv_img_dsc_t *img = s->active_profile_connected ? &bt_large_connected
		: (s->active_profile_bonded ? &bt_large_disconnected : &bt_large_searching);
	draw_centered_img(c, img, y);
}
static void draw_device_dots(lv_obj_t *c, const struct status_state *s, int y) {
	for (int i = 0; i < DOT_COUNT; i++) {
		int x = DOTS_X + i * (DOT_SIZE + DOT_GAP);
		bool active = (i == s->active_profile_index) && s->active_profile_connected;
		lv_draw_rect_dsc_t fg; init_rect_dsc(&fg, LVGL_FOREGROUND);
		lv_canvas_draw_rect(c, x, y, DOT_SIZE, DOT_SIZE, &fg);
		if (!active) {
			lv_draw_rect_dsc_t bg; init_rect_dsc(&bg, LVGL_BACKGROUND);
			lv_canvas_draw_rect(c, x + 1, y + 1, DOT_SIZE - 2, DOT_SIZE - 2, &bg);
		}
	}
}
void draw_output_status(lv_obj_t *c, const struct status_state *s) {
	if (s->usb_hid_ready) {
		draw_bt_large(c, s, BT_Y); draw_device_dots(c, s, DOTS_Y); draw_centered_img(c, &usb, USB_Y);
	} else {
		draw_bt_large(c, s, BT_Y); draw_device_dots(c, s, DOTS_Y);
	}
}
