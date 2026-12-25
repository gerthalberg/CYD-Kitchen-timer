#pragma once
// Settings menu (the gear in the clock bar): global volume.

void ui_menu_create();
void ui_menu_open();
// Thumb wheel: changes the volume by detents steps. Does nothing if the menu is not active.
void ui_menu_on_encoder(int detents);
