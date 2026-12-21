#include "screen_charge.h"
#include "util.h"
#include "../assets/custom_fonts.h"
#include <stdio.h>
#include <stdint.h>

static void fmt_current(char *b, size_t n, uint16_t ma) {
	if (ma < 1000) snprintf(b, n, "%umA", ma);
	else snprintf(b, n, "%u.%uA", ma / 1000, (ma % 1000) / 100);
}

void draw_charge_screen(lv_obj_t *canvas, const struct owlet_charger_state_changed *s) {
	lv_draw_label_dsc_t ld;
	init_label_dsc(&ld, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);
	char t[32], cur[16];

#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	/* 单列 8 行，y=2..142 步长 20；超宽标签缩短 T:/V: */
	const int y[8] = {2, 22, 42, 62, 82, 102, 122, 142};
	const char *port = s->vbus_stat == 1 ? "USB" : s->vbus_stat == 2 ? "USBH" : s->vbus_stat == 3 ? "CHG" : "UNK";
	snprintf(t, sizeof(t), "PORT:%s", port); lv_canvas_draw_text(canvas, 3, y[0], 62, &ld, t);
	fmt_current(cur, sizeof(cur), s->ichg_ma); snprintf(t, sizeof(t), "ISET:%s", cur); lv_canvas_draw_text(canvas, 3, y[1], 62, &ld, t);
	fmt_current(cur, sizeof(cur), s->ibat_ma); snprintf(t, sizeof(t), "ICHG:%s", cur); lv_canvas_draw_text(canvas, 3, y[2], 62, &ld, t);
	if (s->battery_temp_dc == INT16_MIN) snprintf(t, sizeof(t), "T:--C");
	else if (s->battery_temp_dc >= (int16_t)(CONFIG_OWLET_CHARGER_OVHT_C * 10)) snprintf(t, sizeof(t), "T:OVHT");
	else { int v = s->battery_temp_dc; if (v < 0) snprintf(t, sizeof(t), "T:-%d.%dC", (-v)/10, (-v)%10); else snprintf(t, sizeof(t), "T:%d.%dC", v/10, v%10); }
	lv_canvas_draw_text(canvas, 3, y[3], 62, &ld, t);
	snprintf(t, sizeof(t), "SOC:%u%%", s->battery_soc); lv_canvas_draw_text(canvas, 3, y[4], 62, &ld, t);
	snprintf(t, sizeof(t), "mAh:%u", (unsigned)s->charged_mah); lv_canvas_draw_text(canvas, 3, y[5], 62, &ld, t);
	snprintf(t, sizeof(t), "V:%u.%02uV", s->battery_voltage_mv/1000, (s->battery_voltage_mv%1000)/10); lv_canvas_draw_text(canvas, 3, y[6], 62, &ld, t);
	uint32_t sec = s->charge_duration_s, h = sec/3600, m = (sec/60)%60;
	if (h == 0) snprintf(t, sizeof(t), "TIME:%um", (unsigned)m); else snprintf(t, sizeof(t), "TIME:%uh%um", (unsigned)h, (unsigned)m);
	lv_canvas_draw_text(canvas, 3, y[7], 62, &ld, t);
#else
	lv_draw_rect_dsc_t line; init_rect_dsc(&line, LVGL_FOREGROUND);
	lv_canvas_draw_rect(canvas, 79, 2, 1, 64, &line);
	const char *port = s->vbus_stat == 1 ? "USB" : s->vbus_stat == 2 ? "USBH" : s->vbus_stat == 3 ? "CHG" : "UNK";
	snprintf(t, sizeof(t), "PORT:%s", port); lv_canvas_draw_text(canvas, 3, 2, 76, &ld, t);
	fmt_current(cur, sizeof(cur), s->ichg_ma); snprintf(t, sizeof(t), "ISET:%s", cur); lv_canvas_draw_text(canvas, 3, 18, 76, &ld, t);
	fmt_current(cur, sizeof(cur), s->ibat_ma); snprintf(t, sizeof(t), "ICHG:%s", cur); lv_canvas_draw_text(canvas, 3, 34, 76, &ld, t);
	if (s->battery_temp_dc == INT16_MIN) snprintf(t, sizeof(t), "TEMP:--C");
	else if (s->battery_temp_dc >= (int16_t)(CONFIG_OWLET_CHARGER_OVHT_C * 10)) snprintf(t, sizeof(t), "TEMP:OVHT");
	else { int v = s->battery_temp_dc; if (v < 0) snprintf(t, sizeof(t), "TEMP:-%d.%dC", (-v)/10, (-v)%10); else snprintf(t, sizeof(t), "TEMP:%d.%dC", v/10, v%10); }
	lv_canvas_draw_text(canvas, 3, 50, 76, &ld, t);
	snprintf(t, sizeof(t), "SOC:%u%%", s->battery_soc); lv_canvas_draw_text(canvas, 83, 2, 76, &ld, t);
	snprintf(t, sizeof(t), "mAh:%u", (unsigned)s->charged_mah); lv_canvas_draw_text(canvas, 83, 18, 76, &ld, t);
	snprintf(t, sizeof(t), "VBAT:%u.%02uV", s->battery_voltage_mv/1000, (s->battery_voltage_mv%1000)/10); lv_canvas_draw_text(canvas, 83, 34, 76, &ld, t);
	uint32_t sec = s->charge_duration_s, h = sec/3600, m = (sec/60)%60;
	if (h == 0) snprintf(t, sizeof(t), "TIME:%um", (unsigned)m); else snprintf(t, sizeof(t), "TIME:%uh%um", (unsigned)h, (unsigned)m);
	lv_canvas_draw_text(canvas, 83, 50, 76, &ld, t);
#endif
}
