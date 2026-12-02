/*
 * owlet_charger_event.h
 * 路径：include/owlet_charger_event.h
 *
 * 2026-12-02：为 IINDET_EN 验证增加 dbg_reg06（VINDPM 档位）回读。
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
    uint8_t  dbg_reg04;
    uint8_t  dbg_reg06;   /* VINDPM 档位 / VINDPM_STAT 相关 */
    uint8_t  dbg_reg07;   /* bit7 IINDET_EN / bit5 BATFET_DIS */
    uint8_t  dbg_reg08;
    uint8_t  dbg_reg0A;   /* bit6 VDPM_STAT / bit5 IDPM_STAT / bit7 VBUS_GD */
};

ZMK_EVENT_DECLARE(owlet_charger_state_changed);
