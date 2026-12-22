#include <lvgl.h>
#include "battery.h"
#include "../assets/custom_fonts.h"

void draw_battery_status(lv_obj_t *canvas, struct status_state *state) {
	lv_draw_rect_dsc_t fg; init_rect_dsc(&fg, LVGL_FOREGROUND);
	lv_draw_rect_dsc_t bg; init_rect_dsc(&bg, LVGL_BACKGROUND);
	lv_draw_label_dsc_t label;
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	/* 竖屏电池计：转置矩形，沿长边填充 */
	lv_canvas_draw_rect(canvas, 6, 27, 36, 20, &fg);
	lv_canvas_draw_rect(canvas, 8, 29, 32, 16, &bg);
	int fillw = 32 * state->battery / 100;
	if (fillw > 0) lv_canvas_draw_rect(canvas, 8, 29, fillw, 16, &fg);
	char t[8]; snprintf(t, sizeof(t), "%u%%", state->battery);
	lv_canvas_draw_text(canvas, 10, 19, 150, &label, t);
#else
	init_label_dsc(&label, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_CENTER);
	lv_canvas_draw_img(canvas, 16, 4, &(lv_img_dsc_t){ .header = { .always_zero=0,.w=20,.h=45,.cf=LV_IMG_CF_ALPHA_1BIT }, .data_size=135, .data=battery_img }, &(lv_draw_img_dsc_t){0});
	char t[8]; snprintf(t, sizeof(t), "%u%%", state->battery);
	lv_canvas_draw_text(canvas, 3, 52, 48, &label, t);
#endif
}
