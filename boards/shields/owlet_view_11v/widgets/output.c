#include <lvgl.h>
#include <stdio.h>
#include "output.h"
#include "../assets/custom_fonts.h"

#define DOT_COUNT 5
#define DOT_SIZE  5
#define DOT_GAP   4

#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
static void draw_device_dots_v(lv_obj_t *canvas, const struct status_state *state, lv_coord_t t) {
	int total_w = DOT_COUNT * DOT_SIZE + (DOT_COUNT - 1) * DOT_GAP;
	lv_coord_t u0 = (lv_coord_t)(34 - total_w / 2);
	lv_coord_t x = (lv_coord_t)(159 - t - DOT_SIZE);
	lv_draw_rect_dsc_t fg; init_rect_dsc(&fg, LVGL_FOREGROUND);
	lv_draw_rect_dsc_t bg; init_rect_dsc(&bg, LVGL_BACKGROUND);
	for (int i = 0; i < DOT_COUNT; i++) {
		lv_coord_t u = (lv_coord_t)(u0 + i * (DOT_SIZE + DOT_GAP));
		lv_canvas_draw_rect(canvas, x, u, DOT_SIZE, DOT_SIZE, &fg);
		bool active = (i == state->active_profile_index) && state->active_profile_connected;
		if (!active) lv_canvas_draw_rect(canvas, x + 1, u + 1, DOT_SIZE - 2, DOT_SIZE - 2, &bg);
	}
}
#endif

void draw_output_status(lv_obj_t *canvas, const struct status_state *state) {
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	lv_draw_img_dsc_t idsc; lv_draw_img_dsc_init(&idsc);
	const lv_img_dsc_t *bt = state->active_profile_connected ? &bt_large_connected_rot
		: (state->active_profile_bonded ? &bt_large_disconnected_rot : &bt_large_searching_rot);
	if (state->usb_hid_ready) {
		lv_canvas_draw_img(canvas, 71, 30, bt, &idsc);        /* 蓝牙 t[60,88] u[30,54] */
		lv_canvas_draw_img(canvas, 75, 15, &usb_rot, &idsc);  /* USB竖 t[64,84] u[15,26] 在蓝牙左 */
		draw_device_dots_v(canvas, state, 96);
	} else {
		lv_canvas_draw_img(canvas, 69, 22, bt, &idsc);        /* 蓝牙居中 t[62,90] */
		draw_device_dots_v(canvas, state, 98);
	}
#else
	(void)state;
#endif
}
