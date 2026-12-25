#pragma once
// Display (NV3041A/QSPI via Arduino_GFX), touch (GT911 via TouchLib) and LVGL drivers.

#include <lvgl.h>

constexpr int SCREEN_W = 480;
constexpr int SCREEN_H = 272;

// Initialises the screen, backlight, touch and LVGL. Called once from setup().
void display_init();

// Turns the backlight on and resets the inactivity time (e.g. on alarm).
void display_wake();
bool display_is_asleep();

// Turns the backlight off after SCREEN_TIMEOUT_S seconds without touch. Called often from loop().
// Returns true in the call where the screen goes to sleep.
bool display_loop();
