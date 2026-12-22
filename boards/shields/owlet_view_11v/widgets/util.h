#pragma once
#include <lvgl.h>
#include <string.h>
#include <zmk/endpoints.h>

#define SCREEN_CANVAS_W 160
#define SCREEN_CANVAS_H 68

#define LVGL_BACKGROUND \
	IS_ENABLED(CONFIG_OWLET_VIEW_WIDGET_INVERTED) ? lv_color_black() : lv_color_white()
#define LVGL_FOREGROUND \
	IS_ENABLED(CONFIG_OWLET_VIEW_WIDGET_INVERTED) ? lv_color_white() : lv_color_black()

struct status_state {
	uint8_t battery;
	bool charging;
#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
	struct zmk_endpoint_instance selected_endpoint;
	int active_profile_index;
	bool active_profile_connected;
	bool active_profile_bonded;
	bool usb_hid_ready;
	uint8_t layer_index;
	uint32_t layer_mask;
#else
	bool connected;
#endif
};

void fill_background(lv_obj_t *canvas);
void init_rect_dsc(lv_draw_rect_dsc_t *rect_dsc, lv_color_t bg_color);
void init_line_dsc(lv_draw_line_dsc_t *line_dsc, lv_color_t color, uint8_t width);
void init_label_dsc(lv_draw_label_dsc_t *label_dsc, lv_color_t color, const lv_font_t *font, lv_text_align_t align);

/* 竖屏画字：屏幕把缓冲逆时针转90°观看，+x 朝上。
   让词从上往下读 → 反序绘制；t_top=词首距屏幕顶端距离，u=横向位置(0..67)。
   字模用 cherry12_rot（advance=12）。 */
static inline void owlet_vtext(lv_obj_t *c, lv_coord_t t_top, lv_coord_t u, const char *s, const lv_draw_label_dsc_t *dsc) {
	int len = (int)strlen(s);
	if (len <= 0) return;
	if (len > 23) len = 23;
	char rev[24];
	for (int i = 0; i < len; i++) rev[i] = s[len - 1 - i];
	rev[len] = '\0';
	lv_coord_t x = (lv_coord_t)(159 - t_top - (len - 1) * 12);
	lv_canvas_draw_text(c, x, u, 160, dsc, rev);
}
