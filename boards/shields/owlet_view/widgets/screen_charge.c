// boards/shields/owlet_view/widgets/screen_charge.c
//
// 2026-12-02（临时诊断屏）：左 Type/Set/Chg；右 R1/R7/R8。
//   R1=REG01 bit4 CHG_CONFIG(应1)；R7=REG07 bit5 BATFET_DIS(应0,=1则过流禁用)；
//   R8=REG08 充电阶段(00=禁用)。配合量 CE 脚电平定位禁用源。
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

    snprintf(text, sizeof(text), "R1:%02X", state->dbg_reg01);
    lv_canvas_draw_text(canvas, 84, 8, 76, &label_dsc, text);

    snprintf(text, sizeof(text), "R7:%02X", state->dbg_reg07);
    lv_canvas_draw_text(canvas, 84, 28, 76, &label_dsc, text);

    snprintf(text, sizeof(text), "R8:%02X", state->dbg_reg08);
    lv_canvas_draw_text(canvas, 84, 48, 76, &label_dsc, text);
}
