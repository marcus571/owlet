#pragma once
#include <lvgl.h>
#include <stdint.h>
struct charge_summary {
	uint32_t duration_s;
	uint32_t charged_mah;
	uint16_t design_mah;
	uint8_t soh;
};
void draw_charge_summary(lv_obj_t *canvas, const struct charge_summary *s);
