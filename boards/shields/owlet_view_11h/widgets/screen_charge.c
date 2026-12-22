// 充电屏 4 行×2 栏
// 2026-12-22：PORT→输入类型+充电状态；TIME 统一 h:mm 分钟去前导零；
// 左栏加宽2px：分隔线79→81，左max_w76→78，右栏x83→85/max_w76→74。
#include "screen_charge.h"
#include "util.h"
#include "../assets/custom_fonts.h"
#include <stdio.h>
#include <stdint.h>

static void fmt_current(char *buf, size_t n, uint16_t ma) {
	if (ma < 1000) snprintf(buf, n, "%umA", ma);
	else snprintf(buf, n, "%u.%uA", ma / 1000, (ma % 1000) / 100);
}
static const char *chrg_name(uint8_t c) {
	switch (c) { case 1: return "PRE"; case 2: return "FST"; case 3: return "FULL"; default: return "IDLE"; }
}

void draw_charge_screen(lv_obj_t *canvas, const struct owlet_charger_state_changed *s) {
	lv_draw_label_dsc_t ld;
	init_label_dsc(&ld, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);
	char t[32], cur[16];

	lv_draw_rect_dsc_t line; init_rect_dsc(&line, LVGL_FOREGROUND);
	lv_canvas_draw_rect(canvas, 81, 2, 1, 64, &line);

	const char *port = "UNK";
	if (s->vbus_stat == 1) port = "USB";
	else if (s->vbus_stat == 2) port = "USBH";
	else if (s->vbus_stat == 3) port = "CHG";
	snprintf(t, sizeof(t), "%s %s", port, chrg_name(s->chrg_stat));
	lv_canvas_draw_text(canvas, 3, 2, 78, &ld, t);

	fmt_current(cur, sizeof(cur), s->ichg_ma);
	snprintf(t, sizeof(t), "ISET:%s", cur);
	lv_canvas_draw_text(canvas, 3, 18, 78, &ld, t);

	fmt_current(cur, sizeof(cur), s->ibat_ma);
	snprintf(t, sizeof(t), "ICHG:%s", cur);
	lv_canvas_draw_text(canvas, 3, 34, 78, &ld, t);

	if (s->battery_temp_dc == INT16_MIN) {
		snprintf(t, sizeof(t), "TEMP:--C");
	} else if (s->battery_temp_dc >= (int16_t)(CONFIG_OWLET_CHARGER_OVHT_C * 10)) {
		snprintf(t, sizeof(t), "TEMP:OVHT");
	} else {
		int v = (int)s->battery_temp_dc;
		if (v < 0) snprintf(t, sizeof(t), "TEMP:-%d.%dC", (-v) / 10, (-v) % 10);
		else snprintf(t, sizeof(t), "TEMP:%d.%dC", v / 10, v % 10);
	}
	lv_canvas_draw_text(canvas, 3, 50, 78, &ld, t);

	snprintf(t, sizeof(t), "SOC:%u%%", s->battery_soc);
	lv_canvas_draw_text(canvas, 85, 2, 74, &ld, t);

	snprintf(t, sizeof(t), "mAh:%u", (unsigned)s->charged_mah);
	lv_canvas_draw_text(canvas, 85, 18, 74, &ld, t);

	snprintf(t, sizeof(t), "VBAT:%u.%02uV", s->battery_voltage_mv / 1000, (s->battery_voltage_mv % 1000) / 10);
	lv_canvas_draw_text(canvas, 85, 34, 74, &ld, t);

	uint32_t sec = s->charge_duration_s, h = sec / 3600, m = (sec / 60) % 60;
	snprintf(t, sizeof(t), "TIME:%u:%u", (unsigned)h, (unsigned)m);
	lv_canvas_draw_text(canvas, 85, 50, 74, &ld, t);
}
