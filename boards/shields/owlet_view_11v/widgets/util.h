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

/* 竖排：词从上往下读（反序）。t_top=词首距顶端距离，u=横向位置。advance=12。 */
static inline void owlet_vtext(lv_obj_t *c, lv_coord_t t_top, lv_coord_t u, const char *s, const lv_draw_label_dsc_t *dsc) {
	int len = (int)strlen(s);
	if (len <= 0) return;
	if (len > 23) len = 23;
	char rev[24];
	for (int i = 0; i < len; i++) rev[i] = s[len - 1 - i];
	rev[len] = '\0';
	lv_coord_t x = (lv_coord_t)(159 - t_top - len * 12);
	lv_canvas_draw_text(c, x, u, 160, (lv_draw_label_dsc_t *)dsc, rev);
}

/* 横排单字步距：正常7；冒号/逗号4(左1px右2px)；小数点3(左右各1px)；空格4。 */
static inline int owlet_hadv(char c) {
	if (c == ':' || c == ',') return 4;
	if (c == '.') return 3;
	if (c == ' ') return 4;
	return 7;
}
/* 横排单字左移量：冒号/逗号/小数点左移2 → 内容落 u+1，左隔1px。 */
static inline int owlet_hshift(char c) {
	if (c == ':' || c == ',' || c == '.') return -2;
	return 0;
}
/* 横排：词从左往右读。t=行顶端距屏幕顶端距离，u_start=行起点。行高12。 */
static inline void owlet_htext(lv_obj_t *c, lv_coord_t t, lv_coord_t u_start, const char *s, const lv_draw_label_dsc_t *dsc) {
	lv_coord_t x = (lv_coord_t)(159 - t - 12);
	lv_coord_t u = u_start;
	char ch[2] = {0, 0};
	for (int i = 0; s[i]; i++) {
		ch[0] = s[i];
		if (s[i] != ' ') lv_canvas_draw_text(c, x, (lv_coord_t)(u + owlet_hshift(s[i])), 16, (lv_draw_label_dsc_t *)dsc, ch);
		u = (lv_coord_t)(u + owlet_hadv(s[i]));
	}
}
