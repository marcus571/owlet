// 诊断屏（横屏）：读 BQ25890H 关键寄存器显示，供无示波器/J-Link 排查充电振荡。
#include <lvgl.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <stdio.h>
#include "screen_diag.h"
#include "util.h"
#include "../assets/custom_fonts.h"

#define BQ_NODE DT_NODELABEL(bq25890h)
#define BQ_ADDR CONFIG_OWLET_CHARGER_I2C_ADDR

static const struct device *i2c_dev = DEVICE_DT_GET(DT_BUS(BQ_NODE));

static uint8_t rd(uint8_t r) {
	uint8_t v = 0;
	i2c_reg_read_byte(i2c_dev, BQ_ADDR, r, &v);
	return v;
}

void draw_diag(lv_obj_t *c) {
	lv_draw_label_dsc_t ld;
	init_label_dsc(&ld, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);
	char t[24];

	lv_draw_rect_dsc_t line; init_rect_dsc(&line, LVGL_FOREGROUND);
	lv_canvas_draw_rect(c, 81, 2, 1, 64, &line);

	snprintf(t, sizeof(t), "C:%02X", rd(0x0C));
	lv_canvas_draw_text(c, 3, 2, 78, &ld, t);
	snprintf(t, sizeof(t), "E:%02X", rd(0x0E));
	lv_canvas_draw_text(c, 3, 18, 78, &ld, t);
	snprintf(t, sizeof(t), "13:%02X", rd(0x13));
	lv_canvas_draw_text(c, 3, 34, 78, &ld, t);
	snprintf(t, sizeof(t), "B:%02X", rd(0x0B));
	lv_canvas_draw_text(c, 3, 50, 78, &ld, t);

	snprintf(t, sizeof(t), "VB:%u", 2600u + (uint32_t)(rd(0x11) & 0x7F) * 100u);
	lv_canvas_draw_text(c, 85, 2, 74, &ld, t);
	snprintf(t, sizeof(t), "I:%u", (uint32_t)(rd(0x12) & 0x7F) * 50u);
	lv_canvas_draw_text(c, 85, 18, 74, &ld, t);
	snprintf(t, sizeof(t), "S:%u", (uint32_t)(rd(0x04) & 0x7F) * 64u);
	lv_canvas_draw_text(c, 85, 34, 74, &ld, t);
	snprintf(t, sizeof(t), "0:%02X D:%02X", rd(0x00), rd(0x0D));
	lv_canvas_draw_text(c, 85, 50, 74, &ld, t);
}
