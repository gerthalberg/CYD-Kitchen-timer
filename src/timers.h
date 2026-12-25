#pragma once
// Model for the four timers, independent of the UI. Based on millis(), so the timers keep running
// even if WiFi/NTP drops out. Does not survive a power loss (deliberately, see CLAUDE.md).

#include <stdint.h>

constexpr int NUM_TIMERS = 4;
constexpr uint32_t TIMER_MAX_S = 24 * 3600;

enum class TimerState : uint8_t
{
  Idle,    // no time set (00:00)
  Ready,   // time set, not started (or reset to the set time)
  Running, // counting down
  Paused,  // paused in the middle of a countdown
  Alarm,   // reached 0, counts the overrun up until the alarm is stopped
};

// Sets the time and starts immediately (quick picks, start from the settings screen).
void timers_start_new(int i, uint32_t seconds);
// Sets the time without starting (Ready). 0 gives Idle.
void timers_set(int i, uint32_t seconds);
// Start ↔ pause. Ready/Paused → Running, Running → Paused.
void timers_toggle(int i);
// Running/Paused/Alarm → Ready (set time). Ready → Idle.
void timers_reset(int i);
// Alarm → Ready (set time).
void timers_stop_alarm(int i);

TimerState timers_state(int i);
uint32_t timers_set_seconds(int i);
// Seconds to display: remaining time (rounded up) or the overrun during an alarm.
uint32_t timers_display_seconds(int i);

// Called often from loop(). Returns a bitmask (bit i) of the timers that have just gone into alarm.
uint8_t timers_tick();
