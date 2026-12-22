#pragma once
#include <lvgl.h>
#include <owlet_charger_event.h>

void draw_charge_screen(lv_obj_t *canvas, struct owlet_charger_state_changed *s);
