#include "timers.h"

#include <Arduino.h>

struct Timer
{
  TimerState state = TimerState::Idle;
  uint32_t set_s = 0;        // set time
  uint32_t remaining_ms = 0; // valid in Ready/Paused
  uint32_t deadline_ms = 0;  // millis() at 0; valid in Running/Alarm
};

static Timer timers[NUM_TIMERS];

static bool valid(int i) { return i >= 0 && i < NUM_TIMERS; }

// Signed difference, robust against millis() overflow (after approx. 49 days).
static int32_t ms_until(uint32_t deadline) { return (int32_t)(deadline - millis()); }

static const char *state_name(TimerState s)
{
  switch (s)
  {
  case TimerState::Idle: return "Idle";
  case TimerState::Ready: return "Ready";
  case TimerState::Running: return "Running";
  case TimerState::Paused: return "Paused";
  case TimerState::Alarm: return "Alarm";
  }
  return "?";
}

static void set_state(int i, TimerState s)
{
  timers[i].state = s;
  Serial.printf("Timer %d: %s (set %lu s)\n", i + 1, state_name(s), (unsigned long)timers[i].set_s);
}

void timers_set(int i, uint32_t seconds)
{
  if (!valid(i))
    return;
  if (seconds > TIMER_MAX_S)
    seconds = TIMER_MAX_S;
  Timer &t = timers[i];
  t.set_s = seconds;
  t.remaining_ms = seconds * 1000;
  set_state(i, seconds ? TimerState::Ready : TimerState::Idle);
}

void timers_start_new(int i, uint32_t seconds)
{
  timers_set(i, seconds);
  if (valid(i) && timers[i].state == TimerState::Ready)
    timers_toggle(i);
}

void timers_toggle(int i)
{
  if (!valid(i))
    return;
  Timer &t = timers[i];
  switch (t.state)
  {
  case TimerState::Ready:
  case TimerState::Paused:
    t.deadline_ms = millis() + t.remaining_ms;
    set_state(i, TimerState::Running);
    break;
  case TimerState::Running:
  {
    const int32_t left = ms_until(t.deadline_ms);
    t.remaining_ms = left > 0 ? left : 0;
    set_state(i, TimerState::Paused);
    break;
  }
  default:
    break;
  }
}

void timers_reset(int i)
{
  if (!valid(i))
    return;
  Timer &t = timers[i];
  switch (t.state)
  {
  case TimerState::Running:
  case TimerState::Paused:
  case TimerState::Alarm:
    t.remaining_ms = t.set_s * 1000;
    set_state(i, TimerState::Ready);
    break;
  case TimerState::Ready:
    t.set_s = 0;
    t.remaining_ms = 0;
    set_state(i, TimerState::Idle);
    break;
  case TimerState::Idle:
    break;
  }
}

void timers_stop_alarm(int i)
{
  if (valid(i) && timers[i].state == TimerState::Alarm)
    timers_reset(i);
}

TimerState timers_state(int i) { return valid(i) ? timers[i].state : TimerState::Idle; }

uint32_t timers_set_seconds(int i) { return valid(i) ? timers[i].set_s : 0; }

uint32_t timers_display_seconds(int i)
{
  if (!valid(i))
    return 0;
  const Timer &t = timers[i];
  switch (t.state)
  {
  case TimerState::Running:
  {
    const int32_t left = ms_until(t.deadline_ms);
    return left > 0 ? ((uint32_t)left + 999) / 1000 : 0;
  }
  case TimerState::Ready:
  case TimerState::Paused:
    return (t.remaining_ms + 999) / 1000;
  case TimerState::Alarm:
    return (uint32_t)(-ms_until(t.deadline_ms)) / 1000;
  default:
    return 0;
  }
}

uint8_t timers_tick()
{
  uint8_t fired = 0;
  for (int i = 0; i < NUM_TIMERS; i++)
  {
    if (timers[i].state == TimerState::Running && ms_until(timers[i].deadline_ms) <= 0)
    {
      set_state(i, TimerState::Alarm);
      fired |= 1 << i;
    }
  }
  return fired;
}
