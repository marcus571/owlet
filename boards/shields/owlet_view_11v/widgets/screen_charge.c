#include <stdio.h>
#include <lvgl.h>
#include "screen_charge.h"
#include "util.h"
#include "../assets/custom_fonts.h"

static const char *input_name(uint8_t s) {
	switch (s) { case 1: return "USB"; case 2: return "USBH"; case 3: return "CHG"; default: return "--"; }
}
static const char *chrg_name(uint8_t s) {
	switch (s) { case 1: return "PRE"; case 2: return "FST"; case 3: return "FULL"; default: return "IDLE"; }
}
static void fmt_current(char *buf, size_t n, uint16_t ma) {
	if (ma < 1000) snprintf(buf, n, "%umA", ma);
	else snprintf(buf, n, "%u.%uA", ma / 1000, (ma % 1000) / 100);
}

void draw_charge_screen(lv_obj_t *canvas, const struct owlet_charger_state_changed *s) {
	lv_draw_label_dsc_t label;
	char lines[8][20];
	char cur[12];
	snprintf(lines[0], 20, "%s %s", input_name(s->vbus_stat), chrg_name(s->chrg_stat));
	fmt_current(cur, sizeof(cur), s->ichg_ma);
	snprintf(lines[1], 20, "ISET:%s", cur);
	fmt_current(cur, sizeof(cur), s->ibat_ma);
	snprintf(lines[2], 20, "ICHG:%s", cur);
	snprintf(lines[3], 20, "SOC:%u%%", s->battery_soc);
	uint32_t cv = (s->battery_voltage_mv + 5) / 10;
	snprintf(lines[4], 20, "VBAT:%u.%02uV", cv / 100, cv % 100);
	if (s->battery_temp_dc == INT16_MIN) {
		snprintf(lines[5], 20, "TEMP:--");
	} else {
		int d = s->battery_temp_dc; int neg = d < 0; int a = neg ? -d : d;
		snprintf(lines[5], 20, "TEMP:%s%d.%u%c", neg ? "-" : "", a / 10, a % 10, s->therm_stat ? '*' : 'C');
	}
	snprintf(lines[6], 20, "mAh:%u", (unsigned)s->charged_mah);
	uint32_t sec = s->charge_duration_s;
	snprintf(lines[7], 20, "TIME:%u:%02u", (unsigned)(sec / 3600), (unsigned)((sec % 3600) / 60));
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	for (int i = 0; i < 8; i++) owlet_htext(canvas, 8 + i * 18, 1, lines[i], &label);
#else
	init_label_dsc(&label, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);
	for (int i = 0; i < 8; i++) lv_canvas_draw_text(canvas, 3, 2 + i * 8, 154, &label, lines[i]);
#endif
}
