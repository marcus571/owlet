/*
 * battery.c — 左栏：大电池轮廓 + 点阵填充 + 左侧充电闪电 + 电量文字
 * 2026-12-29：电量文字改 "BQ27441.MAX17048"（如 15.14，无 %）。
 */
#include <zephyr/kernel.h>
#include <stdio.h>
#include <string.h>
#include "battery.h"
#include "../assets/custom_fonts.h"
#include "owlet_gauge_bq27441.h"

LV_IMG_DECLARE(battery);
LV_IMG_DECLARE(battery_mask);
LV_IMG_DECLARE(bolt_large);

#define BATTERY_X 16
#define BATTERY_Y 4
#define BATTERY_H 45
#define FILL_X 19
#define FILL_W 14
#define FILL_TOP 10
#define FILL_BOTTOM 45
#define FILL_H_MAX 36
#define BOLT_AREA_LEFT 0
#define BOLT_AREA_RIGHT BATTERY_X
#define PCT_X 0
#define PCT_Y 52
#define PCT_W 53
#define MASK_PALETTE_BYTES 8
#define MASK_ROW_BYTES ((FILL_W + 7) / 8)
#define SUB_MASK_BUF_SIZE (MASK_PALETTE_BYTES + FILL_H_MAX * MASK_ROW_BYTES)
static uint8_t sub_mask_buf[SUB_MASK_BUF_SIZE];

static void draw_battery_outline(lv_obj_t *canvas) {
	lv_draw_img_dsc_t img_dsc; lv_draw_img_dsc_init(&img_dsc);
	lv_canvas_draw_img(canvas, BATTERY_X, BATTERY_Y, &battery, &img_dsc);
}
static void draw_battery_fill(lv_obj_t *canvas, uint8_t level) {
	if (level == 0) return;
	int fill_h = (level * FILL_H_MAX) / 100;
	if (fill_h > FILL_H_MAX) fill_h = FILL_H_MAX;
	if (fill_h == 0) fill_h = 1;
	int skip_rows = FILL_H_MAX - fill_h;
	const uint8_t *src = (const uint8_t *)battery_mask.data;
	memcpy(sub_mask_buf, src, MASK_PALETTE_BYTES);
	memcpy(sub_mask_buf + MASK_PALETTE_BYTES, src + MASK_PALETTE_BYTES + skip_rows * MASK_ROW_BYTES, fill_h * MASK_ROW_BYTES);
	lv_img_dsc_t sub_dsc;
	sub_dsc.header.cf = LV_IMG_CF_INDEXED_1BIT;
	sub_dsc.header.always_zero = 0;
	sub_dsc.header.reserved = 0;
	sub_dsc.header.w = FILL_W;
	sub_dsc.header.h = fill_h;
	sub_dsc.data_size = MASK_PALETTE_BYTES + fill_h * MASK_ROW_BYTES;
	sub_dsc.data = sub_mask_buf;
	int fill_y = FILL_BOTTOM - fill_h + 1;
	lv_draw_img_dsc_t img_dsc; lv_draw_img_dsc_init(&img_dsc);
	lv_canvas_draw_img(canvas, FILL_X, fill_y, &sub_dsc, &img_dsc);
}
static void draw_battery_charging(lv_obj_t *canvas) {
	int bolt_w = bolt_large.header.w;
	int bolt_h = bolt_large.header.h;
	int area_w = BOLT_AREA_RIGHT - BOLT_AREA_LEFT;
	int bolt_x = BOLT_AREA_LEFT + (area_w - bolt_w) / 2;
	int bolt_y = BATTERY_Y + (BATTERY_H - bolt_h) / 2;
	lv_draw_img_dsc_t img_dsc; lv_draw_img_dsc_init(&img_dsc);
	lv_canvas_draw_img(canvas, bolt_x, bolt_y, &bolt_large, &img_dsc);
}
static void draw_battery_level(lv_obj_t *canvas, uint8_t level) {
	lv_draw_label_dsc_t label_dsc;
	init_label_dsc(&label_dsc, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);
	char text[12];
#if IS_ENABLED(CONFIG_OWLET_GAUGE_BQ27441)
	snprintf(text, sizeof(text), "%u.%u", owlet_gauge_bq27441_soc(), level);
#else
	snprintf(text, sizeof(text), "%u%%", level);
#endif
	lv_canvas_draw_text(canvas, PCT_X, PCT_Y, PCT_W, &label_dsc, text);
}
void draw_battery_status(lv_obj_t *canvas, const struct status_state *state) {
	draw_battery_outline(canvas);
	draw_battery_fill(canvas, state->battery);
	draw_battery_level(canvas, state->battery);
	if (state->charging) draw_battery_charging(canvas);
}
