// boards/shields/owlet_view/widgets/screen_charge.c
//
// 2026-12-01（诊断 v4 布局）：抓 FST/IDLE 两态寄存器。
//   左: 0=REG00 1=REG01 2=REG02；右: 4=REG04(VREG) 8=REG08 9=REG09。
//   重点看 4(VREG) 是否被写低、以及 FST/IDLE 切换时谁在变。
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

    snprintf(text, sizeof(text), "0:%02X", state->dbg_reg00);
    lv_canvas_draw_text(canvas, 4, 8, 76, &label_dsc, text);

    snprintf(text, sizeof(text), "1:%02X", state->dbg_reg01);
    lv_canvas_draw_text(canvas, 4, 28, 76, &label_dsc, text);

    snprintf(text, sizeof(text), "2:%02X", state->dbg_reg02);
    lv_canvas_draw_text(canvas, 4, 48, 76, &label_dsc, text);

    snprintf(text, sizeof(text), "4:%02X", state->dbg_reg04);
    lv_canvas_draw_text(canvas, 84, 8, 76, &label_dsc, text);

    snprintf(text, sizeof(text), "8:%02X", state->dbg_reg08);
    lv_canvas_draw_text(canvas, 84, 28, 76, &label_dsc, text);

    snprintf(text, sizeof(text), "9:%02X", state->dbg_reg09);
    lv_canvas_draw_text(canvas, 84, 48, 76, &label_dsc, text);
}
