#include <lvgl.h>
#include <stdio.h>
#include "battery.h"
#include "../assets/custom_fonts.h"

void draw_battery_status(lv_obj_t *canvas, const struct status_state *state) {
	lv_draw_label_dsc_t label;
	char t[8];
	snprintf(t, sizeof(t), "%u%%", state->battery);
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	lv_draw_img_dsc_t idsc; lv_draw_img_dsc_init(&idsc);
	lv_canvas_draw_img(canvas, 107, 8, &battery_rot, &idsc);
	lv_canvas_draw_img(canvas, 109, 11, &battery_mask_rot, &idsc);
	int fillw = 36 * state->battery / 100;
	if (fillw < 36) {
		lv_draw_rect_dsc_t bg; init_rect_dsc(&bg, LVGL_BACKGROUND);
		lv_canvas_draw_rect(canvas, 109 + fillw, 11, 36 - fillw, 14, &bg);
	}
	owlet_vtext(canvas, 10, 34, t, &label);
#else
	init_label_dsc(&label, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_CENTER);
	lv_canvas_draw_text(canvas, 3, 52, 48, &label, t);
#endif
}
