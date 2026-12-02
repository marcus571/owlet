// boards/shields/owlet_view/widgets/screen_charge.c
//
// 2026-12-02：格式微调。左: Type / Set / Chg；右: SOC / VBAT / Time。
//   Set: <1A 显示 mA(如 500mA)，>=1A 显示 A 一位小数(如 1.2A)。
//   Time: <1h 只显示 m；h/m 均去前导 0(如 1m、1h5m)。单行尽量≤10字符。
#include "screen_charge.h"
#include "util.h"
#include "../assets/custom_fonts.h"
#include <stdio.h>

void draw_charge_screen(lv_obj_t *canvas, const struct owlet_charger_state_changed *state) {
    lv_draw_label_dsc_t label_dsc;
    init_label_dsc(&label_dsc, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);

    char text[32];

    lv_draw_rect_dsc_t line_dsc;
    init_rect_dsc(&line_dsc, LVGL_FOREGROUND);
    lv_canvas_draw_rect(canvas, 80, 4, 1, 61, &line_dsc);

    const char *type = "UNK";
    if (state->vbus_stat == 1) {
        type = "USB";
    } else if (state->vbus_stat == 3) {
        type = "CHG";
    }
    snprintf(text, sizeof(text), "Type:%s", type);
    lv_canvas_draw_text(canvas, 4, 8, 76, &label_dsc, text);

    if (state->ichg_ma < 1000) {
        snprintf(text, sizeof(text), "Set:%umA", state->ichg_ma);
    } else {
        snprintf(text, sizeof(text), "Set:%u.%uA",
                 state->ichg_ma / 1000, (state->ichg_ma % 1000) / 100);
    }
    lv_canvas_draw_text(canvas, 4, 28, 76, &label_dsc, text);

    const char *chg = "IDLE";
    switch (state->chrg_stat) {
    case 1: chg = "PRE"; break;
    case 2: chg = "FST"; break;
    case 3: chg = "FULL"; break;
    default: chg = "IDLE"; break;
    }
    if (state->therm_stat) {
        snprintf(text, sizeof(text), "Chg:%s T", chg);
    } else {
        snprintf(text, sizeof(text), "Chg:%s", chg);
    }
    lv_canvas_draw_text(canvas, 4, 48, 76, &label_dsc, text);

    snprintf(text, sizeof(text), "SOC:%u%%", state->battery_soc);
    lv_canvas_draw_text(canvas, 84, 8, 76, &label_dsc, text);

    snprintf(text, sizeof(text), "VBAT:%u.%02uV",
             state->battery_voltage_mv / 1000, (state->battery_voltage_mv % 1000) / 10);
    lv_canvas_draw_text(canvas, 84, 28, 76, &label_dsc, text);

    uint32_t s = state->charge_duration_s;
    uint32_t h = s / 3600;
    uint32_t m = (s / 60) % 60;
    if (h == 0) {
        snprintf(text, sizeof(text), "Time:%um", (unsigned)m);
    } else {
        snprintf(text, sizeof(text), "Time:%uh%um", (unsigned)h, (unsigned)m);
    }
    lv_canvas_draw_text(canvas, 84, 48, 76, &label_dsc, text);
}
