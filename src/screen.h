// The screen: idle eyes and the animations from include/acts.h.
// A separate task on core 0 draws it, so loop() on core 1 (IR timing, wake sequence)
// is never held up by the display. Nothing here logs from that task: logf() is not
// thread-safe.
//   click PUSH       = run the wake sequence now (loop() does it, see takeClick)
//   turn the knob    = Mac volume (loop() sends the keys, see takeVolume)
//   hold PUSH        = next animation
//   hold PUSH + turn = screen brightness (remembered)
#pragma once
#include <stdint.h>

namespace screen {

// What the wake sequence in main.cpp is doing; shown live on the wake screen.
struct WakeProgress {
  uint32_t startMs = 0;    // millis() when the sequence started
  uint32_t hdmiDueMs = 0;  // millis() when the first HDMI command goes out (valid once powerSent)
  uint32_t endMs = 0;      // millis() when it finished
  bool powerSent = false;
  uint8_t hdmiSent = 0;    // 0..2
  uint8_t keysSent = 0;    // Shift taps sent to the Mac
  bool bleWaiting = false; // the Mac is not connected, retrying
  bool finished = false;
};

void begin();              // call before the radios start: takes the 38 KB frame buffer
void setPresent(bool on);  // room occupied: awake. Empty: eyes close, snoring trace, dimmed
void wakeStarted();        // the wake sequence began: show the wake screen
void wakeProgress(const WakeProgress &p);   // report every step of the sequence (before wakeStarted)
void ota(int percent);     // 0..100 while an update is written, -1 when it failed
void status();             // one log line for the 's' command

// Knob events for loop(): the screen task reads the knob, loop() acts on it.
bool takeClick();                        // true once per click
int takeVolume();                        // detents turned since the last call (+ = clockwise)
void volumeShown(int dir, bool sent);    // show VOL + / VOL - on the screen, or NO MAC if BLE is down

}  // namespace screen
