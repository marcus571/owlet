/*
 * owlet_charger_event.h
 * 路径：include/owlet_charger_event.h
 * vbus_stat: 0=UNK 1=SDP 2=CDP 3=DCP；
 * battery_temp_dc: 0.1℃ 单位（一位小数），INT16_MIN=未知。
 */
#pragma once
#include <zmk/event_manager.h>
#include <stdint.h>

struct owlet_charger_state_changed {
	bool     is_charging;
	uint8_t  vbus_stat;
	uint8_t  chrg_stat;      /* 0=IDLE 1=PRE 2=FST 3=FULL */
	uint8_t  therm_stat;
	uint16_t ichg_ma;        /* ISET 设定回读 */
	uint16_t ibat_ma;        /* 实时充电电流（屏显 ICHG） */
	uint32_t charged_mah;
	uint8_t  battery_soc;
	uint16_t battery_voltage_mv;
	int16_t  battery_temp_dc;
	uint32_t charge_duration_s;
};

ZMK_EVENT_DECLARE(owlet_charger_state_changed);
