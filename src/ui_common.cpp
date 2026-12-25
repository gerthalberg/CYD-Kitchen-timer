#include "ui_common.h"

#include "timers.h"

static constexpr uint32_t TIMER_COLORS[NUM_TIMERS] = {
    0xC0501A, // orange
    0x1F6FB2, // blue
    0x1E8449, // green
    0x7D3C98, // purple
};

lv_color_t ui_timer_color(int idx)
{
  return lv_color_hex(TIMER_COLORS[idx & 3]);
}

void ui_make_plain(lv_obj_t *obj)
{
  lv_obj_set_style_border_width(obj, 0, 0);
  lv_obj_set_style_radius(obj, 0, 0);
  lv_obj_set_style_pad_all(obj, 0, 0);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

lv_obj_t *ui_make_button(lv_obj_t *parent, const char *text, lv_coord_t w, lv_coord_t h)
{
  lv_obj_t *btn = lv_btn_create(parent);
  lv_obj_set_size(btn, w, h);
  lv_obj_set_style_bg_color(btn, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_20, 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_40, LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn, 10, 0);
  lv_obj_set_style_shadow_width(btn, 0, 0);
  lv_obj_set_style_border_width(btn, 0, 0);
  lv_obj_set_style_opa(btn, LV_OPA_40, LV_STATE_DISABLED);

  lv_obj_t *label = lv_label_create(btn);
  lv_obj_set_style_text_font(label, &font_ui_28, 0);
  lv_obj_set_style_text_color(label, lv_color_white(), 0);
  lv_label_set_text(label, text);
  lv_obj_center(label);
  return btn;
}
