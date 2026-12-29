/* BQ27441 读取模块（与 owlet_usb_switch 同层）。上电写 DesignCapacity；
 * 读 SOC/SOH/FCC/RM；充入电量用 ΔRemainingCapacity。 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/logging/log.h>
#include "owlet_gauge_bq27441.h"

#define FG_NODE DT_NODELABEL(max17048)
#if DT_NODE_EXISTS(FG_NODE) && IS_ENABLED(CONFIG_OWLET_GAUGE_BQ27441)
LOG_MODULE_REGISTER(owlet_gauge_bq27441, CONFIG_ZMK_LOG_LEVEL);
#define GA_ADDR 0x55
static const struct device *i2c_dev = DEVICE_DT_GET(DT_BUS(FG_NODE));
static uint16_t rm_start;

static int rd16(uint8_t reg, uint16_t *out) {
	uint8_t b[2];
	int r = i2c_burst_read(i2c_dev, GA_ADDR, reg, b, 2);
	if (r == 0) *out = ((uint16_t)b[0] << 8) | b[1];
	return r;
}
static int wr16(uint8_t reg, uint16_t v) {
	uint8_t b[2] = { (uint8_t)(v >> 8), (uint8_t)v };
	return i2c_burst_write(i2c_dev, GA_ADDR, reg, b, 2);
}
static int wr8(uint8_t reg, uint8_t v) { return i2c_reg_write_byte(i2c_dev, GA_ADDR, reg, v); }

uint8_t owlet_gauge_bq27441_soc(void) { uint16_t v = 0; rd16(0x16, &v); uint8_t s = v >> 8; return s > 100 ? 100 : s; }
uint8_t owlet_gauge_bq27441_soh(void) { uint16_t v = 0; rd16(0x1A, &v); uint8_t s = v >> 8; return s > 100 ? 100 : s; }
uint16_t owlet_gauge_bq27441_fcc(void) { uint16_t v = 0; rd16(0x10, &v); return v; }
uint16_t owlet_gauge_bq27441_rm(void) { uint16_t v = 0; rd16(0x0E, &v); return v; }
uint16_t owlet_gauge_bq27441_design(void) { return (uint16_t)CONFIG_OWLET_GAUGE_DESIGN_CAP_MAH; }
void owlet_gauge_bq27441_start(void) { rm_start = owlet_gauge_bq27441_rm(); }
uint32_t owlet_gauge_bq27441_charged_mah(void) {
	uint16_t now = owlet_gauge_bq27441_rm();
	return now >= rm_start ? (uint32_t)(now - rm_start) : 0;
}

/* unseal → 写 subclass82 offset10 (DesignCapacity) → 校验和 → seal */
static void write_design_cap(void) {
	uint16_t mah = (uint16_t)CONFIG_OWLET_GAUGE_DESIGN_CAP_MAH;
	wr16(0x00, 0x8000); wr16(0x00, 0x8000);
	wr8(0x3E, 82); wr8(0x3F, 0);
	uint8_t blk[32];
	if (i2c_burst_read(i2c_dev, GA_ADDR, 0x40, blk, 32) != 0) return;
	blk[10] = (uint8_t)(mah >> 8); blk[11] = (uint8_t)mah;
	if (i2c_burst_write(i2c_dev, GA_ADDR, 0x40, blk, 32) != 0) return;
	uint8_t sum = 0; for (int i = 0; i < 32; i++) sum += blk[i];
	wr8(0x60, (uint8_t)(0xFF - sum));
	wr16(0x00, 0x0020);
}
static int gauge_init(void) {
	if (!device_is_ready(i2c_dev)) return -ENODEV;
	write_design_cap();
	return 0;
}
SYS_INIT(gauge_init, APPLICATION, 85);
#endif
