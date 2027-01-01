#include "ota.h"

#include <ArduinoOTA.h>
#include <WiFi.h>
#include <esp_task_wdt.h>

#include "config.h"
#include "log.h"
#include "screen.h"
#include "secrets.h"

namespace ota {

#ifdef OTA_PASSWORD

static bool started = false;

static void start() {
  ArduinoOTA.setHostname(HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() { LOGF("OTA: update starting"); screen::ota(0); });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    esp_task_wdt_reset();
    screen::ota(total ? (int)(done * 100ULL / total) : 0);
  });
  ArduinoOTA.onEnd([]() { LOGF("OTA: done, restarting"); screen::ota(100); });
  ArduinoOTA.onError([](ota_error_t e) { LOGF("OTA: failed (error %u)", e); screen::ota(-1); });
  ArduinoOTA.begin();
  started = true;
  LOGF("OTA ready: %s.local / %s", HOSTNAME, WiFi.localIP().toString().c_str());
}

void loop() {
  if (!started) {
    if (WiFi.status() == WL_CONNECTED) start();
    return;
  }
  ArduinoOTA.handle();
}

#else
#warning "OTA_PASSWORD not defined in include/secrets.h: OTA updates are disabled"

void loop() {}

#endif

}  // namespace ota
