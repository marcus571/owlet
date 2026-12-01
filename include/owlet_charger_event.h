/*
 * owlet_charger_event.h
 * 路径：include/owlet_charger_event.h
 *
 * 2026-12-01（诊断 v4）：FST↔IDLE 循环且 REG09=00，加抓 REG04(VREG 截止电压)，
 *   排查"VREG 被写低→充一下判满停→再充"循环。
 */
#pragma once

#include <zmk/event_manager.h>

struct owlet_charger_state_changed {
    bool     is_charging;
    uint8_t  vbus_stat;
    uint8_t  chrg_stat;
    uint8_t  therm_stat;
    uint16_t ichg_ma;
    uint8_t  battery_soc;
    uint16_t battery_voltage_mv;
    uint32_t charge_duration_s;
    uint8_t  dbg_reg09;
    uint8_t  dbg_reg00;
    uint8_t  dbg_reg01;
    uint8_t  dbg_reg02;
    uint8_t  dbg_reg04;   /* VREG 充电截止电压 / TOPOFF / VRECHG */
    uint8_t  dbg_reg08;
};

ZMK_EVENT_DECLARE(owlet_charger_state_changed);
