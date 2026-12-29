// 充电总结屏：4 行不分栏（用时/充入/设定/健康度）。
#include <stdio.h>
#include "screen_summary.h"
#include "util.h"
#include "../assets/custom_fonts.h"

void draw_charge_summary(lv_obj_t *canvas, const struct charge_summary *s) {
	lv_draw_label_dsc_t ld;
	init_label_dsc(&ld, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);
	char t[32];
	uint32_t h = s->duration_s / 3600, m = (s->duration_s / 60) % 60;
	snprintf(t, sizeof(t), "TIME:%u:%u", (unsigned)h, (unsigned)m);
	lv_canvas_draw_text(canvas, 3, 2, 154, &ld, t);
	snprintf(t, sizeof(t), "IN:%umAh", (unsigned)s->charged_mah);
	lv_canvas_draw_text(canvas, 3, 18, 154, &ld, t);
	snprintf(t, sizeof(t), "SET:%umAh", (unsigned)s->design_mah);
	lv_canvas_draw_text(canvas, 3, 34, 154, &ld, t);
	snprintf(t, sizeof(t), "SOH:%u%%", (unsigned)s->soh);
	lv_canvas_draw_text(canvas, 3, 50, 154, &ld, t);
}
