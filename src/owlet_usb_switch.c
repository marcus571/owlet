/*
 * owlet_usb_switch.c
 * 路径：src/owlet_usb_switch.c
 *
 * 2026-12-24：新增 ITERM 配置写入（REG05[3:0]，保留 EN_TERM）。
 * 2026-12-21：温度 0.1℃ 输出（battery_temp_dc）。
 * 其余：三分类、软启动、关 ICO/MaxCharge/HVDCP、固定 VINDPM、
 * 每轮自愈/喂狗、1s 采样、mAh 积分、温度中位数+限幅；设置全在 Kconfig/conf。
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
#define REG05          0x05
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
#define REG05_ITERM_MASK    0x0F
#define REG07_STAT_DIS      BIT(6)
#define REG09_BATFET_DIS    BIT(5)
#define REG0D_FORCE_VINDPM  BIT(7)
#define REG0E_THERM_STAT    BIT(7)
#define REG12_IBAT_MASK     0x7F

#define MAX17048_ADDR       0x36
#define MAX17048_REG_VCELL  0x02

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
static uint8_t port_type;
static uint16_t ramp_ichg;
static int16_t last_temp_dc = INT16_MIN;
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

static uint8_t vindpm_code_from_mv(uint16_t mv) {
	int code = ((int)mv - 2600) / 100;
	if (code < 0x0D) {
		code = 0x0D;
	}
	if (code > 0x7F) {
		code = 0x7F;
	}
	return (uint8_t)(0x80 | code);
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
	uint8_t want = vindpm_code_from_mv(CONFIG_OWLET_CHARGER_VINDPM_MV);
	if (bq_read(REG0D, &v) == 0 && v != want) {
		bq_write(REG0D, want);
	}
}

/* ITERM：REG05[3:0]，偏移64mA步进64mA；保留 bit7 EN_TERM 等高位 */
static void write_iterm(void) {
	uint8_t v;
	if (bq_read(REG05, &v) == 0) {
		int code = (CONFIG_OWLET_CHARGER_ITERM_MA / 64) - 1;
		if (code < 0) {
			code = 0;
		}
		if (code > 15) {
			code = 15;
		}
		uint8_t want = (uint8_t)((v & ~REG05_ITERM_MASK) | (uint8_t)code);
		if (want != v) {
			bq_write(REG05, want);
		}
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
	bq_keep_abs_vindpm();
	bq_force_enable();
	write_iterm();
	bq_clear_batfet_dis();
	bq_feed_wdt();
}

static uint8_t detect_port(void) {
	uint8_t v;
	if (bq_read_retry(REG0B, &v) != 0) {
		return 0;
	}
	switch ((v >> 5) & 0x07) {
	case 1: return 1;
	case 2: return 2;
	case 3: case 4: case 6: return 3;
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

static int read_tspct_median(uint8_t *out) {
	uint8_t s[5];
	for (int i = 0; i < 5; i++) {
		if (bq_read_retry(REG10, &s[i]) != 0) {
			return -EIO;
		}
		k_msleep(2);
	}
	for (int i = 1; i < 5; i++) {
		uint8_t k = s[i];
		int j = i - 1;
		while (j >= 0 && s[j] > k) {
			s[j + 1] = s[j];
			j--;
		}
		s[j + 1] = k;
	}
	*out = s[2];
	return 0;
}

/* 返回 0.1℃ 单位（deci-℃） */
static int16_t convert_tspct_to_dc(uint8_t v) {
	uint32_t pct_milli = 21000u + (uint32_t)(v & 0x7F) * 59000u / 127u;
	if (pct_milli >= 99000u) {
		return INT16_MIN;
	}
	uint32_t rt1 = (uint32_t)CONFIG_OWLET_CHARGER_TS_RT1_OHM;
	uint32_t rt2 = (uint32_t)CONFIG_OWLET_CHARGER_TS_RT2_OHM;
	uint32_t rpar = rt1 * pct_milli / (100000u - pct_milli);
	if (rpar >= rt2) {
		return INT16_MIN;
	}
	uint32_t rntc = rpar * rt2 / (rt2 - rpar);

	const int n = (int)(sizeof(ntc_t) / sizeof(ntc_t[0]));
	int16_t t;
	if (rntc >= ntc_r[0]) {
		t = (int16_t)(ntc_t[0] * 10);
	} else if (rntc <= ntc_r[n - 1]) {
		t = (int16_t)(ntc_t[n - 1] * 10);
	} else {
		t = INT16_MIN;
		for (int i = 0; i < n - 1; i++) {
			if (rntc <= ntc_r[i] && rntc >= ntc_r[i + 1]) {
				int32_t num = (int32_t)(ntc_r[i] - rntc) * (ntc_t[i + 1] - ntc_t[i]) * 10;
				int32_t den = (int32_t)(ntc_r[i] - ntc_r[i + 1]);
				t = (int16_t)(ntc_t[i] * 10 + num / den);
				break;
			}
		}
	}
	if (t == INT16_MIN) {
		return INT16_MIN;
	}
	return (int16_t)(t + CONFIG_OWLET_CHARGER_TEMP_OFFSET_C * 10);
}

static int16_t read_temp_dc(void) {
	uint8_t v;
	if (read_tspct_median(&v) != 0) {
		return last_temp_dc;
	}
	int16_t t = convert_tspct_to_dc(v);
	if (t == INT16_MIN) {
		return last_temp_dc;
	}
	if (last_temp_dc != INT16_MIN) {
		int step = CONFIG_OWLET_CHARGER_TEMP_MAX_STEP_C * 10;
		int diff = (int)t - (int)last_temp_dc;
		if (diff > step) {
			t = last_temp_dc + step;
		} else if (diff < -step) {
			t = last_temp_dc - step;
		}
	}
	last_temp_dc = t;
	return t;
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

	if (ramp_ichg < t_ichg) {
		ramp_ichg += CONFIG_OWLET_CHARGER_RAMP_STEP_MA;
		if (ramp_ichg > t_ichg) {
			ramp_ichg = t_ichg;
		}
	} else {
		ramp_ichg = t_ichg;
	}
	if (read_ichg() != ramp_ichg) {
		write_ichg(ramp_ichg);
	}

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

	bq_feed_wdt();
	bq_clear_batfet_dis();
	bq_keep_abs_vindpm();
	bq_force_enable();
	write_iterm();

	int64_t elapsed = now - charge_start_time;

	if (!port_latched) {
		uint8_t p = detect_port();
		if (p != 0) {
			port_type = p;
			port_latched = true;
		} else if (elapsed >= CONFIG_OWLET_CHARGER_FIRST_DELAY_MS) {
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
	ev.battery_temp_dc = read_temp_dc();
	ev.charge_duration_s = (uint32_t)(elapsed / 1000);

	raise_owlet_charger_state_changed(ev);
}

static void publish_initial(void) {
	memset(&ev, 0, sizeof(ev));
	ev.is_charging = true;
	ev.ichg_ma = CONFIG_OWLET_CHARGER_DEFAULT_ICHG_MA;
	ev.battery_soc = read_soc();
	ev.battery_voltage_mv = read_vbat_mv();
	ev.battery_temp_dc = (last_temp_dc != INT16_MIN) ? last_temp_dc : INT16_MIN;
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
			last_temp_dc = INT16_MIN;
			charge_start_time = k_uptime_get();
			last_sample_time = charge_start_time;

			bq_init();
			publish_initial();
			k_work_reschedule(&sample_work, K_MSEC(CONFIG_OWLET_CHARGER_FIRST_DELAY_MS));
		}

		if (!hid_refreshed && zmk_usb_is_hid_ready()) {
			hid_refreshed = true;
			k_work_reschedule(&sample_work, K_MSEC(CONFIG_OWLET_CHARGER_HID_REFRESH_MS));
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
		k_work_schedule(&sample_work, K_MSEC(CONFIG_OWLET_CHARGER_INT_REFRESH_MS));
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
