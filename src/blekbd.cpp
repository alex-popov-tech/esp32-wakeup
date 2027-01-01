#include "blekbd.h"

#include <BleKeyboard.h>

#include "config.h"
#include "log.h"

namespace blekbd {

static BleKeyboard kbd(BLE_DEVICE_NAME, BLE_MANUFACTURER, 100);
static bool wasConnected = false;

void begin() {
  kbd.begin();
  LOGF("BLE advertising as \"%s\"", BLE_DEVICE_NAME);
}

void loop() {
  bool c = kbd.isConnected();
  if (c != wasConnected) {
    wasConnected = c;
    LOGF("BLE %s", c ? "connected" : "disconnected");
  }
}

bool connected() { return kbd.isConnected(); }

bool sendWakeKey() {
  if (!kbd.isConnected()) return false;
  kbd.press(KEY_LEFT_SHIFT);
  delay(40);
  kbd.releaseAll();
  LOGF("BLE sent Shift tap");
  return true;
}

// Not logged: one line per knob detent would flush the log history.
bool volume(int steps) {
  if (!kbd.isConnected()) return false;
  int n = steps > 0 ? steps : -steps;
  if (n > 8) n = 8;   // a fast spin: don't block loop() for long
  for (int i = 0; i < n; i++) kbd.write(steps > 0 ? KEY_MEDIA_VOLUME_UP : KEY_MEDIA_VOLUME_DOWN);
  return true;
}

}  // namespace blekbd
