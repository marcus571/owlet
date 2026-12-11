/*
 * owlet_usb_switch.c
 * 2026-12-11 修正：
 *  1) THERM_STAT 改读 REG0E bit7（BQ25890H 真实热调节位；旧误用 REG0B bit1 致假 T）。
 *  2) 关闭 MAXC_EN/HVDCP_EN（REG02 bit2/3=0），避免对哑 5V 头做高压握手拉崩输入。
 *  3) 每轮自愈：清 HIZ/清 BATFET_DIS/喂 BQ 看门狗/配置不符重写，掉电恢复后自动回充电。
 * 其余同 12-09：1s 采样积分 mAh、EN_ILIM 切档、电流仅配置控制。
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <string.h>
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
#define REG0C          0x0C
#define REG0E          0x0E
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
#define REG09_BATFET_DIS    BIT(5)
#define REG0E_THERM_STAT    BIT(7)
#define REG12_IBAT_MASK     0x7F

#define MAX17048_ADDR       0x36
#define MAX17048_REG_VCELL  0x02

#define OWLET_FIRST_DELAY_MS   2000
#define OWLET_HID_REFRESH_MS   200
#define OWLET_INT_REFRESH_MS   100

static const struct device *i2c_dev = DEVICE_DT_GET(DT_BUS(BQ_NODE));
static const struct gpio_dt_spec charger_int = GPIO_DT_SPEC_GET(BQ_NODE, int_gpios);
static struct gpio_callback charger_int_cb;
static struct k_work_delayable sample_work;

static int64_t charge_start_time;
static int64_t last_sample_time;
static uint64_t accum_uah;
static bool powered;
static bool hid_refreshed;
static bool mode_decided;
static bool is_pc_latched;
static struct owlet_charger_state_changed ev;

static int bq_read(uint8_t reg, uint8_t *val) { return i2c_reg_read_byte(i2c_dev, BQ_ADDR, reg, val); }
static int bq_write(uint8_t reg, uint8_t val) { return i2c_reg_write_byte(i2c_dev, BQ_ADDR, reg, val); }
static int bq_read_retry(uint8_t reg, uint8_t *val) {
	for (int i = 0; i < 3; i++) { if (bq_read(reg, val) == 0) return 0; k_msleep(2); }
	return -EIO;
}

static void bq_feed_wdt(void) {
	uint8_t v; if (bq_read(REG03, &v) == 0) bq_write(REG03, v | REG03_WD_RST);
}
static void bq_clear_batfet_dis(void) {
	uint8_t v; if (bq_read(REG09, &v) == 0 && (v & REG09_BATFET_DIS)) bq_write(REG09, v & ~REG09_BATFET_DIS);
}
static void bq_force_enable(void) {
	uint8_t v;
	if (bq_read(REG00, &v) == 0 && (v & REG00_EN_HIZ)) bq_write(REG00, v & ~REG00_EN_HIZ);
	if (bq_read(REG03, &v) == 0 && !(v & REG03_CHG_CONFIG)) bq_write(REG03, v | REG03_CHG_CONFIG);
}
static void bq_init(void) {
	uint8_t v;
	if (bq_read(REG02, &v) == 0) {
		/* 连续 ADC；关 MaxCharge/HVDCP 高压握手（哑头不响应会拉崩输入） */
		v |= REG02_CONV_RATE;
		v &= ~(REG02_MAXC_EN | REG02_HVDCP_EN);
		bq_write(REG02, v);
	}
	bq_force_enable();
	bq_clear_batfet_dis();
	bq_feed_wdt();
}

static uint16_t ichg_round(uint16_t ma) { uint16_t c = (ma + 32) / 64; if (c > 79) c = 79; return c * 64; }
static uint16_t read_ichg(void) { uint8_t v; return bq_read_retry(REG04, &v) == 0 ? (v & REG04_ICHG_MASK) * 64 : 0; }
static void write_ichg(uint16_t ma) {
	uint8_t v; if (bq_read_retry(REG04, &v) == 0) bq_write(REG04, (v & ~REG04_ICHG_MASK) | (ma / 64));
}
static uint16_t read_iindpm(void) { uint8_t v; return bq_read_retry(REG00, &v) == 0 ? ((v & REG00_IINLIM_MASK) * 50) + 100 : 0; }
static void write_iindpm(uint16_t ma) {
	uint8_t v; if (bq_read_retry(REG00, &v) == 0) {
		uint16_t c = (ma > 100) ? (ma - 100) / 50 : 0; if (c > 63) c = 63;
		bq_write(REG00, (v & ~(REG00_IINLIM_MASK | REG00_EN_HIZ)) | c);
	}
}
static void set_en_ilim(bool en) {
	uint8_t v; if (bq_read(REG00, &v) == 0) {
		uint8_t want = en ? (v | REG00_EN_ILIM) : (v & ~REG00_EN_ILIM);
		if (want != v) bq_write(REG00, want);
	}
}
static uint16_t read_ibat(void) { uint8_t v; return bq_read_retry(REG12, &v) == 0 ? (v & REG12_IBAT_MASK) * 50 : 0; }
static uint8_t read_chrg_stat(void) { uint8_t v; return bq_read_retry(REG0B, &v) == 0 ? (v >> 3) & 3 : 0; }
static uint8_t read_therm(void) { uint8_t v; return bq_read_retry(REG0E, &v) == 0 ? ((v & REG0E_THERM_STAT) ? 1 : 0) : 0; }

static uint16_t read_vbat_mv(void) {
	uint8_t b[2];
	if (i2c_burst_read(i2c_dev, MAX17048_ADDR, MAX17048_REG_VCELL, b, 2) != 0) return 0;
	return (uint16_t)((((uint16_t)b[0] << 8) | b[1]) * 125 / 1600);
}
static uint8_t read_soc(void) { uint8_t s = zmk_battery_state_of_charge(); return s > 100 ? 0 : s; }

static void apply_config(bool is_pc) {
	uint16_t t_iindpm = is_pc ? CONFIG_OWLET_CHARGER_SDP_IINDPM_MA : CONFIG_OWLET_CHARGER_DCP_IINDPM_MA;
	uint16_t t_ichg = ichg_round(is_pc ? CONFIG_OWLET_CHARGER_SDP_ICHG_MA : CONFIG_OWLET_CHARGER_DCP_ICHG_MA);
	if (read_iindpm() != t_iindpm) write_iindpm(t_iindpm);
	if (read_ichg() != t_ichg) write_ichg(t_ichg);
	set_en_ilim(is_pc);   /* SDP 保持 EN_ILIM=1(698Ω 钳 500)；DCP 清 0 放开 */
	ev.vbus_stat = is_pc ? 1 : 3;
}

static void sample_handler(struct k_work *work) {
	ARG_UNUSED(work);
	if (!powered) return;
	k_work_reschedule(&sample_work, K_MSEC(CONFIG_OWLET_CHARGER_SAMPLE_MS));

	int64_t now = k_uptime_get();
	int64_t dt = now - last_sample_time; last_sample_time = now;
	if (dt < 0) dt = 0;

	/* 每轮自愈 */
	bq_feed_wdt();
	bq_clear_batfet_dis();
	bq_force_enable();

	int64_t elapsed = now - charge_start_time;
	bool is_pc_raw = zmk_usb_is_hid_ready();
	if (!mode_decided && (is_pc_raw || elapsed >= OWLET_FIRST_DELAY_MS)) {
		is_pc_latched = is_pc_raw; mode_decided = true;
	}
	if (mode_decided) apply_config(is_pc_latched);   /* 仅在不符时写，掉电恢复后自动回配置 */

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
	ev.charge_duration_s = (uint32_t)(elapsed / 1000);
	raise_owlet_charger_state_changed(ev);
}

static void publish_initial(void) {
	memset(&ev, 0, sizeof(ev));
	ev.is_charging = true;
	ev.ichg_ma = CONFIG_OWLET_CHARGER_DEFAULT_ICHG_MA;
	ev.battery_soc = read_soc();
	ev.battery_voltage_mv = read_vbat_mv();
	raise_owlet_charger_state_changed(ev);
}

static int usb_cb(const zmk_event_t *eh) {
	const struct zmk_usb_conn_state_changed *e = as_zmk_usb_conn_state_changed(eh);
	if (!e) return ZMK_EV_EVENT_BUBBLE;
	if (e->conn_state != ZMK_USB_CONN_NONE) {
		if (!powered) {
			powered = true; hid_refreshed = false; mode_decided = false;
			accum_uah = 0;
			charge_start_time = k_uptime_get(); last_sample_time = charge_start_time;
			bq_init();
			publish_initial();
			k_work_reschedule(&sample_work, K_MSEC(OWLET_FIRST_DELAY_MS));
		}
		if (!hid_refreshed && zmk_usb_is_hid_ready()) {
			hid_refreshed = true;
			k_work_reschedule(&sample_work, K_MSEC(OWLET_HID_REFRESH_MS));
		}
	} else {
		powered = false; hid_refreshed = false; mode_decided = false;
		k_work_cancel_delayable(&sample_work);
		memset(&ev, 0, sizeof(ev));
		raise_owlet_charger_state_changed(ev);
	}
	return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(owlet_usb_switch, usb_cb);
ZMK_SUBSCRIPTION(owlet_usb_switch, zmk_usb_conn_state_changed);

static void int_isr(const struct device *dev, struct gpio_callback *cb, uint32_t pins) {
	ARG_UNUSED(dev); ARG_UNUSED(cb); ARG_UNUSED(pins);
	if (powered) k_work_schedule(&sample_work, K_MSEC(OWLET_INT_REFRESH_MS));
}

static int owlet_usb_switch_init(void) {
	k_work_init_delayable(&sample_work, sample_handler);
	if (!device_is_ready(i2c_dev)) { LOG_ERR("I2C not ready"); return -ENODEV; }
	gpio_pin_configure_dt(&charger_int, GPIO_INPUT | GPIO_PULL_UP);
	gpio_init_callback(&charger_int_cb, int_isr, BIT(charger_int.pin));
	gpio_add_callback(charger_int.port, &charger_int_cb);
	gpio_pin_interrupt_configure_dt(&charger_int, GPIO_INT_EDGE_FALLING);
	return 0;
}
SYS_INIT(owlet_usb_switch_init, APPLICATION, 80);
