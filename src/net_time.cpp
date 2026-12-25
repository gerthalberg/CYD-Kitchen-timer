#include "net_time.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_sntp.h>
#include <time.h>

#include "secrets.h"
#include "ui_main.h"

static const char *TZ_DK = "CET-1CEST,M3.5.0,M10.5.0/3";

static const char *const WEEKDAYS[7] = {"søndag", "mandag", "tirsdag", "onsdag", "torsdag", "fredag", "lørdag"};
static const char *const MONTHS[12] = {"januar", "februar", "marts", "april", "maj", "juni",
                                       "juli", "august", "september", "oktober", "november", "december"};

static volatile bool ntp_synced = false;

static void on_ntp_sync(struct timeval *)
{
  ntp_synced = true;
}

static void on_wifi_event(WiFiEvent_t event, WiFiEventInfo_t info)
{
  switch (event)
  {
  case ARDUINO_EVENT_WIFI_STA_GOT_IP:
    Serial.printf("WiFi connected, IP %s, RSSI %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
    break;
  case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
    Serial.printf("WiFi disconnected (reason %d), retrying\n", info.wifi_sta_disconnected.reason);
    break;
  default:
    break;
  }
}

void net_time_init()
{
  WiFi.onEvent(on_wifi_event);
  WiFi.mode(WIFI_STA);
  // Power save off: keeps the current above the IP5306 automatic cut-off (see CLAUDE.md, pitfall 3)
  // and gives faster response.
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("Connecting to WiFi \"%s\"...\n", WIFI_SSID);

  sntp_set_time_sync_notification_cb(on_ntp_sync);
  // configTzTime starts SNTP, which re-syncs by itself (every hour by default),
  // also if WiFi only comes up later or drops out along the way.
  configTzTime(TZ_DK, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
}

void net_time_loop()
{
  static int last_minute = -1;
  static int last_wifi = -1;
  static bool logged_sync = false;

  const int wifi = WiFi.status() == WL_CONNECTED;
  if (wifi != last_wifi)
  {
    last_wifi = wifi;
    ui_main_set_wifi(wifi);
  }

  if (!ntp_synced)
    return;
  if (!logged_sync)
  {
    logged_sync = true;
    Serial.println("NTP synchronised");
  }

  const time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  // Only update when the minute changes (the date follows along)
  const int minute_stamp = t.tm_yday * 1440 + t.tm_hour * 60 + t.tm_min;
  if (minute_stamp == last_minute)
    return;
  last_minute = minute_stamp;

  char time_buf[8];
  char date_buf[40];
  snprintf(time_buf, sizeof(time_buf), "%02d:%02d", t.tm_hour, t.tm_min);
  snprintf(date_buf, sizeof(date_buf), "%s %d. %s", WEEKDAYS[t.tm_wday], t.tm_mday, MONTHS[t.tm_mon]);
  ui_main_set_clock(time_buf, date_buf);
  Serial.printf("Time is %s, %s (%s)\n", time_buf, date_buf, t.tm_isdst ? "summer time" : "winter time");
}
