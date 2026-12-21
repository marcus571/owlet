/*
 * owlet_battery_alert.c
 * 路径：src/owlet_battery_alert.c
 *
 * MAX17048 低电量报警（共享模块，不依赖屏幕，无屏键盘也生效）。
 * 硬件：ALRT 与 BQ STAT 共阴极"线与"驱动同一红灯。
 * - 开机把 ATHD 设为 CONFIG_OWLET_BATTERY_ALERT_SOC（默认15%），
 *   SOC 跌破阈值 ALRT 自动拉低→红灯亮。
 * - MAX17048 的 ALERT 标志锁存，SOC 回升后 ALRT 不自动释放；
 *   本模块在 SOC ≥ CLEAR_SOC（默认16%，1%迟滞）时读-改-写 CONFIG 清 ALERT，
 *   ALRT 释放→红灯灭。充电充过阈值 likewise 自动灭。
 * 阈值/迟滞/周期全部走 Kconfig，可被 shield conf 覆盖。
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>

#define FG_NODE DT_NODELABEL(max17048)

#if DT_NODE_EXISTS(FG_NODE) && IS_ENABLED(CONFIG_OWLET_BATTERY_ALERT)

LOG_MODULE_REGISTER(owlet_battery_alert, CONFIG_ZMK_LOG_LEVEL);

#define FG_ADDR            0x36
#define FG_REG_SOC         0x04
#define FG_REG_CONFIG      0x0C
#define FG_CONFIG_ALERT    BIT(5)
#define FG_CONFIG_ATHD_MSK 0x001F

static const struct device *i2c_dev = DEVICE_DT_GET(DT_BUS(FG_NODE));
static struct k_work_delayable poll_work;

static int fg_read16(uint8_t reg, uint16_t *out) {
	uint8_t b[2];
	int ret = i2c_burst_read(i2c_dev, FG_ADDR, reg, b, 2);
	if (ret == 0) {
		*out = ((uint16_t)b[0] << 8) | b[1];
	}
	return ret;
}

static int fg_write16(uint8_t reg, uint16_t val) {
	uint8_t b[2] = { (uint8_t)(val >> 8), (uint8_t)(val & 0xFF) };
	return i2c_burst_write(i2c_dev, FG_ADDR, reg, b, 2);
}

static uint8_t fg_soc(void) {
	uint16_t v = 0;
	if (fg_read16(FG_REG_SOC, &v) != 0) {
		return 0;
	}
	uint8_t s = (uint8_t)(v >> 8);
	return s > 100 ? 100 : s;
}

/* ATHD 补码编码：码 = 32 - 百分比 */
static void fg_set_threshold(void) {
	uint16_t cfg;
	if (fg_read16(FG_REG_CONFIG, &cfg) != 0) {
		return;
	}
	uint16_t code = (uint16_t)(32 - CONFIG_OWLET_BATTERY_ALERT_SOC);
	uint16_t want = (cfg & ~FG_CONFIG_ATHD_MSK) | (code & FG_CONFIG_ATHD_MSK);
	if (want != cfg) {
		fg_write16(FG_REG_CONFIG, want);
	}
}

/* SOC 回升到迟滞阈值以上时清 ALERT，释放 ALRT 关灯 */
static void fg_clear_if_recovered(void) {
	if (fg_soc() < CONFIG_OWLET_BATTERY_ALERT_CLEAR_SOC) {
		return;
	}
	uint16_t cfg;
	if (fg_read16(FG_REG_CONFIG, &cfg) != 0) {
		return;
	}
	if (cfg & FG_CONFIG_ALERT) {
		fg_write16(FG_REG_CONFIG, (uint16_t)(cfg & ~FG_CONFIG_ALERT));
	}
}

static void poll_handler(struct k_work *work) {
	ARG_UNUSED(work);
	fg_clear_if_recovered();
	k_work_reschedule(&poll_work, K_MSEC(CONFIG_OWLET_BATTERY_ALERT_POLL_MS));
}

static int owlet_battery_alert_init(void) {
	if (!device_is_ready(i2c_dev)) {
		LOG_ERR("MAX17048 I2C not ready");
		return -ENODEV;
	}
	k_work_init_delayable(&poll_work, poll_handler);
	fg_set_threshold();
	fg_clear_if_recovered();
	k_work_reschedule(&poll_work, K_MSEC(CONFIG_OWLET_BATTERY_ALERT_POLL_MS));
	return 0;
}
SYS_INIT(owlet_battery_alert_init, APPLICATION, 90);

#endif /* DT_NODE_EXISTS && CONFIG_OWLET_BATTERY_ALERT */
