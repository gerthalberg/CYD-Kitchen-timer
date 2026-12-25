// Kitchen clock with four timers and an NTP clock on a Guition JC4827W543C. See CLAUDE.md.

#include <Arduino.h>
#include <lvgl.h>

#include "audio.h"
#include "battery.h"
#include "display.h"
#include "encoder.h"
#include "net_time.h"
#include "settings.h"
#include "timers.h"
#include "ui_main.h"
#include "ui_menu.h"
#include "ui_settings.h"

static bool any_alarm()
{
  for (int i = 0; i < NUM_TIMERS; i++)
    if (timers_state(i) == TimerState::Alarm)
      return true;
  return false;
}

void setup()
{
  Serial.begin(115200);
  // Printing must never block when nobody is listening on USB (the default is 100 ms per write,
  // which makes the UI and the encoder sluggish on battery).
  Serial.setTxTimeoutMs(0);
  delay(300);
  Serial.println("\nKitchen clock (koekkenur)");

  settings_init();
  audio_init(settings_volume());

  display_init();
  ui_main_create();
  ui_settings_create();
  ui_menu_create();

  ui_main_set_clock("--:--", "Henter tid...");
  ui_main_set_wifi(false);
  battery_init();
  ui_main_set_battery(battery_update());
  encoder_init();

  net_time_init();
  Serial.println("Setup done");
}

// Thumb wheel: only wakes a sleeping screen, otherwise goes to the active screen (the main screen ignores it).
static void handle_encoder()
{
  const int detents = encoder_take();
  if (detents == 0)
    return;
  if (display_is_asleep())
  {
    display_wake(); // the turn is discarded, like the first touch
    return;
  }
  display_wake(); // counts as activity
  ui_settings_on_encoder(detents);
  ui_menu_on_encoder(detents);
}

void loop()
{
  static uint32_t last_clock = 0;
  static uint32_t last_timers = 0;

  handle_encoder();
  const uint32_t now = millis();

  if (now - last_timers >= 50)
  {
    last_timers = now;
    const uint8_t fired = timers_tick();
    if (fired)
    {
      Serial.printf("ALARM: mask 0x%X\n", fired);
      // Show the main screen so the flashing tile is visible, also if a setting was in progress.
      ui_main_show();
    }
    const bool alarm = any_alarm();
    if (alarm)
      display_wake(); // turns the screen on and keeps it awake while the alarm is active
    audio_set_alarm(alarm);
    ui_main_refresh_timers();

    // Sleep after inactivity. Switch to the main screen so the timers are visible on wake.
    if (display_loop())
      ui_main_show();
  }

  if (now - last_clock >= 250)
  {
    last_clock = now;
    net_time_loop();
  }

  static uint32_t last_battery = 0;
  static int shown_battery = -2;
  if (now - last_battery >= 1000)
  {
    last_battery = now;
    const int pct = battery_update();
    if (pct != shown_battery)
    {
      shown_battery = pct;
      ui_main_set_battery(pct);
    }
  }

  lv_timer_handler();
  delay(5);
}
