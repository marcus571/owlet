#include "widgets/screen.h"
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);
#include "assets/pixel_operator_mono.c"
#include "assets/custom_fonts.h"

#if IS_ENABLED(CONFIG_OWLET_VIEW_WIDGET_STATUS)
static struct zmk_widget_screen screen_widget;
#endif

lv_obj_t *zmk_display_status_screen() {
	lv_obj_t *screen;
#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
	/* 横屏左=竖屏上 → 顺时针 90°；若方向反改 LV_DISP_ROT_270 */
	lv_disp_set_rotation(lv_disp_get_default(), LV_DISP_ROT_90);
#endif
	screen = lv_obj_create(NULL);
#if IS_ENABLED(CONFIG_OWLET_VIEW_WIDGET_STATUS)
	zmk_widget_screen_init(&screen_widget, screen);
	lv_obj_align(zmk_widget_screen_obj(&screen_widget), LV_ALIGN_TOP_LEFT, 0, 0);
#endif
	return screen;
}
