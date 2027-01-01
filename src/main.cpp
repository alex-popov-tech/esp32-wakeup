// Presence Wake Node: room presence -> TV on + HDMI2 (IR) + Mac wake (BLE).
//
// Knob: click = run the wake sequence now (ignores the time window), turn = Mac volume,
//       hold = next animation, hold + turn = screen brightness.
// Serial: s = status, l = log history.
#include <Arduino.h>
#include <esp_coexist.h>
#include <esp_task_wdt.h>

#include "blekbd.h"
#include "config.h"
#include "ir.h"
#include "log.h"
#include "ota.h"
#include "presence.h"
#include "screen.h"
#include "timewin.h"

// ---------- Room state machine ----------
enum class Room { EMPTY, PRESENT };
static Room room = Room::EMPTY;   // boot counts as "empty long enough"
static bool rawHigh = false;
static uint32_t highSince = 0;    // when raw went high
static uint32_t lastHigh = 0;     // last time raw was high

// ---------- Wake sequencer (non-blocking) ----------
enum class Step { IDLE, POWER_ON, HDMI_1, HDMI_2, MAC_KEY };
static Step step = Step::IDLE;
static uint32_t stepAt = 0;
static uint32_t keyDeadline = 0;  // wait this long for BLE to reconnect
static int keysSent = 0;          // Shift taps sent in this wake
static screen::WakeProgress wp;   // the same sequence as the wake screen shows it

static void startWake(const char *why) {
  if (step != Step::IDLE) { LOGF("Wake already running, ignoring (%s)", why); return; }
  LOGF("=== WAKE start (%s) ===", why);
  step = Step::POWER_ON;
  stepAt = millis();
  keysSent = 0;
  wp = screen::WakeProgress();
  wp.startMs = stepAt;
  screen::wakeProgress(wp);
  screen::wakeStarted();   // the wake screen follows the steps below live
}

static void wakeLoop() {
  if (step == Step::IDLE || (int32_t)(millis() - stepAt) < 0) return;
  switch (step) {
    case Step::POWER_ON:
      ir::send("POWER_ON", ir::LG_POWER_ON);
      step = Step::HDMI_1;
      stepAt = millis() + TV_BOOT_DELAY_MS;
      wp.powerSent = true;
      wp.hdmiDueMs = stepAt;
      break;
    case Step::HDMI_1:
      ir::send("HDMI2", ir::TV_MAC_INPUT);
      step = Step::HDMI_2;
      stepAt = millis() + HDMI_REPEAT_DELAY_MS;
      wp.hdmiSent = 1;
      break;
    case Step::HDMI_2:
      ir::send("HDMI2 (repeat)", ir::TV_MAC_INPUT);
      step = Step::MAC_KEY;
      stepAt = millis() + 100;
      keyDeadline = stepAt + BLE_RECONNECT_WAIT_MS;
      wp.hdmiSent = 2;
      break;
    case Step::MAC_KEY:
      if (blekbd::sendWakeKey()) {
        if (++keysSent >= MAC_KEY_REPEATS) {
          LOGF("=== WAKE done (%d Shift taps) ===", keysSent);
          step = Step::IDLE;
        } else {
          stepAt = millis() + MAC_KEY_REPEAT_DELAY_MS;
        }
      } else if ((int32_t)(millis() - keyDeadline) >= 0) {
        if (keysSent == 0) LOGF("BLE not connected after %lus, Mac not woken", (unsigned long)(BLE_RECONNECT_WAIT_MS / 1000));
        LOGF("=== WAKE done (%d of %d Shift taps) ===", keysSent, MAC_KEY_REPEATS);
        step = Step::IDLE;
      } else {
        stepAt = millis() + 200;   // retry while BLE reconnects
      }
      wp.keysSent = (uint8_t)keysSent;
      wp.bleWaiting = step != Step::IDLE && !blekbd::connected();
      if (step == Step::IDLE) { wp.finished = true; wp.endMs = millis(); }
      break;
    default:
      step = Step::IDLE;
  }
  screen::wakeProgress(wp);
}

static void onEnter() {
  if (!timewin::synced() && !ALLOW_WAKE_UNSYNCED) {
    LOGF("Skip wake: time not synced");
    return;
  }
  if (timewin::synced() && !timewin::inWindow()) {
    LOGF("Skip wake: outside time window");
    return;
  }
  startWake("presence");
}

static void roomLoop() {
  uint32_t now = millis();
  bool r = presence::raw();
  if (r) {
    if (!rawHigh) highSince = now;
    lastHigh = now;
  }
#if LOG_RAW_PRESENCE
  if (r != rawHigh) LOGF("Presence raw: %s", r ? "HIGH" : "low");
#endif
  rawHigh = r;

  if (room == Room::EMPTY && r && now - highSince >= PRESENCE_DEBOUNCE_MS) {
    room = Room::PRESENT;
    LOGF("Room: EMPTY -> PRESENT");
    screen::setPresent(true);
    onEnter();
  } else if (room == Room::PRESENT && !r && now - lastHigh >= ABSENCE_TIMEOUT_MS) {
    room = Room::EMPTY;
    screen::setPresent(false);   // eyes fall asleep
    LOGF("Room: PRESENT -> EMPTY (no presence for %lus)",
         (unsigned long)(ABSENCE_TIMEOUT_MS / 1000));
  }
}

// ---------- Knob (read by the screen task, acted on here) ----------
static void knobLoop() {
  if (screen::takeClick()) startWake("knob click");
  int v = screen::takeVolume();
  if (v) screen::volumeShown(v, blekbd::volume(v));
}

// ---------- Serial commands ----------
static void status() {
  char buf[32];
  timewin::nowStr(buf, sizeof buf);
  LOGF("time=%s synced=%d in_window=%d wifi=%d ble=%d", buf, timewin::synced(), timewin::inWindow(),
       timewin::wifiUp(), blekbd::connected());
  LOGF("room=%s raw=%d wake=%s heap=%lu min_heap=%lu", room == Room::PRESENT ? "PRESENT" : "EMPTY", rawHigh,
       step == Step::IDLE ? "idle" : "running", (unsigned long)ESP.getFreeHeap(),
       (unsigned long)ESP.getMinFreeHeap());
  screen::status();
}

static void serialLoop() {
  if (!Serial.available()) return;
  switch (Serial.read()) {
    case 's': status(); break;
    case 'l': logDump(); break;
    default: break;
  }
}

void setup() {
  // The screen module pulls BLK up, so it would glow blank until screen::begin() without this.
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, LOW);
  Serial.begin(115200);
  delay(500);
  Serial.println();
  logBegin();
  LOGF("Wake Node starting");
  screen::begin();   // before the radios: it needs one contiguous 38 KB block of heap
  esp_task_wdt_init(WATCHDOG_TIMEOUT_S, true);   // reboot if loop() stalls
  esp_task_wdt_add(NULL);
#if COEX_PREFER_BT
  esp_coex_preference_set(ESP_COEX_PREFER_BT);   // shared radio: favour BLE over Wi-Fi
#endif
  ir::begin();
  presence::begin();
  blekbd::begin();
  timewin::begin();
  LOGF("Window %02d:%02d-%02d:%02d, absence timeout %lus, heap %lu",
       WINDOW_START_MIN / 60, WINDOW_START_MIN % 60, WINDOW_END_MIN / 60,
       WINDOW_END_MIN % 60, (unsigned long)(ABSENCE_TIMEOUT_MS / 1000),
       (unsigned long)ESP.getFreeHeap());
  LOGF("Serial: s=status l=log. Knob: click=wake, turn=volume, hold=next animation, hold+turn=brightness");
}

void loop() {
  esp_task_wdt_reset();
  ota::loop();
  timewin::loop();
  blekbd::loop();
  roomLoop();
  knobLoop();
  wakeLoop();
  serialLoop();
  delay(20);
}
