#pragma once
// Shared UI helpers and colours for the main screen and the settings screens.

#include <lvgl.h>

constexpr int BAR_H = 48;
constexpr uint32_t COLOR_BAR = 0x1A1A1A;
constexpr uint32_t COLOR_TEXT_DIM = 0x8A8A8A;

// The timer's colour (0-3).
lv_color_t ui_timer_color(int idx);

// Removes border, rounding, padding and scrolling.
void ui_make_plain(lv_obj_t *obj);

// Button with a semi-transparent white background and a symbol/text in font_ui_28.
lv_obj_t *ui_make_button(lv_obj_t *parent, const char *text, lv_coord_t w, lv_coord_t h);
