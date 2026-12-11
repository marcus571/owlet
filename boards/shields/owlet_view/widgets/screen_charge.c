// 充电屏 4 行×2 栏
// 2026-12-11：整体左移 1px（左栏 x4→3、右栏 x84→83、分隔线 x80→79），
// 缓解右栏顶格。左: PORT/ISET/IBAT/STAT  右: SOC/VBAT/mAh/TIME
#include "screen_charge.h"
#include "util.h"
#include "../assets/custom_fonts.h"
#include <stdio.h>

static void fmt_current(char *buf, size_t n, uint16_t ma) {
	if (ma < 1000) snprintf(buf, n, "%umA", ma);
	else snprintf(buf, n, "%u.%uA", ma / 1000, (ma % 1000) / 100);
}

void draw_charge_screen(lv_obj_t *canvas, const struct owlet_charger_state_changed *s) {
	lv_draw_label_dsc_t ld;
	init_label_dsc(&ld, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);
	char t[32], cur[16];

	lv_draw_rect_dsc_t line; init_rect_dsc(&line, LVGL_FOREGROUND);
	lv_canvas_draw_rect(canvas, 79, 2, 1, 64, &line);

	const char *port = "UNK";
	if (s->vbus_stat == 1) port = "USB";
	else if (s->vbus_stat == 3) port = "CHG";
	snprintf(t, sizeof(t), "PORT:%s", port);
	lv_canvas_draw_text(canvas, 3, 2, 76, &ld, t);

	fmt_current(cur, sizeof(cur), s->ichg_ma);
	snprintf(t, sizeof(t), "ISET:%s", cur);
	lv_canvas_draw_text(canvas, 3, 18, 76, &ld, t);

	fmt_current(cur, sizeof(cur), s->ibat_ma);
	snprintf(t, sizeof(t), "IBAT:%s", cur);
	lv_canvas_draw_text(canvas, 3, 34, 76, &ld, t);

	const char *st = "IDLE";
	switch (s->chrg_stat) { case 1: st = "PRE"; break; case 2: st = "FST"; break; case 3: st = "FULL"; break; }
	if (s->therm_stat) snprintf(t, sizeof(t), "STAT:%s T", st);
	else snprintf(t, sizeof(t), "STAT:%s", st);
	lv_canvas_draw_text(canvas, 3, 50, 76, &ld, t);

	snprintf(t, sizeof(t), "SOC:%u%%", s->battery_soc);
	lv_canvas_draw_text(canvas, 83, 2, 76, &ld, t);

	snprintf(t, sizeof(t), "VBAT:%u.%02uV", s->battery_voltage_mv / 1000, (s->battery_voltage_mv % 1000) / 10);
	lv_canvas_draw_text(canvas, 83, 18, 76, &ld, t);

	snprintf(t, sizeof(t), "mAh:%u", (unsigned)s->charged_mah);
	lv_canvas_draw_text(canvas, 83, 34, 76, &ld, t);

	uint32_t sec = s->charge_duration_s, h = sec / 3600, m = (sec / 60) % 60;
	if (h == 0) snprintf(t, sizeof(t), "TIME:%um", (unsigned)m);
	else snprintf(t, sizeof(t), "TIME:%uh%um", (unsigned)h, (unsigned)m);
	lv_canvas_draw_text(canvas, 83, 50, 76, &ld, t);
}
