#include "encoder.h"

#include <Arduino.h>
#include <soc/gpio_reg.h>

// The direction depends on the wiring (pins are seen from the bottom, see CLAUDE.md). The wire from the
// pin called A goes to IO17, but with the wheel mounted that ran backwards, so A/B are swapped here.
// -D ENCODER_REVERSE swaps them back.
#ifdef ENCODER_REVERSE
#define PIN_ENC_A 17
#define PIN_ENC_B 18
#else
#define PIN_ENC_A 18
#define PIN_ENC_B 17
#endif

// EC11 (20 detents / 20 pulses): one full quadrature cycle = 4 transitions per detent, resting at A=B=1.
static constexpr uint8_t REST_STATE = 0b11;
static constexpr int8_t DETENT_MIN_STEPS = 3; // tolerate one lost transition per detent

// Valid transitions give ±1. Invalid ones (both pins changed at once) give 0.
static const int8_t QDEC[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

static volatile uint8_t state = REST_STATE;
static volatile int8_t steps = 0;    // transitions since the last rest position
static volatile int32_t detents = 0; // whole detents not yet taken

// Reads both pins directly from the GPIO register (IRAM-safe, also while writing to flash/NVS).
static inline uint8_t IRAM_ATTR read_ab()
{
  const uint32_t in = REG_READ(GPIO_IN_REG);
  return (((in >> PIN_ENC_A) & 1) << 1) | ((in >> PIN_ENC_B) & 1);
}

static void IRAM_ATTR on_edge()
{
  const uint8_t ab = read_ab();
  const uint8_t idx = (state << 2) | ab;
  state = ab;
  steps += QDEC[idx];

  // Only count a detent once the wheel is back in the rest position, so bounces and half turns give nothing.
  if (ab == REST_STATE)
  {
    if (steps >= DETENT_MIN_STEPS)
      detents++;
    else if (steps <= -DETENT_MIN_STEPS)
      detents--;
    steps = 0;
  }
}

void encoder_init()
{
  pinMode(PIN_ENC_A, INPUT_PULLUP);
  pinMode(PIN_ENC_B, INPUT_PULLUP);
  delay(2);
  state = read_ab();
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_A), on_edge, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PIN_ENC_B), on_edge, CHANGE);
  Serial.printf("Encoder ready (A=IO%d, B=IO%d), state A=%d B=%d\n",
                PIN_ENC_A, PIN_ENC_B, state >> 1, state & 1);
}

int encoder_take()
{
  noInterrupts();
  const int32_t d = detents;
  detents = 0;
  interrupts();
  return (int)d;
}
