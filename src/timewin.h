// Wi-Fi + SNTP (Europe/Kyiv) and the daily time-window check.
#pragma once
#include <stddef.h>

namespace timewin {

void begin();             // starts Wi-Fi and SNTP
void loop();              // logs Wi-Fi / sync changes
bool synced();
bool wifiUp();
bool inWindow();          // false if not synced
void nowStr(char *buf, size_t len);   // "YYYY-MM-DD HH:MM:SS" or "unsynced"

}  // namespace timewin
