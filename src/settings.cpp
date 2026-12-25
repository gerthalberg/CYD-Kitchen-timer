#include "settings.h"

#include <Arduino.h>
#include <Preferences.h>

#include "audio.h"

static constexpr const char *NVS_NS = "koekkenur";
static constexpr int DEFAULT_VOLUME = 7;

static Preferences prefs;
static int volume = DEFAULT_VOLUME;

void settings_init()
{
  prefs.begin(NVS_NS, false);
  volume = constrain((int)prefs.getUChar("volume", DEFAULT_VOLUME), 0, VOLUME_MAX);
  Serial.printf("Settings loaded: volume %d\n", volume);
}

int settings_volume() { return volume; }

void settings_set_volume(int v)
{
  v = constrain(v, 0, VOLUME_MAX);
  if (v == volume)
    return;
  volume = v;
  prefs.putUChar("volume", (uint8_t)v);
  Serial.printf("Volume saved: %d\n", v);
}
