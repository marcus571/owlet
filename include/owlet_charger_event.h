/*
 * owlet_charger_event.h
 * 2026-12-09：BQ25890H；新增 ibat_ma(实时充电电流)、charged_mah(本次累积充入)。
 * 移除调试寄存器字段。
 */
#pragma once
#include <zmk/event_manager.h>

struct owlet_charger_state_changed {
	bool     is_charging;
	uint8_t  vbus_stat;          /* 0=UNK 1=USB 3=CHG */
	uint8_t  chrg_stat;          /* 0=IDLE 1=PRE 2=FST 3=FULL */
	uint8_t  therm_stat;
	uint16_t ichg_ma;            /* ISET 设定回读 */
	uint16_t ibat_ma;            /* IBAT 实时充电电流 */
	uint32_t charged_mah;        /* 本次累积充入 mAh */
	uint8_t  battery_soc;
	uint16_t battery_voltage_mv;
	uint32_t charge_duration_s;
};

ZMK_EVENT_DECLARE(owlet_charger_state_changed);
