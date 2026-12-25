#include "display.h"

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <TouchLib.h>

// ---------- Display (NV3041A over QSPI) ----------
// LVGL draws into an Arduino_Canvas (framebuffer in PSRAM). The canvas is sent to the panel in one go
// once LVGL has drawn the last part of an update.
#define PIN_BL 1
static Arduino_DataBus *bus = new Arduino_ESP32QSPI(
    45 /* cs */, 47 /* sck */, 21 /* d0 */, 48 /* d1 */, 40 /* d2 */, 39 /* d3 */);
static Arduino_GFX *panel = new Arduino_NV3041A(bus, GFX_NOT_DEFINED /* RST */, 0 /* rotation */, true /* IPS */);
static Arduino_GFX *gfx = new Arduino_Canvas(SCREEN_W, SCREEN_H, panel);

// ---------- Touch (GT911) ----------
#define PIN_TOUCH_SDA 8
#define PIN_TOUCH_SCL 4
#define PIN_TOUCH_INT 3
#define PIN_TOUCH_RST 38
static TouchLib touch(Wire, PIN_TOUCH_SDA, PIN_TOUCH_SCL, GT911_SLAVE_ADDRESS1);

// ---------- LVGL ----------
static constexpr uint32_t DRAW_BUF_LINES = 68; // 1/4 screen
static lv_disp_draw_buf_t draw_buf;
static lv_disp_drv_t disp_drv;
static lv_indev_drv_t indev_drv;

static void flush_cb(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *color_p)
{
  const uint32_t w = area->x2 - area->x1 + 1;
  const uint32_t h = area->y2 - area->y1 + 1;
  gfx->draw16bitRGBBitmap(area->x1, area->y1, (uint16_t *)&color_p->full, w, h);
  if (lv_disp_flush_is_last(disp))
    gfx->flush();
  lv_disp_flush_ready(disp);
}

// ---------- Sleep ----------
#ifndef SCREEN_TIMEOUT_S
#define SCREEN_TIMEOUT_S (15 * 60)
#endif
static bool asleep = false;
static bool swallow_touch = false; // the touch that woke the screen is not passed on to LVGL

static void touch_read_cb(lv_indev_drv_t *, lv_indev_data_t *data)
{
  const bool pressed = touch.read() && touch.getPointNum() > 0;

  // The first touch on a dark screen only wakes it. The touch is hidden from LVGL until the finger is lifted.
  if (pressed && asleep)
  {
    display_wake();
    swallow_touch = true;
  }
  if (!pressed)
    swallow_touch = false;

  if (pressed && !swallow_touch)
  {
    TP_Point p = touch.getPoint(0);
    data->point.x = constrain((int)p.x, 0, SCREEN_W - 1);
    data->point.y = constrain((int)p.y, 0, SCREEN_H - 1);
    data->state = LV_INDEV_STATE_PR;
  }
  else
  {
    data->state = LV_INDEV_STATE_REL;
  }
}

static void touch_hw_init()
{
  // Reset the GT911. INT is held low during reset so it selects address 0x5D.
  pinMode(PIN_TOUCH_INT, OUTPUT);
  digitalWrite(PIN_TOUCH_INT, LOW);
  pinMode(PIN_TOUCH_RST, OUTPUT);
  digitalWrite(PIN_TOUCH_RST, LOW);
  delay(20);
  digitalWrite(PIN_TOUCH_RST, HIGH);
  delay(60);
  pinMode(PIN_TOUCH_INT, INPUT);
  delay(50);

  Wire.begin(PIN_TOUCH_SDA, PIN_TOUCH_SCL);
  // NB: TouchLib's GT911::init() returns 0 on success when no RST pin is given.
  // The return value is therefore ignored. Instead we check that the GT911 answers on I2C.
  touch.init();
  Wire.beginTransmission(GT911_SLAVE_ADDRESS1);
  if (Wire.endTransmission() == 0)
    Serial.println("Touch ready (GT911 @ 0x5D)");
  else
    Serial.println("GT911 does not answer at 0x5D!");
}

void display_wake()
{
  lv_disp_trig_activity(nullptr);
  if (!asleep)
    return;
  asleep = false;
  digitalWrite(PIN_BL, HIGH);
  Serial.println("Screen woke up");
}

bool display_is_asleep() { return asleep; }

bool display_loop()
{
  if (asleep || lv_disp_get_inactive_time(nullptr) < SCREEN_TIMEOUT_S * 1000UL)
    return false;
  asleep = true;
  digitalWrite(PIN_BL, LOW);
  Serial.printf("Screen asleep after %d s without activity\n", SCREEN_TIMEOUT_S);
  return true;
}

void display_init()
{
  if (!gfx->begin())
    Serial.println("gfx->begin() failed!");
  gfx->fillScreen(BLACK);
  gfx->flush();

  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);

  touch_hw_init();

  lv_init();

  const size_t buf_px = SCREEN_W * DRAW_BUF_LINES;
  auto *buf = (lv_color_t *)heap_caps_malloc(buf_px * sizeof(lv_color_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!buf)
    buf = (lv_color_t *)heap_caps_malloc(buf_px * sizeof(lv_color_t), MALLOC_CAP_8BIT);
  if (!buf)
  {
    Serial.println("Could not allocate the LVGL draw buffer!");
    return;
  }
  lv_disp_draw_buf_init(&draw_buf, buf, nullptr, buf_px);

  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = SCREEN_W;
  disp_drv.ver_res = SCREEN_H;
  disp_drv.flush_cb = flush_cb;
  disp_drv.draw_buf = &draw_buf;
  lv_disp_drv_register(&disp_drv);

  lv_indev_drv_init(&indev_drv);
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = touch_read_cb;
  lv_indev_drv_register(&indev_drv);
}
