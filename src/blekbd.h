// BLE keyboard wrapper: advertises as BLE_DEVICE_NAME and sends a harmless wake key.
#pragma once

namespace blekbd {

void begin();
void loop();           // logs connect/disconnect changes
bool connected();
bool sendWakeKey();    // Shift tap; returns false if not connected
bool volume(int steps);   // media volume keys, + = up; returns false if not connected

}  // namespace blekbd
