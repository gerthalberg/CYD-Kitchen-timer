#pragma once
// Settings screen for one timer: quick picks, hours/minutes fields and a dial.

void ui_settings_create();
// Opens the screen for timer idx (0-3).
void ui_settings_open(int idx);
// Thumb wheel: changes the selected field by detents units. Does nothing if the screen is not active.
void ui_settings_on_encoder(int detents);
