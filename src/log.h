// Serial logging with a timestamp (local time once NTP has synced, uptime before),
// plus an in-RAM history of the last lines that survives soft resets (watchdog,
// crash, OTA), so you can see what happened without a monitor attached.
#pragma once
#include <Arduino.h>

void logBegin();   // call first in setup(): counts boots, logs the reset reason
void logDump();    // print the history (serial command 'l')
void logf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#define LOGF(fmt, ...) logf(fmt, ##__VA_ARGS__)
