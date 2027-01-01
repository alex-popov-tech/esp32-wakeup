#include "log.h"

#include <esp_attr.h>
#include <esp_system.h>
#include <stdarg.h>
#include <time.h>

namespace {

constexpr uint32_t kMagic = 0x574B4C47;  // "WKLG"
constexpr int kLines = 60;
constexpr int kLineLen = 96;

// .noinit RAM: kept across software resets, garbage after power-on (hence the magic).
struct History {
  uint32_t magic;
  uint32_t boot;      // boot counter since last power-on
  uint32_t head;      // next slot to write
  uint32_t count;
  char lines[kLines][kLineLen];
};
__NOINIT_ATTR History hist;

const char *resetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "power-on";
    case ESP_RST_SW:       return "software restart";
    case ESP_RST_PANIC:    return "CRASH (panic)";
    case ESP_RST_INT_WDT:  return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog (loop stuck)";
    case ESP_RST_WDT:      return "other watchdog";
    case ESP_RST_BROWNOUT: return "brownout (power dip)";
    case ESP_RST_DEEPSLEEP:return "deep sleep wake";
    case ESP_RST_EXT:      return "reset pin";
    default:               return "unknown";
  }
}

void store(const char *line) {
  snprintf(hist.lines[hist.head], kLineLen, "#%lu %s", (unsigned long)hist.boot, line);
  hist.head = (hist.head + 1) % kLines;
  if (hist.count < kLines) hist.count++;
}

}  // namespace

void logBegin() {
  // An EN-pin reset (reset button, or the USB chip when a monitor opens) is reported
  // as "power-on" but keeps RAM, so trust the magic instead of the reset reason.
  bool valid = hist.magic == kMagic && hist.head < kLines && hist.count <= kLines;
  if (!valid) {
    hist.magic = kMagic;
    hist.boot = 0;
    hist.head = 0;
    hist.count = 0;
  }
  hist.boot++;
  logf("Boot #%lu, reset reason: %s", (unsigned long)hist.boot, resetReason());
}

void logf(const char *fmt, ...) {
  char msg[kLineLen];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(msg, sizeof msg, fmt, ap);
  va_end(ap);

  char line[kLineLen + 16];
  time_t now = time(nullptr);
  if (now > 1700000000) {
    struct tm t;
    localtime_r(&now, &t);
    snprintf(line, sizeof line, "[%02d:%02d:%02d] %s", t.tm_hour, t.tm_min, t.tm_sec, msg);
  } else {
    snprintf(line, sizeof line, "[+%lus] %s", (unsigned long)(millis() / 1000), msg);
  }
  Serial.println(line);
  store(line);
}

void logDump() {
  Serial.printf("---- log history: %lu lines (#N = boot number) ----\n",
                (unsigned long)hist.count);
  uint32_t start = (hist.head + kLines - hist.count) % kLines;
  for (uint32_t i = 0; i < hist.count; i++) {
    char *l = hist.lines[(start + i) % kLines];
    l[kLineLen - 1] = '\0';
    Serial.println(l);
  }
  Serial.println("---- end ----");
}
