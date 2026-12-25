#pragma once
// Sound via I2S to the on-board class-D amplifier (connector "Speak", 4 Ω).
// Tones are generated in a dedicated FreeRTOS task.

#include <stdint.h>

constexpr int VOLUME_MAX = 10;

void audio_init(int volume);
// 0 = mute, 1-10 in steps of 3 dB.
void audio_set_volume(int volume);
// Alarm pattern on/off (repeats as long as it is on).
void audio_set_alarm(bool on);
// Short beep, e.g. as feedback when the volume changes.
void audio_beep();
// Plays one period of the alarm pattern (test from the menu).
void audio_preview_alarm();
