#include "battery.h"

#include <Arduino.h>

#ifdef BATT_ADC_PIN

#include <esp_adc_cal.h>

static constexpr float DIVIDER = 2.0f;           // 2 × 100 kΩ (measured: exactly 1:2)
// The ADC on this board reads about 10 % high. Calibrated 23 Dec 2026:
// multimeter 4.20 V across the battery, uncorrected ADC value 4633 mV.
static constexpr float ADC_GAIN = 4200.0f / 4633.0f;
static constexpr int SAMPLES = 8;                // readings per update
static constexpr float EMA_ALPHA = 0.1f;         // moving average over approx. 10 s
static constexpr int NO_BATTERY_MV = 2500;       // below this, assume no battery is present
static constexpr int REPORT_HYSTERESIS_PCT = 3;  // keeps the icon from flickering around a threshold
static constexpr uint32_t LOG_INTERVAL_MS = 60000;

// Li-ion discharge curve (resting voltage), rough estimate. Spec: 4.2 V = 100 %, approx. 3.4 V ≈ 0 %.
struct CurvePoint
{
  int mv;
  int pct;
};
static constexpr CurvePoint CURVE[] = {
    {4200, 100}, {4100, 90}, {4000, 78}, {3900, 65}, {3800, 50},
    {3700, 30},  {3600, 15}, {3500, 6},  {3400, 0},
};

static float ema_mv = -1;
static int reported = -1;
static uint32_t last_log = 0;

static int percent_from_mv(int mv)
{
  if (mv >= CURVE[0].mv)
    return 100;
  for (size_t i = 1; i < sizeof(CURVE) / sizeof(CURVE[0]); i++)
  {
    if (mv >= CURVE[i].mv)
    {
      const CurvePoint &hi = CURVE[i - 1], &lo = CURVE[i];
      return lo.pct + (mv - lo.mv) * (hi.pct - lo.pct) / (hi.mv - lo.mv);
    }
  }
  return 0;
}

void battery_init()
{
  analogSetPinAttenuation(BATT_ADC_PIN, ADC_11db); // measuring range up to approx. 3.1 V
  const bool efuse_cal = esp_adc_cal_check_efuse(ESP_ADC_CAL_VAL_EFUSE_TP_FIT) == ESP_OK;
  Serial.printf("Battery measurement on GPIO %d, ADC calibration in eFuse: %s, correction x%.3f\n",
                BATT_ADC_PIN, efuse_cal ? "yes" : "no", ADC_GAIN);
}

int battery_update()
{
  uint32_t sum = 0;
  for (int i = 0; i < SAMPLES; i++)
    sum += analogReadMilliVolts(BATT_ADC_PIN);
  const float pin_mv = (float)sum / SAMPLES; // uncorrected voltage at the ADC pin
  const float mv = pin_mv * DIVIDER * ADC_GAIN;
  ema_mv = ema_mv < 0 ? mv : ema_mv + EMA_ALPHA * (mv - ema_mv);

  int pct = ema_mv < NO_BATTERY_MV ? -1 : percent_from_mv((int)ema_mv);
  if (pct < 0 || reported < 0 || abs(pct - reported) >= REPORT_HYSTERESIS_PCT || pct == 100 || pct == 0)
    reported = pct;

  if (millis() - last_log >= LOG_INTERVAL_MS || last_log == 0)
  {
    last_log = millis();
    Serial.printf("Battery: %.0f mV (smoothed %.0f mV, pin %.0f mV uncorrected) -> %d %%\n",
                  mv, ema_mv, pin_mv, reported);
  }
  return reported;
}

#else // no voltage divider fitted

void battery_init()
{
  Serial.println("Battery measurement not enabled (BATT_ADC_PIN not defined)");
}

int battery_update() { return -1; }

#endif
