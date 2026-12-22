#include <lvgl.h>
#include <stdio.h>
#include "layer.h"
#include "../assets/custom_fonts.h"

void draw_layer_status(lv_obj_t *canvas, const struct status_state *state) {
	lv_draw_label_dsc_t label;
	char t[8];
	snprintf(t, sizeof(t), "L%u", state->layer_index);
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	init_label_dsc(&label, LVGL_FOREGROUND, &cherry12_rot, LV_TEXT_ALIGN_LEFT);
	lv_canvas_draw_text(canvas, 112, 59, 60, &label, t);
#else
	init_label_dsc(&label, LVGL_FOREGROUND, &pixel_operator_mono, LV_TEXT_ALIGN_CENTER);
	lv_canvas_draw_text(canvas, 109, 24, 48, &label, t);
#endif
}
