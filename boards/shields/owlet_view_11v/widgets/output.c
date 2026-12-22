#include <lvgl.h>
#include <stdio.h>
#include "output.h"
#include "../assets/custom_fonts.h"

void draw_output_status(lv_obj_t *canvas, const struct status_state *state) {
	lv_draw_label_dsc_t label;
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	lv_draw_img_dsc_t idsc; lv_draw_img_dsc_init(&idsc);
	if (state->selected_endpoint.transport == ZMK_TRANSPORT_USB) {
		lv_canvas_draw_img(canvas, 72, 10, &usb_rot, &idsc);
		owlet_vtext(canvas, 72, 38, state->usb_hid_ready ? "OK" : "--", &label);
	} else {
		const lv_img_dsc_t *bt = state->active_profile_connected ? &bt_large_connected_rot
			: (state->active_profile_bonded ? &bt_large_disconnected_rot : &bt_large_searching_rot);
		lv_canvas_draw_img(canvas, 62, 6, bt, &idsc);
		char p[12]; snprintf(p, sizeof(p), "%d", state->active_profile_index + 1);
		owlet_vtext(canvas, 70, 36, p, &label);
		owlet_vtext(canvas, 70, 48, state->active_profile_connected ? "OK" : "--", &label);
	}
#else
	init_label_dsc(&label, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_CENTER);
	if (state->selected_endpoint.transport == ZMK_TRANSPORT_USB) {
		lv_canvas_draw_text(canvas, 56, 20, 48, &label, "USB");
	} else {
		char p[12]; snprintf(p, sizeof(p), "BT%d", state->active_profile_index + 1);
		lv_canvas_draw_text(canvas, 56, 20, 48, &label, p);
		lv_canvas_draw_text(canvas, 56, 40, 48, &label, state->active_profile_connected ? "OK" : "--");
	}
#endif
}
