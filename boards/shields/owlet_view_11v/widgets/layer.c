#include <lvgl.h>
#include "layer.h"
#include "../assets/custom_fonts.h"

#define DOT_SIZE 5
#define DOT_GAP  4
#define MAX_DOTS 5

void draw_layer_status(lv_obj_t *canvas, const struct status_state *state) {
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	lv_draw_img_dsc_t idsc; lv_draw_img_dsc_init(&idsc);
	lv_canvas_draw_img(canvas, 13, 19, &layer_rot, &idsc);
	uint32_t mask = state->layer_mask;
	uint8_t highest = state->layer_index;
	uint8_t active[32];
	int count = 0;
	for (int i = 0; i < 32; i++) if (mask & (1U << i)) active[count++] = (uint8_t)i;
	if (count > 0) {
		int start = 0;
		if (count > MAX_DOTS) { start = count - MAX_DOTS; count = MAX_DOTS; }
		int total_w = count * DOT_SIZE + (count - 1) * DOT_GAP;
		lv_coord_t u0 = (lv_coord_t)(34 - total_w / 2);
		lv_coord_t x = (lv_coord_t)(159 - 150 - DOT_SIZE);
		lv_draw_rect_dsc_t fg; init_rect_dsc(&fg, LVGL_FOREGROUND);
		lv_draw_rect_dsc_t bg; init_rect_dsc(&bg, LVGL_BACKGROUND);
		for (int j = 0; j < count; j++) {
			int li = active[start + j];
			lv_coord_t u = (lv_coord_t)(u0 + j * (DOT_SIZE + DOT_GAP));
			lv_canvas_draw_rect(canvas, x, u, DOT_SIZE, DOT_SIZE, &fg);
			if (li != highest) lv_canvas_draw_rect(canvas, x + 1, u + 1, DOT_SIZE - 2, DOT_SIZE - 2, &bg);
		}
	}
#else
	(void)state;
#endif
}
