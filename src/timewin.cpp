#include "timewin.h"

#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

#include "config.h"
#include "log.h"
#include "secrets.h"

namespace timewin {

static bool wasWifiUp = false;
static bool wasSynced = false;
static uint32_t downSince = 0;

void begin() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.setAutoReconnect(true);
  // Keep the default modem sleep: it's required while BLE is running.
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  configTzTime(TZ_INFO, NTP_SERVER_1, NTP_SERVER_2);
  LOGF("WiFi connecting to \"%s\"...", WIFI_SSID);
}

bool wifiUp() { return WiFi.status() == WL_CONNECTED; }

bool synced() { return time(nullptr) > 1700000000; }

void loop() {
  bool up = wifiUp();
  if (up != wasWifiUp) {
    wasWifiUp = up;
    downSince = millis();
    if (up) LOGF("WiFi up, IP %s, RSSI %d dBm", WiFi.localIP().toString().c_str(), WiFi.RSSI());
    else    LOGF("WiFi down");
  }
  // Auto-reconnect usually handles it; if Wi-Fi stays down, kick it.
  if (!up && millis() - downSince >= WIFI_RECONNECT_KICK_MS) {
    downSince = millis();
    LOGF("WiFi still down, forcing reconnect");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
  bool s = synced();
  if (s != wasSynced) {
    wasSynced = s;
    char buf[32];
    nowStr(buf, sizeof buf);
    LOGF("Time %s: %s", s ? "synced" : "lost", buf);
  }
}

bool inWindow() {
  if (!synced()) return false;
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  int m = t.tm_hour * 60 + t.tm_min;
  const int start = WINDOW_START_MIN, end = WINDOW_END_MIN;
  if (start == end) return true;
  if (start < end) return m >= start && m < end;
  return m >= start || m < end;   // crosses midnight
}

void nowStr(char *buf, size_t len) {
  if (!synced()) { snprintf(buf, len, "unsynced"); return; }
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  strftime(buf, len, "%Y-%m-%d %H:%M:%S", &t);
}

}  // namespace timewin
