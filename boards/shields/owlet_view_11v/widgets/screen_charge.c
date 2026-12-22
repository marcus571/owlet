#include <stdio.h>
#include <lvgl.h>
#include "screen_charge.h"
#include "../assets/custom_fonts.h"

static void fmt_time_min(char *buf, size_t n, uint16_t min) {
	if (min == 0xFFFF) snprintf(buf, n, "--");
	else snprintf(buf, n, "%uh%02um", min / 60, min % 60);
}

void draw_charge_screen(lv_obj_t *canvas, struct owlet_charger_state_changed *s) {
	lv_draw_label_dsc_t label;
	char lines[8][24];
	char t[16];
	fmt_time_min(t, sizeof(t), s->time_to_full_min);
	snprintf(lines[0], 24, "TIME:%s", t);
	snprintf(lines[1], 24, "IN:%umA", s->iindpm_ma);
	snprintf(lines[2], 24, "CHG:%umA", s->ichg_ma);
	snprintf(lines[3], 24, "VBUS:%umV", s->vbus_mv);
	snprintf(lines[4], 24, "VBAT:%umV", s->vbat_mv);
	snprintf(lines[5], 24, "VSYS:%umV", s->vsys_mv);
	if (s->temp_valid) snprintf(lines[6], 24, "T:%d.%uC", s->temp_dc / 10, s->temp_dc % 10);
	else snprintf(lines[6], 24, "T:--");
	snprintf(lines[7], 24, "%s%s%s", s->pg ? "PG" : "--", s->vdpm ? " D" : "", s->therm ? " T" : "");
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	for (int i = 0; i < 8; i++) {
		lv_canvas_draw_text(canvas, 2, 60 - i * 8, 158, &label, lines[i]);
	}
#else
	init_label_dsc(&label, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);
	for (int i = 0; i < 8; i++) {
		lv_canvas_draw_text(canvas, 3, 2 + i * 8, 154, &label, lines[i]);
	}
#endif
}
