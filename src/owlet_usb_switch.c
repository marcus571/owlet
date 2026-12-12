/*
 * owlet_usb_switch.c
 * 路径：src/owlet_usb_switch.c
 *
 * 2026-12-12 最终态（BQ25890H）：
 *  - 三分类 SDP/CDP/DCP（REG0B VBUS_STAT），输入限流 500/1500/2400、充电 500/800/1200；
 *  - 软启动：ICHG 从 500 每拍 +256mA 爬升，爬过 500 才清 EN_ILIM；
 *  - 关 ICO（固定 IINLIM）与 MaxCharge/HVDCP 高压握手；VINDPM 固定绝对 4.4V；
 *  - 每轮自愈：清 HIZ/BATFET_DIS/STAT_DIS、喂 BQ 看门狗、配置不符重写；
 *  - 1s 采样：IBAT 积分 mAh、REG10 换算电池温度、REG0E 热调节标志；
 *  - mAh 为本次插电会话累积，拔线清零。
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <string.h>
#include <stdint.h>

#include <zmk/usb.h>
#include <zmk/battery.h>
#include <zmk/event_manager.h>
#include <zmk/events/usb_conn_state_changed.h>

#include "owlet_charger_event.h"

LOG_MODULE_REGISTER(owlet_usb_switch, CONFIG_ZMK_LOG_LEVEL);
ZMK_EVENT_IMPL(owlet_charger_state_changed);

#define BQ_NODE        DT_NODELABEL(bq25890h)
#define BQ_ADDR        CONFIG_OWLET_CHARGER_I2C_ADDR

#define REG00          0x00
#define REG02          0x02
#define REG03          0x03
#define REG04          0x04
#define REG07          0x07
#define REG09          0x09
#define REG0B          0x0B
#define REG0D          0x0D
#define REG0E          0x0E
#define REG10          0x10
#define REG12          0x12

#define REG00_IINLIM_MASK   0x3F
#define REG00_EN_HIZ        BIT(7)
#define REG00_EN_ILIM       BIT(6)
#define REG02_CONV_RATE     BIT(6)
#define REG02_ICO_EN        BIT(4)
#define REG02_HVDCP_EN      BIT(3)
#define REG02_MAXC_EN       BIT(2)
#define REG03_WD_RST        BIT(6)
#define REG03_CHG_CONFIG    BIT(4)
#define REG04_ICHG_MASK     0x7F
#define REG07_STAT_DIS      BIT(6)
#define REG09_BATFET_DIS    BIT(5)
#define REG0D_FORCE_VINDPM  BIT(7)
#define REG0E_THERM_STAT    BIT(7)
#define REG12_IBAT_MASK     0x7F

/* FORCE_VINDPM=1 + 4.4V（偏移 2.6V、步进 0.1V，码 0x12） */
#define VINDPM_ABS_4V4      0x92

#define MAX17048_ADDR       0x36
#define MAX17048_REG_VCELL  0x02

#define OWLET_FIRST_DELAY_MS   2000
#define OWLET_HID_REFRESH_MS   200
#define OWLET_INT_REFRESH_MS   100
#define OWLET_RAMP_STEP_MA     256

/* TS 分压：REGN—5.23k—TS—(30.9k ∥ 103JT)—GND */
#define TS_RT1_OHM   5230
#define TS_RT2_OHM   30900

static const struct device *i2c_dev = DEVICE_DT_GET(DT_BUS(BQ_NODE));
static const struct gpio_dt_spec charger_int = GPIO_DT_SPEC_GET(BQ_NODE, int_gpios);
static struct gpio_callback charger_int_cb;
static struct k_work_delayable sample_work;

static int64_t charge_start_time;
static int64_t last_sample_time;
static uint64_t accum_uah;
static bool powered;
static bool hid_refreshed;
static bool port_latched;
static uint8_t port_type;      /* 0=UNK 1=SDP 2=CDP 3=DCP */
static uint16_t ramp_ichg;
static struct owlet_charger_state_changed ev;

static int bq_read(uint8_t reg, uint8_t *val) {
	return i2c_reg_read_byte(i2c_dev, BQ_ADDR, reg, val);
}

static int bq_write(uint8_t reg, uint8_t val) {
	return i2c_reg_write_byte(i2c_dev, BQ_ADDR, reg, val);
}

static int bq_read_retry(uint8_t reg, uint8_t *val) {
	for (int i = 0; i < 3; i++) {
		if (bq_read(reg, val) == 0) {
			return 0;
		}
		k_msleep(2);
	}
	return -EIO;
}

static void bq_feed_wdt(void) {
	uint8_t v;
	if (bq_read(REG03, &v) == 0) {
		bq_write(REG03, (uint8_t)(v | REG03_WD_RST));
	}
}

static void bq_clear_batfet_dis(void) {
	uint8_t v;
	if (bq_read(REG09, &v) == 0 && (v & REG09_BATFET_DIS)) {
		bq_write(REG09, (uint8_t)(v & ~REG09_BATFET_DIS));
	}
}

static void bq_keep_abs_vindpm(void) {
	uint8_t v;
	if (bq_read(REG0D, &v) == 0 && !(v & REG0D_FORCE_VINDPM)) {
		bq_write(REG0D, VINDPM_ABS_4V4);
	}
}

static void bq_force_enable(void) {
	uint8_t v;
	if (bq_read(REG00, &v) == 0 && (v & REG00_EN_HIZ)) {
		bq_write(REG00, (uint8_t)(v & ~REG00_EN_HIZ));
	}
	if (bq_read(REG03, &v) == 0 && !(v & REG03_CHG_CONFIG)) {
		bq_write(REG03, (uint8_t)(v | REG03_CHG_CONFIG));
	}
	if (bq_read(REG07, &v) == 0 && (v & REG07_STAT_DIS)) {
		bq_write(REG07, (uint8_t)(v & ~REG07_STAT_DIS));
	}
}

static void bq_init(void) {
	uint8_t v;
	if (bq_read(REG02, &v) == 0) {
		v |= REG02_CONV_RATE;
		v &= ~(REG02_ICO_EN | REG02_MAXC_EN | REG02_HVDCP_EN);
		bq_write(REG02, v);
	}
	bq_write(REG0D, VINDPM_ABS_4V4);
	bq_force_enable();
	bq_clear_batfet_dis();
	bq_feed_wdt();
}

static uint8_t detect_port(void) {
	uint8_t v;
	if (bq_read_retry(REG0B, &v) != 0) {
		return 0;
	}
	switch ((v >> 5) & 0x07) {
	case 1: return 1;                  /* SDP */
	case 2: return 2;                  /* CDP */
	case 3: case 4: case 6: return 3;  /* DCP / MaxCharge / 非标 */
	default: return 0;
	}
}

static uint16_t ichg_round(uint16_t ma) {
	uint16_t c = (ma + 32) / 64;
	if (c > 79) {
		c = 79;
	}
	return c * 64;
}

static uint16_t read_ichg(void) {
	uint8_t v;
	return bq_read_retry(REG04, &v) == 0 ? (uint16_t)(v & REG04_ICHG_MASK) * 64 : 0;
}

static void write_ichg(uint16_t ma) {
	uint8_t v;
	if (bq_read_retry(REG04, &v) == 0) {
		bq_write(REG04, (uint8_t)((v & ~REG04_ICHG_MASK) | (ma / 64)));
	}
}

static uint16_t read_iindpm(void) {
	uint8_t v;
	return bq_read_retry(REG00, &v) == 0
		? (uint16_t)(((v & REG00_IINLIM_MASK) * 50) + 100) : 0;
}

static void write_iindpm(uint16_t ma) {
	uint8_t v;
	if (bq_read_retry(REG00, &v) == 0) {
		uint16_t c = (ma > 100) ? (ma - 100) / 50 : 0;
		if (c > 63) {
			c = 63;
		}
		bq_write(REG00, (uint8_t)((v & ~(REG00_IINLIM_MASK | REG00_EN_HIZ)) | c));
	}
}

static void set_en_ilim(bool en) {
	uint8_t v;
	if (bq_read(REG00, &v) == 0) {
		uint8_t want = en ? (v | REG00_EN_ILIM) : (v & ~REG00_EN_ILIM);
		if (want != v) {
			bq_write(REG00, want);
		}
	}
}

static uint16_t read_ibat(void) {
	uint8_t v;
	return bq_read_retry(REG12, &v) == 0 ? (uint16_t)(v & REG12_IBAT_MASK) * 50 : 0;
}

static uint8_t read_chrg_stat(void) {
	uint8_t v;
	return bq_read_retry(REG0B, &v) == 0 ? (v >> 3) & 0x03 : 0;
}

static uint8_t read_therm(void) {
	uint8_t v;
	return bq_read_retry(REG0E, &v) == 0 ? ((v & REG0E_THERM_STAT) ? 1 : 0) : 0;
}

static uint16_t read_vbat_mv(void) {
	uint8_t b[2];
	if (i2c_burst_read(i2c_dev, MAX17048_ADDR, MAX17048_REG_VCELL, b, 2) != 0) {
		return 0;
	}
	return (uint16_t)((((uint16_t)b[0] << 8) | b[1]) * 125 / 1600);
}

static uint8_t read_soc(void) {
	uint8_t s = zmk_battery_state_of_charge();
	return s > 100 ? 0 : s;
}

/* 103JT R-T 表（℃，Ω），降阻升温 */
static const int16_t ntc_t[] = { -20, -10, 0, 10, 20, 30, 40, 50, 60, 70, 80 };
static const uint32_t ntc_r[] = { 71020, 43670, 27700, 18070, 12110, 8301, 5811, 4147, 3011, 2224, 1668 };

static int16_t read_temp_c(void) {
	uint8_t v;
	if (bq_read_retry(REG10, &v) != 0) {
		return INT16_MIN;
	}
	/* TSPCT：偏移 21%、量程 21~80%、7 位 → 千分比 */
	uint32_t pct_milli = 21000u + (uint32_t)(v & 0x7F) * 59000u / 127u;
	if (pct_milli >= 99000u) {
		return INT16_MIN;
	}
	uint32_t rpar = (uint32_t)TS_RT1_OHM * pct_milli / (100000u - pct_milli);
	if (rpar >= TS_RT2_OHM) {
		return INT16_MIN;
	}
	uint32_t rntc = rpar * TS_RT2_OHM / (TS_RT2_OHM - rpar);

	const int n = (int)(sizeof(ntc_t) / sizeof(ntc_t[0]));
	if (rntc >= ntc_r[0]) {
		return ntc_t[0];
	}
	if (rntc <= ntc_r[n - 1]) {
		return ntc_t[n - 1];
	}
	for (int i = 0; i < n - 1; i++) {
		if (rntc <= ntc_r[i] && rntc >= ntc_r[i + 1]) {
			int32_t num = (int32_t)(ntc_r[i] - rntc) * (ntc_t[i + 1] - ntc_t[i]);
			int32_t den = (int32_t)(ntc_r[i] - ntc_r[i + 1]);
			return (int16_t)(ntc_t[i] + num / den);
		}
	}
	return INT16_MIN;
}

static void targets(uint8_t p, uint16_t *iindpm, uint16_t *ichg) {
	switch (p) {
	case 1:
		*iindpm = CONFIG_OWLET_CHARGER_SDP_IINDPM_MA;
		*ichg = CONFIG_OWLET_CHARGER_SDP_ICHG_MA;
		break;
	case 2:
		*iindpm = CONFIG_OWLET_CHARGER_CDP_IINDPM_MA;
		*ichg = CONFIG_OWLET_CHARGER_CDP_ICHG_MA;
		break;
	default:
		*iindpm = CONFIG_OWLET_CHARGER_DCP_IINDPM_MA;
		*ichg = CONFIG_OWLET_CHARGER_DCP_ICHG_MA;
		break;
	}
	*ichg = ichg_round(*ichg);
}

static void apply_config(uint8_t p) {
	uint16_t t_iindpm, t_ichg;
	targets(p, &t_iindpm, &t_ichg);

	if (read_iindpm() != t_iindpm) {
		write_iindpm(t_iindpm);
	}

	/* 软启动：从 500 逐拍爬向目标 */
	if (ramp_ichg < t_ichg) {
		ramp_ichg += OWLET_RAMP_STEP_MA;
		if (ramp_ichg > t_ichg) {
			ramp_ichg = t_ichg;
		}
	} else {
		ramp_ichg = t_ichg;
	}
	if (read_ichg() != ramp_ichg) {
		write_ichg(ramp_ichg);
	}

	/* SDP 恒钳 500；其余爬过 500 后才放开硬件钳位 */
	set_en_ilim(p == 1 || ramp_ichg <= 500);
	ev.vbus_stat = p;
}

static void sample_handler(struct k_work *work) {
	ARG_UNUSED(work);
	if (!powered) {
		return;
	}
	k_work_reschedule(&sample_work, K_MSEC(CONFIG_OWLET_CHARGER_SAMPLE_MS));

	int64_t now = k_uptime_get();
	int64_t dt = now - last_sample_time;
	last_sample_time = now;
	if (dt < 0) {
		dt = 0;
	}

	/* 每轮自愈 */
	bq_feed_wdt();
	bq_clear_batfet_dis();
	bq_keep_abs_vindpm();
	bq_force_enable();

	int64_t elapsed = now - charge_start_time;

	if (!port_latched) {
		uint8_t p = detect_port();
		if (p != 0) {
			port_type = p;
			port_latched = true;
		} else if (elapsed >= OWLET_FIRST_DELAY_MS) {
			/* 超时兜底：HID 就绪判 SDP，否则 DCP */
			port_type = zmk_usb_is_hid_ready() ? 1 : 3;
			port_latched = true;
		}
	}
	if (port_latched) {
		apply_config(port_type);
	}

	uint16_t ibat = read_ibat();
	accum_uah += (uint64_t)ibat * (uint64_t)dt / 3600ULL;

	ev.is_charging = true;
	ev.chrg_stat = read_chrg_stat();
	ev.therm_stat = read_therm();
	ev.ichg_ma = read_ichg();
	ev.ibat_ma = ibat;
	ev.charged_mah = (uint32_t)(accum_uah / 1000ULL);
	ev.battery_soc = read_soc();
	ev.battery_voltage_mv = read_vbat_mv();
	ev.battery_temp_c = read_temp_c();
	ev.charge_duration_s = (uint32_t)(elapsed / 1000);

	raise_owlet_charger_state_changed(ev);
}

static void publish_initial(void) {
	memset(&ev, 0, sizeof(ev));
	ev.is_charging = true;
	ev.ichg_ma = CONFIG_OWLET_CHARGER_DEFAULT_ICHG_MA;
	ev.battery_soc = read_soc();
	ev.battery_voltage_mv = read_vbat_mv();
	ev.battery_temp_c = INT16_MIN;
	raise_owlet_charger_state_changed(ev);
}

static int usb_cb(const zmk_event_t *eh) {
	const struct zmk_usb_conn_state_changed *e = as_zmk_usb_conn_state_changed(eh);
	if (!e) {
		return ZMK_EV_EVENT_BUBBLE;
	}

	if (e->conn_state != ZMK_USB_CONN_NONE) {
		if (!powered) {
			powered = true;
			hid_refreshed = false;
			port_latched = false;
			port_type = 0;
			ramp_ichg = 500;
			accum_uah = 0;
			charge_start_time = k_uptime_get();
			last_sample_time = charge_start_time;

			bq_init();
			publish_initial();
			k_work_reschedule(&sample_work, K_MSEC(OWLET_FIRST_DELAY_MS));
		}

		if (!hid_refreshed && zmk_usb_is_hid_ready()) {
			hid_refreshed = true;
			k_work_reschedule(&sample_work, K_MSEC(OWLET_HID_REFRESH_MS));
		}
	} else {
		powered = false;
		hid_refreshed = false;
		port_latched = false;
		port_type = 0;
		k_work_cancel_delayable(&sample_work);
		memset(&ev, 0, sizeof(ev));
		raise_owlet_charger_state_changed(ev);
	}
	return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(owlet_usb_switch, usb_cb);
ZMK_SUBSCRIPTION(owlet_usb_switch, zmk_usb_conn_state_changed);

static void int_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins) {
	ARG_UNUSED(dev);
	ARG_UNUSED(cb);
	ARG_UNUSED(pins);
	if (powered) {
		k_work_schedule(&sample_work, K_MSEC(OWLET_INT_REFRESH_MS));
	}
}

static int owlet_usb_switch_init(void) {
	k_work_init_delayable(&sample_work, sample_handler);

	if (!device_is_ready(i2c_dev)) {
		LOG_ERR("I2C device not ready");
		return -ENODEV;
	}

	gpio_pin_configure_dt(&charger_int, GPIO_INPUT | GPIO_PULL_UP);
	gpio_init_callback(&charger_int_cb, int_isr, BIT(charger_int.pin));
	gpio_add_callback(charger_int.port, &charger_int_cb);
	gpio_pin_interrupt_configure_dt(&charger_int, GPIO_INT_EDGE_FALLING);

	return 0;
}
SYS_INIT(owlet_usb_switch_init, APPLICATION, 80);
