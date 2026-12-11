/*
 * owlet_charger_event.h
 * 2026-12-11：vbus_stat 改三分类 0=UNK 1=SDP 2=CDP 3=DCP（BQ25890H VBUS_STAT）。
 */
#pragma once
#include <zmk/event_manager.h>

struct owlet_charger_state_changed {
	bool     is_charging;
	uint8_t  vbus_stat;          /* 0=UNK 1=SDP 2=CDP 3=DCP */
	uint8_t  chrg_stat;          /* 0=IDLE 1=PRE 2=FST 3=FULL */
	uint8_t  therm_stat;
	uint16_t ichg_ma;
	uint16_t ibat_ma;
	uint32_t charged_mah;
	uint8_t  battery_soc;
	uint16_t battery_voltage_mv;
	uint32_t charge_duration_s;
};

ZMK_EVENT_DECLARE(owlet_charger_state_changed);
