#include "audio.h"

#include <Arduino.h>
#include <driver/i2s.h>
#include <math.h>

#define PIN_I2S_LRCLK 2
#define PIN_I2S_BCLK 42
#define PIN_I2S_DOUT 41

static constexpr i2s_port_t I2S_PORT = I2S_NUM_0;
static constexpr uint32_t SAMPLE_RATE = 16000;
static constexpr int FRAMES_PER_BUF = 256;
static constexpr int RAMP_SAMPLES = SAMPLE_RATE / 200; // 5 ms ramp up/down, avoids clicks

// Alarm pattern: three 120 ms beeps with 80 ms gaps, then a pause. Period 1400 ms.
static constexpr uint32_t ALARM_PERIOD_MS = 1400;
static constexpr uint32_t ALARM_FREQ = 2000;
static constexpr uint32_t BEEP_MS = 90;
static constexpr uint32_t BEEP_FREQ = 1500;

static int16_t sine_table[256];

static volatile int32_t amplitude = 0; // 0-32767, from the volume
static volatile bool alarm_on = false;
static volatile uint32_t beep_samples_left = 0;
static volatile uint32_t preview_samples_left = 0;

static bool alarm_gate(uint32_t ms_in_period)
{
  for (int b = 0; b < 3; b++)
  {
    const uint32_t start = b * 200;
    if (ms_in_period >= start && ms_in_period < start + 120)
      return true;
  }
  return false;
}

static void audio_task(void *)
{
  static int16_t buf[FRAMES_PER_BUF * 2];
  uint32_t phase = 0;
  uint32_t pattern_pos = 0; // samples into the alarm period
  int32_t env = 0;          // current envelope, 0-32767
  const uint32_t period_samples = ALARM_PERIOD_MS * SAMPLE_RATE / 1000;

  for (;;)
  {
    for (int n = 0; n < FRAMES_PER_BUF; n++)
    {
      bool gate = false;
      uint32_t freq = ALARM_FREQ;

      const bool pattern_active = alarm_on || preview_samples_left > 0;
      if (pattern_active)
      {
        gate = alarm_gate(pattern_pos * 1000 / SAMPLE_RATE);
        pattern_pos = (pattern_pos + 1) % period_samples;
        if (preview_samples_left > 0)
          preview_samples_left = preview_samples_left - 1;
      }
      else
      {
        pattern_pos = 0;
      }

      if (!gate && beep_samples_left > 0)
      {
        gate = true;
        freq = BEEP_FREQ;
        beep_samples_left = beep_samples_left - 1;
      }

      const int32_t target = gate ? amplitude : 0;
      const int32_t step = 32767 / RAMP_SAMPLES + 1;
      if (env < target)
        env = min(env + step, target);
      else if (env > target)
        env = max(env - step, target);

      int16_t s = 0;
      if (env > 0)
      {
        phase += (uint32_t)(((uint64_t)freq << 32) / SAMPLE_RATE);
        s = (int16_t)(((int32_t)sine_table[phase >> 24] * env) >> 15);
      }
      buf[2 * n] = s;     // left
      buf[2 * n + 1] = s; // right (the amplifier picks/sums the channel itself)
    }
    size_t written;
    i2s_write(I2S_PORT, buf, sizeof(buf), &written, portMAX_DELAY);
  }
}

void audio_init(int volume)
{
  for (int i = 0; i < 256; i++)
    sine_table[i] = (int16_t)(32767.0f * sinf(2.0f * (float)M_PI * i / 256.0f));
  audio_set_volume(volume);

  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = SAMPLE_RATE;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = 0;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = FRAMES_PER_BUF;
  cfg.use_apll = false;
  cfg.tx_desc_auto_clear = true;

  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = PIN_I2S_BCLK;
  pins.ws_io_num = PIN_I2S_LRCLK;
  pins.data_out_num = PIN_I2S_DOUT;
  pins.data_in_num = I2S_PIN_NO_CHANGE;

  esp_err_t err = i2s_driver_install(I2S_PORT, &cfg, 0, nullptr);
  if (err == ESP_OK)
    err = i2s_set_pin(I2S_PORT, &pins);
  if (err != ESP_OK)
  {
    Serial.printf("I2S init failed: %s\n", esp_err_to_name(err));
    return;
  }
  xTaskCreatePinnedToCore(audio_task, "audio", 4096, nullptr, 5, nullptr, 1);
  Serial.printf("Audio ready (I2S, %lu Hz), volume %d\n", (unsigned long)SAMPLE_RATE, volume);
}

void audio_set_volume(int volume)
{
  volume = constrain(volume, 0, VOLUME_MAX);
  // 3 dB per step: level 10 = full scale, level 1 = -27 dB.
  amplitude = volume == 0 ? 0 : (int32_t)(32767.0f * powf(10.0f, (volume - VOLUME_MAX) * 3.0f / 20.0f));
}

void audio_set_alarm(bool on)
{
  alarm_on = on;
}

void audio_beep()
{
  beep_samples_left = BEEP_MS * SAMPLE_RATE / 1000;
}

void audio_preview_alarm()
{
  preview_samples_left = ALARM_PERIOD_MS * SAMPLE_RATE / 1000;
}
