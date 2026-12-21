#include "widgets/screen.h"
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>
LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);
#include "assets/pixel_operator_mono.c"
#include "assets/custom_fonts.h"

#if IS_ENABLED(CONFIG_OWLET_VIEW_WIDGET_STATUS)
static struct zmk_widget_screen screen_widget;
#endif

#if IS_ENABLED(CONFIG_OWLET_VIEW_VERTICAL)
/* 晚于显示驱动注册再开软件旋转，避免 d->driver 尚为 NULL 导致 sw_rotate 没设上→全白。
   横屏左=竖屏上 → ROT_90；方向反改 LV_DISP_ROT_270。 */
static int owlet_view_rotation_init(void) {
	lv_disp_t *d = lv_disp_get_default();
	if (d && d->driver) {
		d->driver->sw_rotate = 1;
		d->driver->full_refresh = 1;
		lv_disp_set_rotation(d, LV_DISP_ROT_90);
		lv_obj_invalidate(lv_scr_act());
	}
	return 0;
}
SYS_INIT(owlet_view_rotation_init, APPLICATION, 95);
#endif

lv_obj_t *zmk_display_status_screen() {
	lv_obj_t *screen = lv_obj_create(NULL);
#if IS_ENABLED(CONFIG_OWLET_VIEW_WIDGET_STATUS)
	zmk_widget_screen_init(&screen_widget, screen);
	lv_obj_align(zmk_widget_screen_obj(&screen_widget), LV_ALIGN_TOP_LEFT, 0, 0);
#endif
	return screen;
}
