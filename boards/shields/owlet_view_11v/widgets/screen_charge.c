#include <stdio.h>
#include <lvgl.h>
#include "screen_charge.h"
#include "util.h"
#include "../assets/custom_fonts.h"

static const char *vbus_name(uint8_t s) {
	switch (s) { case 1: return "SDP"; case 2: return "CDP"; case 3: return "DCP"; default: return "UNK"; }
}
static const char *chrg_name(uint8_t s) {
	switch (s) { case 1: return "PRE"; case 2: return "FST"; case 3: return "FULL"; default: return "IDLE"; }
}

void draw_charge_screen(lv_obj_t *canvas, const struct owlet_charger_state_changed *s) {
	lv_draw_label_dsc_t label;
	char lines[8][16];
	uint32_t sec = s->charge_duration_s;
	snprintf(lines[0], 16, "T:%u:%02u", (unsigned)(sec / 3600), (unsigned)((sec % 3600) / 60));
	snprintf(lines[1], 16, "I:%umA", s->ibat_ma);
	snprintf(lines[2], 16, "Is:%umA", s->ichg_ma);
	snprintf(lines[3], 16, "Vb:%u", s->battery_voltage_mv);
	snprintf(lines[4], 16, "SOC:%u%%", s->battery_soc);
	snprintf(lines[5], 16, "mAh:%u", (unsigned)s->charged_mah);
	if (s->battery_temp_dc == INT16_MIN) {
		snprintf(lines[6], 16, "C:--");
	} else {
		int d = s->battery_temp_dc; int neg = d < 0; int a = neg ? -d : d;
		snprintf(lines[6], 16, "C:%s%d.%u%s", neg ? "-" : "", a / 10, a % 10, s->therm_stat ? "*" : "");
	}
	snprintf(lines[7], 16, "%s %s", vbus_name(s->vbus_stat), chrg_name(s->chrg_stat));
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	for (int i = 0; i < 8; i++) owlet_htext(canvas, 8 + i * 18, 2, lines[i], &label);
#else
	init_label_dsc(&label, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);
	for (int i = 0; i < 8; i++) lv_canvas_draw_text(canvas, 3, 2 + i * 8, 154, &label, lines[i]);
#endif
}
