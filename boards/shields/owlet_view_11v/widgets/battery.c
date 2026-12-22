#include <lvgl.h>
#include <stdio.h>
#include "battery.h"
#include "../assets/custom_fonts.h"

void draw_battery_status(lv_obj_t *canvas, const struct status_state *state) {
	lv_draw_rect_dsc_t fg; init_rect_dsc(&fg, LVGL_FOREGROUND);
	lv_draw_rect_dsc_t bg; init_rect_dsc(&bg, LVGL_BACKGROUND);
	lv_draw_label_dsc_t label;
	char t[8];
	snprintf(t, sizeof(t), "%u%%", state->battery);
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	lv_canvas_draw_rect(canvas, 6, 27, 36, 20, &fg);
	lv_canvas_draw_rect(canvas, 8, 29, 32, 16, &bg);
	int fillw = 32 * state->battery / 100;
	if (fillw > 0) lv_canvas_draw_rect(canvas, 8, 29, fillw, 16, &fg);
	lv_canvas_draw_text(canvas, 10, 19, 150, &label, t);
#else
	init_label_dsc(&label, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_CENTER);
	lv_canvas_draw_text(canvas, 3, 52, 48, &label, t);
#endif
}
