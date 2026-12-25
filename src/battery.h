#pragma once
// Battery indicator, plan B: 2 × 100 kΩ voltage divider from battery plus (connector P6) to an ADC1 pin,
// plus 100 nF from the pin to GND. Enabled with -D BATT_ADC_PIN=<pin> in platformio.ini.
// Without BATT_ADC_PIN (or without a battery) it reports -1 and the icon is hidden.

void battery_init();
// Called about once a second. Returns an estimate in percent (0-100), or -1 without a battery.
int battery_update();
