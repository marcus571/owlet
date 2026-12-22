#include <lvgl.h>
#include <stdio.h>
#include "output.h"
#include "../assets/custom_fonts.h"

void draw_output_status(lv_obj_t *canvas, const struct status_state *state) {
	lv_draw_label_dsc_t label;
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	if (state->selected_endpoint.transport == ZMK_TRANSPORT_USB) {
		lv_canvas_draw_text(canvas, 58, 59, 100, &label, "USB");
		lv_canvas_draw_text(canvas, 80, 59, 60, &label, state->usb_hid_ready ? "OK" : "--");
	} else {
		lv_canvas_draw_text(canvas, 58, 59, 100, &label, "BT");
		char p[12]; snprintf(p, sizeof(p), "%d", state->active_profile_index + 1);
		lv_canvas_draw_text(canvas, 58, 47, 100, &label, p);
		lv_canvas_draw_text(canvas, 80, 59, 60, &label, state->active_profile_connected ? "OK" : "--");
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
