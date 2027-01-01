#include "screen.h"

#include <Arduino.h>
#include <ESP32Encoder.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <time.h>

#include <atomic>

#include "config.h"
#include "log.h"

// ---------- hooks the animations need (see include/acts.h) ----------
static float frand() { return (esp_random() >> 8) * (1.0f / 16777216.0f); }

static bool clockHM(int *h, int *m) {
  time_t now = time(nullptr);
  if (now < 1700000000) return false;  // NTP has not synced yet
  struct tm t;
  localtime_r(&now, &t);
  *h = t.tm_hour;
  *m = t.tm_min;
  return true;
}

static const char *volatile s_act = "idle eyes";
static void onAct(const char *name) { s_act = name; }

#include "acts.h"

namespace screen {
namespace {

constexpr int BL_CHANNEL = 0;
constexpr int ENC_COUNTS_PER_STEP = 4;  // EC11: 4 counts per detent in full-quad mode
constexpr uint32_t HOLD_MS = 700;

TFT_eSPI tft;
ESP32Encoder enc;
Preferences prefs;
TaskHandle_t handle = nullptr;

// set from loop(), read by the screen task
volatile bool s_present = false, s_wakeReq = false;
volatile int s_ota = -2;      // -2 none, 0..100 progress, -1 failed
volatile int s_volMsg = 0;    // 1 / -1: volume key sent, 2: Mac not connected
WakeProgress s_wake;          // copied under s_mux
portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
// set by the screen task, taken by loop()
std::atomic<bool> s_click(false);
std::atomic<int> s_vol(0);    // knob detents waiting to be sent as volume keys

int brightness = SCREEN_BRIGHTNESS_DEFAULT;  // %
float dimK = 1, barT = 0, saveT = 0, otaErrT = 0, volT = 0;
int volShown = 0;
uint32_t lastDuty = 0xFFFFFFFF;
volatile float s_fps = 0;

// ---------- output: palette + changed 16x16 tiles only ----------
uint16_t palBE[16];  // the 16 greens as RGB565, bytes already in wire order
uint32_t tileSum[fb::H / 16][fb::W / 16];
uint16_t lineBuf[fb::W] __attribute__((aligned(4)));

void makePalette() {
  for (int i = 0; i < 16; i++) {
    float t = powf(i / 15.0f, 1.25f);
    uint16_t c = i ? tft.color565((uint8_t)(3 + 93 * t), (uint8_t)(10 + 245 * t), (uint8_t)(6 + 130 * t)) : 0;
    palBE[i] = (uint16_t)((c >> 8) | (c << 8));
  }
}

void redrawAll() { memset(tileSum, 0, sizeof tileSum); }

void present() {
  bool open = false;
  for (int ty = 0; ty < fb::H / 16; ty++) {
    uint32_t dirty = 0;
    for (int tx = 0; tx < fb::W / 16; tx++) {
      uint32_t h = 2166136261u;
      const uint8_t *p = fb::buf + ty * 16 * fb::STRIDE + tx * 8;
      for (int r = 0; r < 16; r++, p += fb::STRIDE) {
        uint32_t a, b;
        memcpy(&a, p, 4);
        memcpy(&b, p + 4, 4);
        h = (h ^ a) * 16777619u;
        h = (h ^ b) * 16777619u;
      }
      if (h != tileSum[ty][tx]) { tileSum[ty][tx] = h; dirty |= 1u << tx; }
    }
    int tx = 0;
    while (tx < fb::W / 16) {
      if (!((dirty >> tx) & 1)) { tx++; continue; }
      int t0 = tx;
      while (tx < fb::W / 16 && ((dirty >> tx) & 1)) tx++;
      int w = (tx - t0) * 16;
      if (!open) { tft.startWrite(); open = true; }
      tft.setAddrWindow(t0 * 16, ty * 16, w, 16);
      for (int r = 0; r < 16; r++) {
        const uint8_t *s = fb::buf + (ty * 16 + r) * fb::STRIDE + t0 * 8;
        for (int i = 0; i < w / 2; i++) { lineBuf[2 * i] = palBE[s[i] >> 4]; lineBuf[2 * i + 1] = palBE[s[i] & 15]; }
        tft.pushPixels(lineBuf, (uint32_t)w);
      }
    }
  }
  if (open) tft.endWrite();
}

// ---------- controls ----------
void applyBacklight() {
  uint32_t duty = (uint32_t)(constrain(brightness, 5, 100) * 255 / 100 * dimK);
  if (duty < 4) duty = 4;
  if (duty != lastDuty) { lastDuty = duty; ledcWrite(BL_CHANNEL, duty); }
}

int64_t encoderStep() {
  int64_t c = enc.getCount();
  const int64_t n = ENC_COUNTS_PER_STEP;
  return c >= 0 ? c / n : -((-c + n - 1) / n);  // floor division
}

// PUSH: click = wake sequence, hold = next animation, hold and turn = brightness.
// Without PUSH the knob is the Mac's volume.
void pollKnob(int steps) {
  static bool last = true, used = false;
  static uint32_t tEdge = 0, tDown = 0;
  bool v = digitalRead(PIN_ENC_PUSH);  // active low
  uint32_t now = millis();
  if (v != last && now - tEdge > 30) {
    tEdge = now;
    last = v;
    if (!v) { tDown = now; used = false; }
    else if (!used) s_click = true;  // released after a short press, knob not turned
  }
  if (!last) {  // held down
    if (steps) { brightness = constrain(brightness + steps * 5, 5, 100); barT = 1.5f; saveT = 3; used = true; }
    else if (!used && now - tDown >= HOLD_MS) { used = true; anim::next(); }
  } else if (steps) {
    s_vol += steps;
  }
}

// Shown while an OTA update is written
void drawOta(int pct) {
  fb::text("UPDATING", 64, 60, 4, 15);
  int k = pct * 12 / 100;
  for (int i = 0; i < 12; i++) fb::rect(18 + i * 24, 116, 20, 20, i < k ? 15 : 3);
  char s[8];
  snprintf(s, sizeof s, "%d%%", pct);
  fb::text(s, 160 - (int)strlen(s) * 9, 156, 3, 11);
}

void task(void *) {
  uint32_t lastUs = micros(), frames = 0, statT0 = millis();
  int64_t lastStep = encoderStep();
  for (;;) {
    uint32_t nowUs = micros();
    float dt = (nowUs - lastUs) * 1e-6f;
    if (dt < 1.0f / 60) { vTaskDelay(1); continue; }  // cap at 60 frames a second
    lastUs = nowUs;
    if (dt > 0.1f) dt = 0.1f;

    int64_t st = encoderStep();
    int steps = (int)(st - lastStep);
    lastStep = st;
    anim::g_steps = 0;  // the knob is the Mac's volume, so the games play themselves
    anim::g_now += dt;
    pollKnob(steps);

    // events from loop()
    bool here = s_present, wasAsleep = anim::asleep();
    if (s_wakeReq) { s_wakeReq = false; anim::wkLive = true; anim::play(anim::A_WAKE, wasAsleep); }
    {  // what the wake sequence is doing right now, for the wake screen
      WakeProgress w;
      portENTER_CRITICAL(&s_mux);
      w = s_wake;
      portEXIT_CRITICAL(&s_mux);
      uint32_t nowMs = millis();
      anim::wk.powerSent = w.powerSent;
      anim::wk.elapsed = ((w.finished ? w.endMs : nowMs) - w.startMs) / 1000.0f;
      int32_t left = (int32_t)(w.hdmiDueMs - nowMs);
      anim::wk.bootLeft = w.powerSent && w.hdmiSent == 0 && left > 0 ? left / 1000.0f : 0;
      anim::wk.expected = (TV_BOOT_DELAY_MS + HDMI_REPEAT_DELAY_MS + 100 + MAC_KEY_REPEATS * (MAC_KEY_REPEAT_DELAY_MS + 60)) / 1000.0f;
      anim::wk.hdmiSent = w.hdmiSent; anim::wk.hdmiTotal = 2;
      anim::wk.keysSent = w.keysSent; anim::wk.keysTotal = MAC_KEY_REPEATS;
      anim::wk.bleWaiting = w.bleWaiting;
      anim::wk.finished = w.finished;
    }
    if (!here && anim::zz == 0 && !anim::inAct) anim::setAsleep(true);
    if (here && anim::asleep()) anim::setAsleep(false);

    fb::clear();
    int o = s_ota;
    if (o >= 0) drawOta(o);
    else {
      if (o == -1) { s_ota = -2; otaErrT = 3; }
      anim::frame(dt);
      if (otaErrT > 0) { otaErrT -= dt; fb::rect(0, 198, fb::W, 42, 0); fb::text("UPDATE FAILED", 43, 208, 3, 15); }
    }

    int vm = s_volMsg;
    if (vm) { s_volMsg = 0; volShown = vm; volT = 0.9f; }
    if (volT > 0) {
      volT -= dt;
      const char *msg = volShown == 2 ? "NO MAC" : volShown > 0 ? "VOL +" : "VOL -";
      fb::rect(0, 204, fb::W, 36, 0);
      fb::text(msg, 160 - (int)strlen(msg) * 9, 210, 3, 15);
    }
    if (barT > 0) {
      barT -= dt;
      fb::rect(58, 210, 204, 18, 0);
      fb::rect(60, 212, 200, 14, 6);
      fb::rect(62, 214, 196, 10, 0);
      fb::rect(62, 214, 196.0f * brightness / 100, 10, 15);
    }
    if (saveT > 0) { saveT -= dt; if (saveT <= 0) prefs.putUChar("bl", (uint8_t)brightness); }
    present();

    // dim while asleep, full brightness for a game or any other animation
    float target = anim::asleep() && barT <= 0 && volT <= 0 ? SCREEN_SLEEP_DIM : 1.0f;
    dimK += (target - dimK) * fminf(1, dt * 1.5f);
    applyBacklight();

    frames++;
    uint32_t ms = millis();
    if (ms - statT0 >= 1000) { s_fps = frames * 1000.0f / (ms - statT0); frames = 0; statT0 = ms; }
    vTaskDelay(1);  // always let the idle task run (task watchdog)
  }
}

}  // namespace

void begin() {
  bool ok = fb::begin();  // first thing: one contiguous 38 KB block, before Wi-Fi and BLE split the heap

  ledcSetup(BL_CHANNEL, 5000, 8);
  ledcAttachPin(PIN_TFT_BL, BL_CHANNEL);
  ledcWrite(BL_CHANNEL, 0);

  prefs.begin("screen", false);
  brightness = constrain((int)prefs.getUChar("bl", SCREEN_BRIGHTNESS_DEFAULT), 5, 100);

  tft.init();
  tft.setRotation(SCREEN_ROTATION);
  tft.fillScreen(TFT_BLACK);
  if (!ok) {
    LOGF("Screen: no memory for the frame buffers, screen disabled");
    ledcWrite(BL_CHANNEL, 120);
    tft.setTextColor(TFT_RED, TFT_BLACK);
    tft.drawString("NO MEMORY FOR FRAME BUFFER", 8, 8, 2);
    return;
  }
  makePalette();
  redrawAll();

  pinMode(PIN_ENC_PUSH, INPUT_PULLUP);
  ESP32Encoder::useInternalWeakPullResistors = puType::up;
  enc.attachFullQuad(PIN_ENC_B, PIN_ENC_A);  // B first: clockwise counts up on this module
  enc.setFilter(1023);
  enc.clearCount();

  anim::mode = anim::MODE_PET;
  anim::gapMin = SCREEN_ANIM_GAP_MIN_S;
  anim::gapMax = SCREEN_ANIM_GAP_MAX_S;
  anim::begin();

  xTaskCreatePinnedToCore(task, "screen", 6144, nullptr, 1, &handle, 0);
  LOGF("Screen: started (brightness %d%%), heap %lu, largest block %lu", brightness, (unsigned long)ESP.getFreeHeap(),
       (unsigned long)ESP.getMaxAllocHeap());
}

void setPresent(bool on) { s_present = on; }
void wakeStarted() { s_wakeReq = true; }
void wakeProgress(const WakeProgress &p) {
  portENTER_CRITICAL(&s_mux);
  s_wake = p;
  portEXIT_CRITICAL(&s_mux);
}
void ota(int percent) { s_ota = percent < 0 ? -1 : percent > 100 ? 100 : percent; }
bool takeClick() { return s_click.exchange(false); }
int takeVolume() { return s_vol.exchange(0); }
void volumeShown(int dir, bool sent) { s_volMsg = sent ? (dir > 0 ? 1 : -1) : 2; }

void status() {
  const char *what = anim::zz == 1 ? "asleep" : anim::zz == 2 ? "waking up" : anim::inAct ? (const char *)s_act : "idle eyes";
  LOGF("screen=%s fps=%.0f brightness=%d%% stack_free=%u largest_block=%lu", what, (double)s_fps, brightness,
       handle ? (unsigned)uxTaskGetStackHighWaterMark(handle) : 0u, (unsigned long)ESP.getMaxAllocHeap());
}

}  // namespace screen
