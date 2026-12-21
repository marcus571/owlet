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
	/* 官方软件旋转：LVGL 自行处理 1bit 打包+旋转，flush 前转成面板 160x68。
	   横屏左=竖屏上 → ROT_90；若方向反改 LV_DISP_ROT_270。
	   注意：此 LVGL 版本 driver 为指针，用 ->sw_rotate。 */
	lv_disp_t *d = lv_disp_get_default();
	if (d && d->driver) {
		d->driver->sw_rotate = 1;
	}
	lv_disp_set_rotation(d, LV_DISP_ROT_90);
#endif
	screen = lv_obj_create(NULL);
#if IS_ENABLED(CONFIG_OWLET_VIEW_WIDGET_STATUS)
	zmk_widget_screen_init(&screen_widget, screen);
	lv_obj_align(zmk_widget_screen_obj(&screen_widget), LV_ALIGN_TOP_LEFT, 0, 0);
#endif
	return screen;
}
