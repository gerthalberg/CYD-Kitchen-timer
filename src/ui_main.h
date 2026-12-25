#pragma once
// The main screen: clock bar at the top and four timers in a 2x2 grid.

void ui_main_create();
// Switches back to the main screen.
void ui_main_show();

void ui_main_set_clock(const char *time_text, const char *date_text);
void ui_main_set_wifi(bool connected);
// percent: 0-100, or -1 if there is no battery (the icon is hidden).
void ui_main_set_battery(int percent);

// Updates the timer tiles from the model (timers.h). Only changes what has changed.
void ui_main_refresh_timers();
