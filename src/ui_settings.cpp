#include "ui_settings.h"

#include <Arduino.h>
#include <lvgl.h>
#include <math.h>

#include "timers.h"
#include "ui_common.h"
#include "ui_main.h"

// Layout (480x272):
//   Top (BAR_H): back button, title ("Timer N" in the timer's colour), Start button on the right
//   Left column: 4 quick picks
//   Centre: dial (drag), with the selected value in large digits in the middle
//   Right column: the "timer" (hours) and "min" fields

static constexpr int QUICK_COUNT = 4;
static constexpr uint32_t QUICK_MIN[QUICK_COUNT] = {2, 5, 10, 14};
static constexpr int QUICK_X = 8;
static constexpr int QUICK_W = 120;
static constexpr int QUICK_H = 48;
static constexpr int QUICK_GAP = 6;

static constexpr int DIAL_SIZE = 212;
static constexpr int DIAL_X = 138;
static constexpr int DIAL_Y = BAR_H + 6;
static constexpr int DIAL_DEAD_R = 28; // touches closer to the centre are ignored (unstable angle)
static constexpr int ARC_W = 16;

static constexpr int FIELD_X = 358;
static constexpr int FIELD_W = 114;
static constexpr int FIELD_H = 100;
static constexpr int FIELD_GAP = 6;

static constexpr int MAX_HOURS = 24;
static constexpr uint32_t COLOR_FIELD = 0x2A2A2A;
static constexpr uint32_t COLOR_ARC_BG = 0x333333;

static lv_obj_t *scr;
static lv_obj_t *title;
static lv_obj_t *btn_start;
static lv_obj_t *quick_btns[QUICK_COUNT];
static lv_obj_t *dial;
static lv_obj_t *arc;
static lv_obj_t *dial_value;
static lv_obj_t *dial_unit;
static lv_obj_t *field_h, *field_h_value;
static lv_obj_t *field_m, *field_m_value;

static int cur_idx = 0;
static int hours = 0;
static int minutes = 0;
static bool edit_hours = false;

// Drag state
static bool dragging = false;
static float last_angle = 0;
static float step_acc = 0; // fractions of a step not yet applied

// ---------- Display ----------
static void style_field(lv_obj_t *field, bool selected)
{
  const lv_color_t c = selected ? ui_timer_color(cur_idx) : lv_color_hex(COLOR_FIELD);
  lv_obj_set_style_bg_color(field, c, 0);
  lv_obj_set_style_border_width(field, selected ? 3 : 0, 0);
  lv_obj_set_style_border_color(field, lv_color_white(), 0);
}

static void refresh()
{
  lv_label_set_text_fmt(field_h_value, "%d", hours);
  lv_label_set_text_fmt(field_m_value, "%02d", minutes);
  style_field(field_h, edit_hours);
  style_field(field_m, !edit_hours);

  if (edit_hours)
  {
    lv_label_set_text_fmt(dial_value, "%d", hours);
    lv_label_set_text(dial_unit, "timer");
    lv_arc_set_range(arc, 0, MAX_HOURS);
    lv_arc_set_value(arc, hours);
  }
  else
  {
    lv_label_set_text_fmt(dial_value, "%02d", minutes);
    lv_label_set_text(dial_unit, "min");
    lv_arc_set_range(arc, 0, 60);
    lv_arc_set_value(arc, minutes);
  }

  if (hours == 0 && minutes == 0)
    lv_obj_add_state(btn_start, LV_STATE_DISABLED);
  else
    lv_obj_clear_state(btn_start, LV_STATE_DISABLED);
}

// Adds steps to the selected value. Minutes overflow into the hours like on a mechanical clock.
// Returns false if the value hit a limit (00:00 or 24:00).
static bool apply_steps(int steps)
{
  bool clamped = false;
  if (edit_hours)
  {
    int h = hours + steps;
    if (h < 0) { h = 0; clamped = true; }
    if (h > MAX_HOURS) { h = MAX_HOURS; clamped = true; }
    hours = h;
  }
  else
  {
    int total = hours * 60 + minutes + steps;
    if (total < 0) { total = 0; clamped = true; }
    if (total > MAX_HOURS * 60) { total = MAX_HOURS * 60; clamped = true; }
    hours = total / 60;
    minutes = total % 60;
  }
  if (hours == MAX_HOURS)
    minutes = 0; // max. 24:00
  return !clamped;
}

// ---------- Dial: dragging ----------
// Angle in degrees, 0 = 3 o'clock, increasing clockwise (the screen's y axis points down).
static bool touch_angle(float &angle_deg)
{
  lv_point_t p;
  lv_indev_get_point(lv_indev_get_act(), &p);
  lv_area_t a;
  lv_obj_get_coords(dial, &a);
  const float dx = p.x - (a.x1 + a.x2) / 2.0f;
  const float dy = p.y - (a.y1 + a.y2) / 2.0f;
  if (dx * dx + dy * dy < DIAL_DEAD_R * DIAL_DEAD_R)
    return false;
  angle_deg = atan2f(dy, dx) * 180.0f / (float)M_PI;
  return true;
}

static void on_dial_event(lv_event_t *e)
{
  const lv_event_code_t code = lv_event_get_code(e);
  float angle;

  if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING)
  {
    if (!touch_angle(angle))
    {
      dragging = false; // in the dead zone: start over when the finger comes out again
      return;
    }
    if (!dragging)
    {
      dragging = true;
      last_angle = angle;
      step_acc = 0;
      return;
    }
    float delta = angle - last_angle;
    if (delta > 180)
      delta -= 360;
    else if (delta < -180)
      delta += 360;
    last_angle = angle;

    const float steps_per_rev = edit_hours ? (float)MAX_HOURS : 60.0f;
    step_acc += delta * steps_per_rev / 360.0f;
    const int steps = (int)step_acc; // truncates towards 0: whole steps (snap)
    if (steps != 0)
    {
      step_acc -= steps;
      if (!apply_steps(steps))
        step_acc = 0; // at a limit: reverse immediately when dragged back
      refresh();
    }
  }
  else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST)
  {
    dragging = false;
  }
}

// ---------- Buttons and fields ----------
static void on_back(lv_event_t *)
{
  ui_main_show();
}

static void on_start(lv_event_t *)
{
  const uint32_t secs = (uint32_t)(hours * 60 + minutes) * 60;
  if (secs == 0)
    return;
  timers_start_new(cur_idx, secs);
  ui_main_show();
}

static void on_quick(lv_event_t *e)
{
  const uint32_t mins = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  timers_start_new(cur_idx, mins * 60);
  ui_main_show();
}

static void on_field(lv_event_t *e)
{
  edit_hours = lv_event_get_user_data(e) != nullptr;
  refresh();
}

static lv_obj_t *create_field(int y, const char *caption, lv_obj_t **value_label, bool is_hours)
{
  lv_obj_t *f = lv_obj_create(scr);
  ui_make_plain(f);
  lv_obj_set_size(f, FIELD_W, FIELD_H);
  lv_obj_set_pos(f, FIELD_X, y);
  lv_obj_set_style_radius(f, 12, 0);
  lv_obj_set_style_bg_opa(f, LV_OPA_COVER, 0);
  lv_obj_add_event_cb(f, on_field, LV_EVENT_PRESSED, is_hours ? (void *)1 : nullptr);

  lv_obj_t *cap = lv_label_create(f);
  lv_obj_set_style_text_color(cap, lv_color_white(), 0);
  lv_obj_set_style_text_opa(cap, LV_OPA_80, 0);
  lv_label_set_text(cap, caption);
  lv_obj_align(cap, LV_ALIGN_TOP_MID, 0, 6);

  *value_label = lv_label_create(f);
  lv_obj_set_style_text_font(*value_label, &font_num_48, 0);
  lv_obj_set_style_text_color(*value_label, lv_color_white(), 0);
  lv_obj_align(*value_label, LV_ALIGN_BOTTOM_MID, 0, -6);
  return f;
}

void ui_settings_create()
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

  title = lv_label_create(bar);
  lv_obj_set_style_text_font(title, &font_ui_28, 0);
  lv_obj_align(title, LV_ALIGN_LEFT_MID, 84, 0);

  btn_start = ui_make_button(bar, LV_SYMBOL_PLAY "  Start", 140, 40);
  lv_obj_align(btn_start, LV_ALIGN_RIGHT_MID, -4, 0);
  lv_obj_set_style_bg_opa(btn_start, LV_OPA_COVER, 0);
  lv_obj_add_event_cb(btn_start, on_start, LV_EVENT_CLICKED, nullptr);

  // Quick picks
  for (int q = 0; q < QUICK_COUNT; q++)
  {
    char text[12];
    snprintf(text, sizeof(text), "%lu min", (unsigned long)QUICK_MIN[q]);
    lv_obj_t *b = ui_make_button(scr, text, QUICK_W, QUICK_H);
    lv_obj_set_pos(b, QUICK_X, BAR_H + 6 + q * (QUICK_H + QUICK_GAP));
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(b, on_quick, LV_EVENT_CLICKED, (void *)(uintptr_t)QUICK_MIN[q]);
    quick_btns[q] = b;
  }

  // Dial: a clickable circle that captures drags. The arc and the labels are display only.
  dial = lv_obj_create(scr);
  ui_make_plain(dial);
  lv_obj_set_size(dial, DIAL_SIZE, DIAL_SIZE);
  lv_obj_set_pos(dial, DIAL_X, DIAL_Y);
  lv_obj_set_style_radius(dial, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(dial, lv_color_hex(0x141414), 0);
  lv_obj_set_style_bg_opa(dial, LV_OPA_COVER, 0);
  lv_obj_add_flag(dial, LV_OBJ_FLAG_PRESS_LOCK); // keep dragging even if the finger slides off
  lv_obj_add_event_cb(dial, on_dial_event, LV_EVENT_ALL, nullptr);

  arc = lv_arc_create(dial);
  lv_obj_set_size(arc, DIAL_SIZE - 8, DIAL_SIZE - 8);
  lv_obj_center(arc);
  lv_obj_clear_flag(arc, LV_OBJ_FLAG_CLICKABLE);
  lv_arc_set_rotation(arc, 270); // 0 at the top
  lv_arc_set_bg_angles(arc, 0, 360);
  lv_obj_set_style_arc_width(arc, ARC_W, LV_PART_MAIN);
  lv_obj_set_style_arc_color(arc, lv_color_hex(COLOR_ARC_BG), LV_PART_MAIN);
  lv_obj_set_style_arc_width(arc, ARC_W, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(arc, false, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(arc, lv_color_white(), LV_PART_KNOB);
  lv_obj_set_style_pad_all(arc, 4, LV_PART_KNOB);

  dial_value = lv_label_create(dial);
  lv_obj_set_style_text_font(dial_value, &font_num_48, 0);
  lv_obj_set_style_text_color(dial_value, lv_color_white(), 0);
  lv_obj_align(dial_value, LV_ALIGN_CENTER, 0, -8);

  dial_unit = lv_label_create(dial);
  lv_obj_set_style_text_color(dial_unit, lv_color_hex(COLOR_TEXT_DIM), 0);
  lv_obj_align(dial_unit, LV_ALIGN_CENTER, 0, 30);

  // Fields
  field_h = create_field(BAR_H + 6, "timer", &field_h_value, true);
  field_m = create_field(BAR_H + 6 + FIELD_H + FIELD_GAP, "min", &field_m_value, false);
}

void ui_settings_on_encoder(int detents)
{
  if (lv_scr_act() != scr || detents == 0)
    return;
  apply_steps(detents); // same rules as the dial: minute overflow, 0:00–24:00
  refresh();
}

void ui_settings_open(int idx)
{
  cur_idx = idx;
  const lv_color_t c = ui_timer_color(idx);
  lv_label_set_text_fmt(title, "Timer %d", idx + 1);
  lv_obj_set_style_text_color(title, c, 0);
  for (auto *b : quick_btns)
  {
    lv_obj_set_style_bg_color(b, c, 0);
    lv_obj_set_style_bg_color(b, lv_color_lighten(c, LV_OPA_30), LV_STATE_PRESSED);
  }
  lv_obj_set_style_bg_color(btn_start, c, 0);
  lv_obj_set_style_bg_color(btn_start, lv_color_lighten(c, LV_OPA_30), LV_STATE_PRESSED);
  lv_obj_set_style_arc_color(arc, c, LV_PART_INDICATOR);

  // Start from the timer's set time (whole minutes), otherwise 0:00. The minutes field is selected.
  const uint32_t set_min = timers_set_seconds(idx) / 60;
  hours = set_min / 60;
  minutes = set_min % 60;
  edit_hours = false;
  dragging = false;
  refresh();
  lv_scr_load(scr);
}
