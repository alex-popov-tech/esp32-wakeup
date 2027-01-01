// All pins, timings and the time window for the Wake Node.
#pragma once
#include <stdint.h>

// ---------- Pins ----------
#define PIN_IR_TX      4    // -> 910R -> 2N3904 base (IR LED on collector)
#define PIN_RADAR      27   // LD2410C OUT
#define PIN_TFT_BL     32   // screen backlight (BLK), PWM. The other screen pins are in platformio.ini [tft]
#define PIN_ENC_A      26   // knob (EC11 on the screen module)
#define PIN_ENC_B      25
#define PIN_ENC_PUSH   33   // knob press, active low

// ---------- Presence ----------
// The radar must report someone for this long before the room counts as PRESENT.
#define PRESENCE_DEBOUNCE_MS   1000UL

// Log every raw presence edge (radar OUT high/low). Handy while tuning the radar.
#define LOG_RAW_PRESENCE       1

// Presence must stay low this long before the room counts as EMPTY.
// 10 min, so stepping out briefly doesn't re-trigger.
#define ABSENCE_TIMEOUT_MS     (10UL * 60 * 1000)

// ---------- Wake sequence ----------
#define TV_BOOT_DELAY_MS       4000UL
#define HDMI_REPEAT_DELAY_MS   500UL
// The Mac gets this many Shift taps, this far apart (one tap can be missed while it wakes).
#define MAC_KEY_REPEATS        5
#define MAC_KEY_REPEAT_DELAY_MS 100UL
// If BLE is momentarily disconnected when the Mac key is due, wait this long for it.
#define BLE_RECONNECT_WAIT_MS  5000UL

// ---------- Screen (src/screen.cpp, animations in include/acts.h) ----------
// Idle eyes, and a random animation after a random pause between these two values.
#define SCREEN_ANIM_GAP_MIN_S      40
#define SCREEN_ANIM_GAP_MAX_S      110
// Backlight while the room is empty and the eyes sleep, as a fraction of the set brightness.
#define SCREEN_SLEEP_DIM           0.35f
// Brightness in percent until the knob has been used (then it is remembered).
#define SCREEN_BRIGHTNESS_DEFAULT  60
// 1 = as mounted in the case, 3 = upside down.
#define SCREEN_ROTATION            1

// ---------- Time window (local time, minutes since midnight) ----------
// Wake only fires in [WINDOW_START, WINDOW_END). May cross midnight.
// START == END means "always".
#define WINDOW_START_MIN       (9 * 60)   // 09:00
#define WINDOW_END_MIN         (0 * 60)   // 00:00 = midnight

// If NTP hasn't synced yet: false = skip wake, true = allow it.
#define ALLOW_WAKE_UNSYNCED    false

// ---------- Network / time ----------
#define HOSTNAME               "wake-node"
#define TZ_INFO                "EET-2EEST,M3.5.0/3,M10.5.0/4"   // Europe/Kyiv
#define NTP_SERVER_1           "pool.ntp.org"
#define NTP_SERVER_2           "time.google.com"
// If Wi-Fi stays down this long, force a disconnect + reconnect.
#define WIFI_RECONNECT_KICK_MS (60UL * 1000)

// ---------- Hardening ----------
// Reboot if loop() doesn't run for this long.
#define WATCHDOG_TIMEOUT_S     30
// Wi-Fi and BLE share one radio. 1 = favour BLE (fewer keyboard drops), 0 = balanced.
#define COEX_PREFER_BT         1

// ---------- BLE ----------
#define BLE_DEVICE_NAME        "Wake Node"
#define BLE_MANUFACTURER       "DIY"
