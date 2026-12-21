#include <zephyr/kernel.h>
#include <stdio.h>
#include <string.h>
#include "battery.h"
#include "../assets/custom_fonts.h"
LV_IMG_DECLARE(battery); LV_IMG_DECLARE(battery_mask); LV_IMG_DECLARE(bolt_large);

#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
#define BATTERY_X 24
#define BATTERY_Y 4
#define BOLT_X 12
#define BOLT_Y 20
#define PCT_X 10
#define PCT_Y 52
#define PCT_W 48
#else
#define BATTERY_X 16
#define BATTERY_Y 4
#define BOLT_X 0
#define BOLT_Y 14
#define PCT_X 2
#define PCT_Y 52
#define PCT_W 48
#endif
#define BATTERY_H 45
#define FILL_X (BATTERY_X + 3)
#define FILL_W 14
#define FILL_BOTTOM 45
#define FILL_H_MAX 36
#define MASK_PALETTE_BYTES 8
#define MASK_ROW_BYTES ((FILL_W + 7) / 8)
#define SUB_MASK_BUF_SIZE (MASK_PALETTE_BYTES + FILL_H_MAX * MASK_ROW_BYTES)
static uint8_t sub_mask_buf[SUB_MASK_BUF_SIZE];

static void draw_battery_outline(lv_obj_t *c) {
	lv_draw_img_dsc_t d; lv_draw_img_dsc_init(&d);
	lv_canvas_draw_img(c, BATTERY_X, BATTERY_Y, &battery, &d);
}
static void draw_battery_fill(lv_obj_t *c, uint8_t level) {
	if (!level) return;
	int fh = (level * FILL_H_MAX) / 100; if (fh > FILL_H_MAX) fh = FILL_H_MAX; if (!fh) fh = 1;
	int skip = FILL_H_MAX - fh;
	const uint8_t *src = (const uint8_t *)battery_mask.data;
	memcpy(sub_mask_buf, src, MASK_PALETTE_BYTES);
	memcpy(sub_mask_buf + MASK_PALETTE_BYTES, src + MASK_PALETTE_BYTES + skip * MASK_ROW_BYTES, fh * MASK_ROW_BYTES);
	lv_img_dsc_t sub = { .header.cf = LV_IMG_CF_INDEXED_1BIT, .header.w = FILL_W, .header.h = fh,
		.data_size = MASK_PALETTE_BYTES + fh * MASK_ROW_BYTES, .data = sub_mask_buf };
	lv_draw_img_dsc_t d; lv_draw_img_dsc_init(&d);
	lv_canvas_draw_img(c, FILL_X, FILL_BOTTOM - fh + 1, &sub, &d);
}
static void draw_battery_charging(lv_obj_t *c) {
	lv_draw_img_dsc_t d; lv_draw_img_dsc_init(&d);
	lv_canvas_draw_img(c, BOLT_X, BOLT_Y, &bolt_large, &d);
}
static void draw_battery_level(lv_obj_t *c, uint8_t level) {
	lv_draw_label_dsc_t ld; init_label_dsc(&ld, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_CENTER);
	char t[8]; snprintf(t, sizeof(t), "%d%%", level);
	lv_canvas_draw_text(c, PCT_X, PCT_Y, PCT_W, &ld, t);
}
void draw_battery_status(lv_obj_t *c, const struct status_state *s) {
	draw_battery_outline(c); draw_battery_fill(c, s->battery); draw_battery_level(c, s->battery);
	if (s->charging) draw_battery_charging(c);
}
