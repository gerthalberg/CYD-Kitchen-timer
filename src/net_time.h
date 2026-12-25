#pragma once
// WiFi connection and NTP time (Danish time zone with automatic summer/winter time).
// The clock bar is updated from here. The timers do not use wall-clock time but the ESP32's own time (millis).

// Starts WiFi and SNTP. Called once from setup() after ui_main_create().
void net_time_init();

// Updates the time, date and WiFi icon in the clock bar when they change. Called often from loop().
void net_time_loop();
