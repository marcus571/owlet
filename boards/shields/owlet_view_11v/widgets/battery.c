#include <lvgl.h>
#include <stdio.h>
#include "battery.h"
#include "../assets/custom_fonts.h"

LV_IMG_DECLARE(battery);
LV_IMG_DECLARE(battery_mask);

void draw_battery_status(lv_obj_t *canvas, const struct status_state *state) {
	char t[8];
	snprintf(t, sizeof(t), "%u%%", state->battery);
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	lv_draw_img_dsc_t idsc; lv_draw_img_dsc_init(&idsc);
	/* 横放电池：原始图标竖屏看即横向，t[4,24] u[12,57]，宽45 */
	lv_canvas_draw_img(canvas, 135, 12, &battery, &idsc);
	lv_canvas_draw_img(canvas, 138, 18, &battery_mask, &idsc);
	int fillw = 36 * state->battery / 100;
	if (fillw < 36) {
		lv_draw_rect_dsc_t bg; init_rect_dsc(&bg, LVGL_BACKGROUND);
		lv_canvas_draw_rect(canvas, 138, 18, 14, 36 - fillw, &bg);
	}
	lv_draw_label_dsc_t label;
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	int w = 0;
	for (const char *p = t; *p; p++) w += owlet_hadv(*p);
	if (state->charging) {
		int total = 9 + 14 + w;              /* 闪电9 + 两格14 + 数字 */
		lv_coord_t bu = (lv_coord_t)(34 - total / 2);
		lv_canvas_draw_img(canvas, 116, bu, &bolt_large_rot, &idsc);
		owlet_htext(canvas, 31, (lv_coord_t)(bu + 9 + 14), t, &label);
	} else {
		owlet_htext(canvas, 31, (lv_coord_t)(34 - w / 2), t, &label);
	}
#else
	lv_draw_label_dsc_t label;
	init_label_dsc(&label, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_CENTER);
	lv_canvas_draw_text(canvas, 3, 52, 48, &label, t);
#endif
}
