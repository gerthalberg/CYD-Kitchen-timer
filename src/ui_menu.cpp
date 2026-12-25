#include "ui_menu.h"

#include <Arduino.h>
#include <lvgl.h>

#include "audio.h"
#include "settings.h"
#include "ui_common.h"
#include "ui_main.h"

static constexpr uint32_t COLOR_ACCENT = 0x1F6FB2;

static lv_obj_t *scr;
static lv_obj_t *slider;
static lv_obj_t *value_label;

static void show_volume(int v)
{
  lv_slider_set_value(slider, v, LV_ANIM_OFF);
  lv_label_set_text_fmt(value_label, "%d", v);
}

// Applies and stores the volume and beeps at the new level.
static void set_volume(int v)
{
  v = constrain(v, 0, VOLUME_MAX);
  show_volume(v);
  audio_set_volume(v);
  settings_set_volume(v);
  audio_beep();
}

static void on_back(lv_event_t *) { ui_main_show(); }

static void on_minus(lv_event_t *) { set_volume(settings_volume() - 1); }

static void on_plus(lv_event_t *) { set_volume(settings_volume() + 1); }

static void on_slider(lv_event_t *e)
{
  const int v = lv_slider_get_value(slider);
  if (lv_event_get_code(e) == LV_EVENT_VALUE_CHANGED)
  {
    lv_label_set_text_fmt(value_label, "%d", v); // display only while dragging
    audio_set_volume(v);
  }
  else // LV_EVENT_RELEASED: save and beep
  {
    set_volume(v);
  }
}

static void on_test(lv_event_t *) { audio_preview_alarm(); }

void ui_menu_create()
{
  scr = lv_obj_create(nullptr);
  lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
  lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

  // Top bar
  lv_obj_t *bar = lv_obj_create(scr);
  ui_make_plain(bar);
  lv_obj_set_size(bar, LV_PCT(100), BAR_H);
  lv_obj_set_style_bg_color(bar, lv_color_hex(COLOR_BAR), 0);

  lv_obj_t *back = ui_make_button(bar, LV_SYMBOL_LEFT, 64, 40);
  lv_obj_align(back, LV_ALIGN_LEFT_MID, 4, 0);
  lv_obj_add_event_cb(back, on_back, LV_EVENT_CLICKED, nullptr);

  lv_obj_t *title = lv_label_create(bar);
  lv_obj_set_style_text_font(title, &font_ui_28, 0);
  lv_obj_set_style_text_color(title, lv_color_white(), 0);
  lv_label_set_text(title, "Indstillinger");
  lv_obj_align(title, LV_ALIGN_LEFT_MID, 84, 0);

  // Volume
  lv_obj_t *cap = lv_label_create(scr);
  lv_obj_set_style_text_font(cap, &font_ui_28, 0);
  lv_obj_set_style_text_color(cap, lv_color_white(), 0);
  lv_label_set_text(cap, LV_SYMBOL_VOLUME_MAX "  Lydstyrke");
  lv_obj_set_pos(cap, 16, BAR_H + 20);

  lv_obj_t *minus = ui_make_button(scr, "-", 64, 56);
  lv_obj_set_pos(minus, 16, BAR_H + 70);
  lv_obj_add_event_cb(minus, on_minus, LV_EVENT_CLICKED, nullptr);

  slider = lv_slider_create(scr);
  lv_slider_set_range(slider, 0, VOLUME_MAX);
  lv_obj_set_size(slider, 236, 14);
  lv_obj_set_pos(slider, 104, BAR_H + 91);
  lv_obj_set_style_bg_color(slider, lv_color_hex(0x333333), LV_PART_MAIN);
  lv_obj_set_style_bg_color(slider, lv_color_hex(COLOR_ACCENT), LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(slider, lv_color_white(), LV_PART_KNOB);
  lv_obj_set_style_pad_all(slider, 8, LV_PART_KNOB);
  lv_obj_set_ext_click_area(slider, 20); // easier to hit with a wet finger
  lv_obj_add_event_cb(slider, on_slider, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(slider, on_slider, LV_EVENT_RELEASED, nullptr);

  lv_obj_t *plus = ui_make_button(scr, "+", 64, 56);
  lv_obj_set_pos(plus, 364, BAR_H + 70);
  lv_obj_add_event_cb(plus, on_plus, LV_EVENT_CLICKED, nullptr);

  value_label = lv_label_create(scr);
  lv_obj_set_style_text_font(value_label, &font_num_36, 0);
  lv_obj_set_style_text_color(value_label, lv_color_white(), 0);
  lv_obj_set_width(value_label, 40);
  lv_obj_set_style_text_align(value_label, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_set_pos(value_label, 432, BAR_H + 78);

  // Test
  lv_obj_t *test = ui_make_button(scr, LV_SYMBOL_BELL "  Test alarm", 220, 52);
  lv_obj_set_pos(test, 16, BAR_H + 150);
  lv_obj_add_event_cb(test, on_test, LV_EVENT_CLICKED, nullptr);
}

void ui_menu_on_encoder(int detents)
{
  if (lv_scr_act() != scr || detents == 0)
    return;
  set_volume(settings_volume() + detents);
}

void ui_menu_open()
{
  show_volume(settings_volume());
  lv_scr_load(scr);
}
