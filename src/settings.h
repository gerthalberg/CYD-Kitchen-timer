#pragma once
// Persistent settings in NVS (Preferences). The timers are deliberately not stored.

void settings_init();
int settings_volume();
void settings_set_volume(int volume);
