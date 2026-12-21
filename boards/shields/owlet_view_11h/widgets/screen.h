#pragma once
#include <lvgl.h>
#include <zephyr/kernel.h>
#include "util.h"

enum screen_id { SCREEN_0 = 0, SCREEN_1 };

struct zmk_widget_screen {
	sys_snode_t node;
	lv_obj_t *obj;
	lv_color_t cbuf[SCREEN_CANVAS_W * SCREEN_CANVAS_H];
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	lv_obj_t *vcanvas;                              /* 68x160 离屏竖画布 */
	lv_color_t vbuf[SCREEN_CANVAS_W * SCREEN_CANVAS_H];
#endif
	struct status_state state;
	enum screen_id current_screen;
	bool user_override;
};

int zmk_widget_screen_init(struct zmk_widget_screen *widget, lv_obj_t *parent);
lv_obj_t *zmk_widget_screen_obj(struct zmk_widget_screen *widget);
void zmk_widget_screen_toggle(void);
