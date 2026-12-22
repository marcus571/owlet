#include <lvgl.h>
#include <stdio.h>
#include "output.h"
#include "../assets/custom_fonts.h"

void draw_output_status(lv_obj_t *canvas, const struct status_state *state) {
	lv_draw_label_dsc_t label;
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	if (state->selected_endpoint.transport == ZMK_TRANSPORT_USB) {
		owlet_vtext(canvas, 60, 16, "USB", &label);
		owlet_vtext(canvas, 60, 34, state->usb_hid_ready ? "OK" : "--", &label);
	} else {
		owlet_vtext(canvas, 60, 12, "BT", &label);
		char p[12]; snprintf(p, sizeof(p), "%d", state->active_profile_index + 1);
		owlet_vtext(canvas, 60, 28, p, &label);
		owlet_vtext(canvas, 60, 44, state->active_profile_connected ? "OK" : "--", &label);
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
