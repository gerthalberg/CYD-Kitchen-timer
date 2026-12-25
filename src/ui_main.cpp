#include "ui_main.h"

#include <Arduino.h>
#include <lvgl.h>

#include "timers.h"
#include "ui_common.h"
#include "ui_menu.h"
#include "ui_settings.h"

// ---------- Layout ----------
static constexpr int TILE_W = 232;
static constexpr int TILE_H = 104;
static constexpr int TILE_X[2] = {4, 244};
static constexpr int TILE_Y[2] = {54, 164};
static constexpr int BTN_W = 48;
static constexpr int BTN_H = 44;

static constexpr uint32_t COLOR_BATT_LOW = 0xE53935;

static constexpr uint32_t BLINK_HALF_PERIOD_MS = 500;

struct TimerView
{
  lv_obj_t *tile;
  lv_obj_t *name_label;
  lv_obj_t *time_label; // remaining time, or the overrun during an alarm
  lv_obj_t *set_label;  // set time, only visible during an alarm
  lv_obj_t *btn_start;
  lv_obj_t *btn_start_label;
  lv_obj_t *btn_reset;
  // Last shown values, so only changes are drawn
  uint32_t shown_s;
  TimerState shown_state;
  bool shown_blink;
  bool valid;
};

static lv_obj_t *main_scr;
static TimerView views[NUM_TIMERS];
static lv_obj_t *clock_label;
static lv_obj_t *date_label;
static lv_obj_t *wifi_label;
static lv_obj_t *batt_label;

static int idx_of(lv_event_t *e) { return (int)(intptr_t)lv_event_get_user_data(e); }

// ---------- Events ----------
static void on_tile_clicked(lv_event_t *e)
{
  const int i = idx_of(e);
  switch (timers_state(i))
  {
  case TimerState::Alarm:
    timers_stop_alarm(i);
    break;
  case TimerState::Running:
    break; // a running timer does not open the settings
  default:
    ui_settings_open(i);
    break;
  }
  ui_main_refresh_timers();
}

static void on_start_clicked(lv_event_t *e)
{
  timers_toggle(idx_of(e));
  ui_main_refresh_timers();
}

static void on_reset_clicked(lv_event_t *e)
{
  timers_reset(idx_of(e));
  ui_main_refresh_timers();
}

static void on_gear_clicked(lv_event_t *)
{
  ui_menu_open();
}

// ---------- Clock bar ----------
static void create_bar(lv_obj_t *scr)
{
  lv_obj_t *bar = lv_obj_create(scr);
  ui_make_plain(bar);
  lv_obj_set_size(bar, LV_PCT(100), BAR_H);
  lv_obj_set_pos(bar, 0, 0);
  lv_obj_set_style_bg_color(bar, lv_color_hex(COLOR_BAR), 0);
  lv_obj_set_style_pad_left(bar, 12, 0);
  lv_obj_set_style_pad_right(bar, 4, 0);
  lv_obj_set_style_pad_column(bar, 14, 0);
  lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

  clock_label = lv_label_create(bar);
  lv_obj_set_style_text_font(clock_label, &font_num_36, 0);
  lv_obj_set_style_text_color(clock_label, lv_color_white(), 0);
  lv_label_set_text(clock_label, "--:--");

  date_label = lv_label_create(bar);
  lv_obj_set_style_text_color(date_label, lv_color_hex(COLOR_TEXT_DIM), 0);
  lv_label_set_text(date_label, "");
  lv_obj_set_flex_grow(date_label, 1); // pushes the icons to the right
  lv_label_set_long_mode(date_label, LV_LABEL_LONG_DOT);

  wifi_label = lv_label_create(bar);
  lv_label_set_text(wifi_label, LV_SYMBOL_WIFI);

  batt_label = lv_label_create(bar);
  lv_obj_set_style_text_font(batt_label, &font_ui_28, 0);
  lv_label_set_text(batt_label, LV_SYMBOL_BATTERY_FULL);

  lv_obj_t *gear = ui_make_button(bar, LV_SYMBOL_SETTINGS, 52, 40);
  lv_obj_set_style_bg_opa(gear, LV_OPA_TRANSP, 0);
  lv_obj_set_style_bg_opa(gear, LV_OPA_30, LV_STATE_PRESSED);
  lv_obj_add_event_cb(gear, on_gear_clicked, LV_EVENT_CLICKED, nullptr);
}

// ---------- Timer tiles ----------
static const char *const TIMER_NAMES[NUM_TIMERS] = {"Timer 1", "Timer 2", "Timer 3", "Timer 4"};

static void create_timer_tile(lv_obj_t *scr, int i)
{
  TimerView &v = views[i];
  void *user = (void *)(intptr_t)i;

  v.tile = lv_obj_create(scr);
  ui_make_plain(v.tile);
  lv_obj_set_size(v.tile, TILE_W, TILE_H);
  lv_obj_set_pos(v.tile, TILE_X[i % 2], TILE_Y[i / 2]);
  lv_obj_set_style_radius(v.tile, 12, 0);
  lv_obj_set_style_bg_color(v.tile, ui_timer_color(i), 0);
  lv_obj_set_style_bg_color(v.tile, ui_timer_color(i), LV_STATE_PRESSED);
  lv_obj_set_style_bg_opa(v.tile, LV_OPA_COVER, 0);
  lv_obj_add_event_cb(v.tile, on_tile_clicked, LV_EVENT_CLICKED, user);

  v.name_label = lv_label_create(v.tile);
  lv_obj_set_style_text_opa(v.name_label, LV_OPA_80, 0);
  lv_label_set_text(v.name_label, TIMER_NAMES[i]);
  lv_obj_set_pos(v.name_label, 12, 8);

  v.set_label = lv_label_create(v.tile);
  lv_obj_set_style_text_font(v.set_label, &font_ui_28, 0);
  lv_obj_align(v.set_label, LV_ALIGN_TOP_RIGHT, -10, 4);
  lv_obj_add_flag(v.set_label, LV_OBJ_FLAG_HIDDEN);

  v.time_label = lv_label_create(v.tile);
  lv_obj_set_style_text_font(v.time_label, &font_num_48, 0);
  lv_label_set_text(v.time_label, "00:00");
  lv_obj_align(v.time_label, LV_ALIGN_BOTTOM_LEFT, 10, -6);

  v.btn_start = ui_make_button(v.tile, LV_SYMBOL_PLAY, BTN_W, BTN_H);
  v.btn_start_label = lv_obj_get_child(v.btn_start, 0);
  lv_obj_align(v.btn_start, LV_ALIGN_TOP_RIGHT, -6, 6);
  lv_obj_add_event_cb(v.btn_start, on_start_clicked, LV_EVENT_CLICKED, user);

  v.btn_reset = ui_make_button(v.tile, LV_SYMBOL_REFRESH, BTN_W, BTN_H);
  lv_obj_align(v.btn_reset, LV_ALIGN_BOTTOM_RIGHT, -6, -6);
  lv_obj_add_event_cb(v.btn_reset, on_reset_clicked, LV_EVENT_CLICKED, user);

  v.valid = false;
}

static void set_enabled(lv_obj_t *obj, bool en)
{
  if (en)
    lv_obj_clear_state(obj, LV_STATE_DISABLED);
  else
    lv_obj_add_state(obj, LV_STATE_DISABLED);
}

static void set_hidden(lv_obj_t *obj, bool hidden)
{
  if (hidden)
    lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

// Countdown: "MM:SS" or "H:MM:SS". Overrun: "+M:SS" or "+H:MM:SS".
static void format_time(char *buf, size_t len, uint32_t secs, bool overtime)
{
  const unsigned long h = secs / 3600, m = (secs / 60) % 60, s = secs % 60;
  if (h > 0)
    snprintf(buf, len, "%s%lu:%02lu:%02lu", overtime ? "+" : "", h, m, s);
  else if (overtime)
    snprintf(buf, len, "+%lu:%02lu", m, s);
  else
    snprintf(buf, len, "%02lu:%02lu", m, s);
}

static void render_timer(int i, uint32_t secs, TimerState state, bool blink)
{
  TimerView &v = views[i];
  const bool alarm = state == TimerState::Alarm;
  char buf[16];

  format_time(buf, sizeof(buf), secs, alarm);
  lv_obj_set_style_text_font(v.time_label, secs >= 3600 ? &font_num_36 : &font_num_48, 0);
  lv_label_set_text(v.time_label, buf);

  if (state != v.shown_state || !v.valid)
  {
    lv_label_set_text(v.btn_start_label, state == TimerState::Running ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
    // During an alarm the buttons are hidden so the whole tile is one big "stop alarm" area,
    // and the set time is shown in the top right instead.
    set_hidden(v.btn_start, alarm);
    set_hidden(v.btn_reset, alarm);
    set_enabled(v.btn_start, state != TimerState::Idle);
    set_enabled(v.btn_reset, state != TimerState::Idle);
    set_hidden(v.set_label, !alarm);
    if (alarm)
    {
      format_time(buf, sizeof(buf), timers_set_seconds(i), false);
      lv_label_set_text(v.set_label, buf);
    }
  }

  if (blink != v.shown_blink || state != v.shown_state || !v.valid)
  {
    // Blink: alternate between the timer colour with white text and a white background with coloured text.
    const lv_color_t c = ui_timer_color(i);
    const lv_color_t bg = blink ? lv_color_white() : c;
    const lv_color_t fg = blink ? c : lv_color_white();
    lv_obj_set_style_bg_color(v.tile, bg, 0);
    lv_obj_set_style_bg_color(v.tile, bg, LV_STATE_PRESSED);
    lv_obj_set_style_text_color(v.name_label, fg, 0);
    lv_obj_set_style_text_color(v.time_label, fg, 0);
    lv_obj_set_style_text_color(v.set_label, fg, 0);
  }

  v.shown_s = secs;
  v.shown_state = state;
  v.shown_blink = blink;
  v.valid = true;
}

// ---------- Public API ----------
void ui_main_create()
{
  main_scr = lv_scr_act();
  lv_obj_set_style_bg_color(main_scr, lv_color_black(), 0);
  lv_obj_clear_flag(main_scr, LV_OBJ_FLAG_SCROLLABLE);

  create_bar(main_scr);
  for (int i = 0; i < NUM_TIMERS; i++)
    create_timer_tile(main_scr, i);
  ui_main_refresh_timers();
}

void ui_main_show()
{
  ui_main_refresh_timers();
  lv_scr_load(main_scr);
}

void ui_main_refresh_timers()
{
  const bool blink_phase = (millis() / BLINK_HALF_PERIOD_MS) & 1;
  for (int i = 0; i < NUM_TIMERS; i++)
  {
    const TimerState st = timers_state(i);
    const uint32_t secs = timers_display_seconds(i);
    const bool blink = st == TimerState::Alarm && blink_phase;
    const TimerView &v = views[i];
    if (!v.valid || secs != v.shown_s || st != v.shown_state || blink != v.shown_blink)
      render_timer(i, secs, st, blink);
  }
}

void ui_main_set_clock(const char *time_text, const char *date_text)
{
  lv_label_set_text(clock_label, time_text);
  lv_label_set_text(date_label, date_text);
}

void ui_main_set_wifi(bool connected)
{
  lv_obj_set_style_text_color(wifi_label, connected ? lv_color_white() : lv_color_hex(0x505050), 0);
}

void ui_main_set_battery(int percent)
{
  if (percent < 0)
  {
    lv_obj_add_flag(batt_label, LV_OBJ_FLAG_HIDDEN);
    return;
  }
  lv_obj_clear_flag(batt_label, LV_OBJ_FLAG_HIDDEN);
  const char *sym = percent > 87   ? LV_SYMBOL_BATTERY_FULL
                    : percent > 62 ? LV_SYMBOL_BATTERY_3
                    : percent > 37 ? LV_SYMBOL_BATTERY_2
                    : percent > 12 ? LV_SYMBOL_BATTERY_1
                                   : LV_SYMBOL_BATTERY_EMPTY;
  lv_label_set_text(batt_label, sym);
  lv_obj_set_style_text_color(batt_label, percent < 20 ? lv_color_hex(COLOR_BATT_LOW) : lv_color_white(), 0);
}
