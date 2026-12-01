/*
 * owlet_charger_event.h
 * 路径：include/owlet_charger_event.h
 *
 * 2026-12-01（诊断 v3）：REG09 恒 00（无锁存故障），改抓 REG00/01/02/08 live，
 *   定位"谁在把充电关掉又打开"（CHG_CONFIG / ICHG=0 / IINDPM/HIZ / PG/VSYS）。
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
    uint8_t  dbg_reg00;   /* IINDPM / EN_HIZ / EN_ICHG_MON */
    uint8_t  dbg_reg01;   /* CHG_CONFIG / OTG / WD_RST */
    uint8_t  dbg_reg02;   /* ICHG / BOOST_LIM / Q1_FULLON */
    uint8_t  dbg_reg08;   /* VBUS_STAT / CHRG_STAT / PG / THERM / VSYS */
};

ZMK_EVENT_DECLARE(owlet_charger_state_changed);
