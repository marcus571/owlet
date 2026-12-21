#include <zephyr/kernel.h>
#include <stdio.h>
#include "layer.h"
#include "../assets/custom_fonts.h"
LV_IMG_DECLARE(layer);

#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
#define ICON_X 8
#define ICON_Y 130
#define TXT_X 42
#define TXT_Y 138
#else
#define CENTER_X 133
#define ICON_X 118
#define ICON_Y 14
#define DOTS_Y 58
#define DOT_SIZE 5
#define DOT_GAP 4
#define MAX_DOTS 5
#endif

static void draw_layer_icon(lv_obj_t *c) {
	lv_draw_img_dsc_t d; lv_draw_img_dsc_init(&d);
	lv_canvas_draw_img(c, ICON_X, ICON_Y, &layer, &d);
}
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
void draw_layer_status(lv_obj_t *c, const struct status_state *s) {
	draw_layer_icon(c);
	lv_draw_label_dsc_t ld; init_label_dsc(&ld, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_LEFT);
	char t[8]; snprintf(t, sizeof(t), "L%u", s->layer_index);
	lv_canvas_draw_text(c, TXT_X, TXT_Y, 24, &ld, t);
}
#else
static void draw_layer_dots(lv_obj_t *c, const struct status_state *s) {
	uint32_t mask = s->layer_mask; uint8_t highest = s->layer_index;
	uint8_t act[32]; int count = 0;
	for (int i = 0; i < 32; i++) if (mask & (1U << i)) act[count++] = i;
	if (!count) return;
	int start = 0; if (count > MAX_DOTS) { start = count - MAX_DOTS; count = MAX_DOTS; }
	int total = count * DOT_SIZE + (count - 1) * DOT_GAP;
	int sx = CENTER_X - total / 2;
	for (int j = 0; j < count; j++) {
		int idx = act[start + j]; int x = sx + j * (DOT_SIZE + DOT_GAP);
		lv_draw_rect_dsc_t fg; init_rect_dsc(&fg, LVGL_FOREGROUND);
		lv_canvas_draw_rect(c, x, DOTS_Y, DOT_SIZE, DOT_SIZE, &fg);
		if (idx != highest) {
			lv_draw_rect_dsc_t bg; init_rect_dsc(&bg, LVGL_BACKGROUND);
			lv_canvas_draw_rect(c, x + 1, DOTS_Y + 1, DOT_SIZE - 2, DOT_SIZE - 2, &bg);
		}
	}
}
void draw_layer_status(lv_obj_t *c, const struct status_state *s) { draw_layer_icon(c); draw_layer_dots(c, s); }
#endif
