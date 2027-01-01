// acts.h: the screen animations and the director that sequences them.
// Platform-independent. Before including this file, define:
//   static float frand();                   // random number in [0, 1)
//   static bool  clockHM(int *h, int *m);   // local time for the "characters" act; false if unknown
//   static void  onAct(const char *name);   // called when an animation starts
// Every animation starts from the idle eyes and ends on them.
// All coordinates are for the 320x240 landscape screen; brightness levels are 0..15.
#pragma once
#include <stdio.h>

#include "fb.h"

namespace anim {
using namespace fb;

static const float PI_F = 3.14159265f, TAU_F = 6.2831853f;

// Optional knob input for the two games. The firmware leaves g_steps at 0 (its knob is the
// Mac's volume), so the games play themselves; feed detents here to take over a paddle.
static int g_steps = 0;          // detents turned since the last frame
static bool g_knobUsed = false;  // set by an animation that uses the knob itself (the games)
static float g_now = 0, g_userT = -100;
static bool user() { return g_now - g_userT < 2.0f; }  // the knob was turned within the last 2 s

static inline float clf(float v, float a = 0, float b = 1) { return v < a ? a : v > b ? b : v; }
static inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static inline float ease(float t) { t = clf(t); return t * t * (3 - 2 * t); }
static inline float se(float t, float a, float b) { return ease((t - a) / (b - a)); }
static inline float sgn(float v) { return v > 0 ? 1.0f : v < 0 ? -1.0f : 0.0f; }

// ---------- eyes ----------
static const float EW = 88, EH = 124, ER = 28, ELX = 90, ERX = 230, ECY = 120;  // eye width, height, corner radius, centres

// One eye. happy: cut from below, lid: cut from above, slant: slanted cut from above
// (inner > 0 lowers the right end, otherwise the left end).
static void eye(float cx, float cy, float w, float h, float l, float happy = 0, float lid = 0, float slant = 0, int inner = 0) {
  rr(cx - w / 2, cy - h / 2, w, h, ER, l);
  if (happy > 0.01f) ell(cx, cy + h / 2 + (1 - happy) * h * 0.7f, w * 0.78f, h * 0.62f, 0);
  if (lid > 0.01f) rect(cx - w / 2 - 2, cy - h / 2 - 2, w + 4, h * lid + 2, 0);
  if (slant > 0.01f) {
    float x0 = cx - w / 2 - 2, x1 = cx + w / 2 + 2, y0 = cy - h / 2 - 2, d = slant * h * 0.5f;
    float p[8] = {x0, y0, x1, y0, x1, y0 + (inner > 0 ? d : 0), x0, y0 + (inner > 0 ? 0 : d)};
    poly(p, 4, 0);
  }
}

static void eyes(float open, float gx, float gy, float l = 15) {
  float h = fmaxf(6, EH * open);
  eye(ELX + gx, ECY + gy, EW, h, l);
  eye(ERX + gx, ECY + gy, EW, h, l);
}

// Both eyes morph from their rest rectangles to target rectangles {x, y, w, h, r}; m = 0..1
static void eyePair(float m, const float *a, const float *b) {
  rr(lerpf(ELX - EW / 2, a[0], m), lerpf(ECY - EH / 2, a[1], m), lerpf(EW, a[2], m), lerpf(EH, a[3], m), lerpf(ER, a[4], m), 15);
  rr(lerpf(ERX - EW / 2, b[0], m), lerpf(ECY - EH / 2, b[1], m), lerpf(EW, b[2], m), lerpf(EH, b[3], m), lerpf(ER, b[4], m), 15);
}

static void closedEyes(float l = 15) {
  rr(ELX - EW / 2, ECY - 4, EW, 8, 4, l);
  rr(ERX - EW / 2, ECY - 4, EW, 8, 4, l);
}

// Idle behaviour: blink, double blink, glance around
struct Sim {
  float gx, gy, tgx, tgy, nb, ng, bt;
  bool dbl;
  void reset() { gx = gy = tgx = tgy = 0; bt = -1; nb = 1 + frand() * 2; ng = 0.7f; dbl = false; }
  // returns how open the eyes are, 0..1
  float step(float dt, bool settle) {
    if (settle) { tgx = tgy = 0; }
    else {
      ng -= dt;
      if (ng <= 0) {
        if (frand() < 0.4f) { tgx = tgy = 0; }
        else { tgx = (frand() * 2 - 1) * 28; tgy = (frand() * 2 - 1) * 14; }
        ng = 1.2f + frand() * 2.8f;
      }
      nb -= dt;
      if (nb <= 0 && bt < 0) { bt = 0; dbl = frand() < 0.2f; nb = 2 + frand() * 4; }
    }
    float k = 1 - expf(-dt * 12);
    gx += (tgx - gx) * k;
    gy += (tgy - gy) * k;
    float o = 1;
    if (bt >= 0) {
      bt += dt;
      o = bt < 0.07f ? 1 - bt / 0.07f : bt < 0.17f ? (bt - 0.07f) / 0.1f : 1;
      if (bt >= 0.17f) { bt = -1; if (dbl) { dbl = false; nb = 0.06f; } }
    }
    return o;
  }
};
static Sim sim;

static bool inRR(float px, float py, float cx, float cy, float w, float h) {
  float dx = fabsf(px - cx), dy = fabsf(py - cy);
  if (dx > w / 2 || dy > h / 2) return false;
  float r = fminf(ER, h / 2), ax = dx - (w / 2 - r), ay = dy - (h / 2 - r);
  return ax <= 0 || ay <= 0 || ax * ax + ay * ay <= r * r;
}

// Reaction after a game: kind 1 = pleased, -1 = sulking, 0 = neutral; g = 1 left eye, -1 right eye
static void mood(float cx, int g, int kind, float e) {
  if (kind > 0) eye(cx, ECY, EW, EH, 15, e);
  else if (kind < 0) eye(cx, ECY + 8 * e, EW, EH - 30 * e, 15, 0, 0, 0.6f * e, -g);
  else eye(cx, ECY, EW, EH, 15);
}

// ---------- eyes turn into characters: HI, OK, hour, minute ----------
namespace glyph {
static const float WT[5] = {0.8f, 2.9f, 4.9f, 6.7f, 8.6f};
static float DUR = 10.8f;  // 7.1 when the time is unknown (HI, OK only)
static int nw = 4;         // words to show
static float s[2][35], wt[2][35];
static uint8_t tg[2][35];
static int word;
static char words[4][8];

static void init() {
  for (int e = 0; e < 2; e++) for (int c = 0; c < 35; c++) { s[e][c] = 1; tg[e][c] = 1; wt[e][c] = 0; }
  word = -1;
  int h = 0, m = 0;
  nw = clockHM(&h, &m) ? 4 : 2;
  DUR = WT[nw] + 2.2f;
  snprintf(words[0], sizeof words[0], "HI");
  snprintf(words[1], sizeof words[1], "OK");
  snprintf(words[2], sizeof words[2], "%02d", h % 100);
  snprintf(words[3], sizeof words[3], "%02d", m % 100);
}

static void colon(float x, float a) {
  if (a > 0.05f) { rect(x - 7, 81, 14, 14, 15 * a); rect(x - 7, 145, 14, 14, 15 * a); }
}

static bool draw(float t, float dt) {
  int wi = -1;
  for (int i = 0; i <= nw; i++) if (t >= WT[i]) wi = i;
  if (wi != word) {
    word = wi;
    const char *w = (wi >= 0 && wi < nw) ? words[wi] : nullptr;
    for (int e = 0; e < 2; e++) {
      int gi = w ? w[e] - 32 : -1;
      for (int c = 0; c < 35; c++) {
        tg[e][c] = gi < 0 ? 1 : (uint8_t)((FONT[gi * 5 + c % 5] >> (c / 5)) & 1);
        wt[e][c] = frand() * 0.35f;
      }
    }
  }
  float m = se(t, 0, 0.4f) * (1 - se(t, DUR - 0.4f, DUR));
  if (m < 1) {
    float w = lerpf(EW, 80, m), h = lerpf(EH, 112, m), r = lerpf(ER, 1, m);
    rr(ELX - w / 2, ECY - h / 2, w, h, r, 15);
    rr(ERX - w / 2, ECY - h / 2, w, h, r, 15);
    return t >= DUR;
  }
  float gap = 2 * se(t, 0.4f, 0.8f) * (1 - se(t, DUR - 0.8f, DUR - 0.4f));
  for (int e = 0; e < 2; e++) {
    float x0 = (e ? ERX : ELX) - 40, y0 = ECY - 56;
    for (int c = 0; c < 35; c++) {
      if (wt[e][c] > 0) wt[e][c] -= dt;
      else s[e][c] = clf(s[e][c] + sgn(tg[e][c] - s[e][c]) * dt * 7);
      float sz = (16 - gap) * s[e][c];
      if (sz < 0.6f) continue;
      rect(x0 + (c % 5) * 16 + 8 - sz / 2, y0 + (c / 5) * 16 + 8 - sz / 2, sz, sz, 15);
    }
  }
  if (nw == 4) {
    colon(292, se(t, 5.2f, 5.5f) * (1 - se(t, 6.5f, 6.8f)));
    colon(28, se(t, 7.0f, 7.3f) * (1 - se(t, 8.4f, 8.7f)));
  }
  return false;
}
}  // namespace glyph

// ---------- paddle duel: a real match, first to 3. The knob takes the right paddle. ----------
namespace pong {
enum { S_IN, S_WAIT, S_PLAY, S_POINT, S_OUT, S_REACT };
static const float PADL[5] = {14, 0, 10, 56, 2}, PADR[5] = {296, 0, 10, 56, 2};
static int ph, sc[2], pw, dir;
static float pt, el, ly, ry, bx, by, bvx, bvy, err[2];

static void aim(int side) { err[side] = (frand() * 2 - 1) * (10 + hypotf(bvx, bvy) * 0.15f); }

static void serve() {
  float a = (0.15f + frand() * 0.55f) * (frand() < 0.5f ? -1 : 1), sp = 175;
  bx = 160; by = 50 + frand() * 140;
  bvx = dir * sp * cosf(a); bvy = sp * sinf(a);
  aim(dir > 0 ? 1 : 0);
}

// where the ball will cross the line x = px, with bounces off the top and bottom
static float predict(float px) {
  const float span = 228;
  float y = by + bvy * fabsf((px - bx) / bvx) - 6;
  y = fmodf(fmodf(y, 2 * span) + 2 * span, 2 * span);
  return 6 + (y > span ? 2 * span - y : y);
}

static void hit(float py, int side) {
  float sp = fminf(380, hypotf(bvx, bvy) * 1.07f);
  float a = clf((by - py) / 34, -1, 1) * 0.95f + (frand() * 2 - 1) * 0.12f;
  bvx = (side ? -1 : 1) * sp * cosf(a);
  bvy = sp * sinf(a);
  aim(side ? 0 : 1);
}

static float mv(float py, int side, float dt) {
  bool toward = side ? bvx > 0 : bvx < 0;
  float tgt = toward ? predict(side ? 291 : 29) + err[side] : 120 + (by - 120) * 0.35f;
  float sp = (toward ? 210 : 90) * dt;
  return clf(py + clf(tgt - py, -sp, sp), 30, 210);
}

static void init() {
  ph = S_IN; pt = 0; el = 0; ly = ry = 120; sc[0] = sc[1] = 0; pw = -1;
  dir = frand() < 0.5f ? -1 : 1;
  bx = 160; by = 120; bvx = 1; bvy = 0; err[0] = err[1] = 0;
}

static bool draw(float t, float dt) {
  (void)t;
  pt += dt;
  g_knobUsed = true;
  if (g_steps) g_userT = g_now;
  bool u = user();
  if (ph == S_REACT) {
    float e = se(pt, 0, 0.25f) * (1 - se(pt, 1.3f, 1.6f));
    int w = sc[0] == sc[1] ? -1 : sc[0] > sc[1] ? 0 : 1;
    mood(ELX, 1, w < 0 ? 0 : w == 0 ? 1 : -1, e);
    mood(ERX, -1, w < 0 ? 0 : w == 1 ? 1 : -1, e);
    return pt >= 1.6f;
  }
  float m = 1;
  if (ph == S_IN) { m = se(pt, 0, 0.9f); if (pt >= 0.9f) { ph = S_WAIT; pt = 0; } }
  if (ph == S_OUT) {
    m = 1 - se(pt, 0.4f, 1.3f);
    float k = fminf(1, dt * 8);
    ly += (120 - ly) * k; ry += (120 - ry) * k;
    if (pt >= 1.3f) { ph = S_REACT; pt = 0; eyes(1, 0, 0); return false; }
  }
  for (int y = 6; y < H; y += 24) rect(158, y, 4, 12, 6 * m);
  bool fl = ph == S_POINT && ((int)(pt * 6)) % 2 == 0;
  chr('0' + sc[0], 112, 10, 4, (fl && pw == 0 ? 15 : 8) * m);
  chr('0' + sc[1], 188, 10, 4, (fl && pw == 1 ? 15 : 8) * m);
  if (m < 1) {
    float a[5] = {PADL[0], ly - 28, PADL[2], PADL[3], PADL[4]}, b[5] = {PADR[0], ry - 28, PADR[2], PADR[3], PADR[4]};
    eyePair(m, a, b);
    return false;
  }
  if (ph == S_WAIT && pt > 0.6f) { serve(); ph = S_PLAY; }
  if (ph == S_PLAY) {
    el += dt;
    for (int i = 0; i < 2; i++) {
      float h = dt / 2;
      bx += bvx * h; by += bvy * h;
      if (by < 6) { by = 6; bvy = fabsf(bvy); }
      if (by > 234) { by = 234; bvy = -fabsf(bvy); }
      if (bvx < 0 && bx <= 29 && bx > 12 && fabsf(by - ly) < 34) { bx = 29; hit(ly, 0); }
      else if (bvx > 0 && bx >= 291 && bx < 308 && fabsf(by - ry) < 34) { bx = 291; hit(ry, 1); }
    }
    ly = mv(ly, 0, dt);
    ry = u ? clf(ry + g_steps * 14, 30, 210) : mv(ry, 1, dt);
    if (bx < -12 || bx > 332) { pw = bx < 0 ? 1 : 0; sc[pw]++; dir = pw == 1 ? -1 : 1; ph = S_POINT; pt = 0; }
  } else if (u && ph != S_OUT) {
    ry = clf(ry + g_steps * 14, 30, 210);
  }
  if (ph == S_POINT && pt > 1) {
    if (sc[0] >= 3 || sc[1] >= 3 || el > 30) { ph = S_OUT; pt = 0; }
    else { ph = S_WAIT; pt = 0.2f; }
  }
  rect(14, ly - 28, 10, 56, 15);
  rect(296, ry - 28, 10, 56, 15);
  if (ph == S_PLAY) rect(bx - 5, by - 5, 10, 10, 15);
  return false;
}
}  // namespace pong

// ---------- brick breaker: a real game, three lives. The knob takes the paddle. ----------
namespace bricks {
enum { S_IN, S_PLAY, S_LOST, S_END, S_REACT };
static const float BLK_L[5] = {50, 36, 81, 57, 4}, BLK_R[5] = {190, 36, 81, 57, 4};
struct Brick { float x, y, s, w; bool a; };
static Brick br[32];
static int ph, lives, res;
static bool reg;
static float pt, el, px, bx, by, bvx, bvy, aimOff, err;

static void reroll() { aimOff = (frand() * 2 - 1) * 22; err = (frand() * 2 - 1) * (5 + el * 0.3f); }

static void serve() {
  float a = -PI_F / 2 + (frand() * 2 - 1) * 0.8f, sp = 230;
  bx = px; by = 212; bvx = sp * cosf(a); bvy = sp * sinf(a);
  reroll();
}

// where the ball will land on the paddle line, with bounces off the side walls
static float predict() {
  if (bvy <= 0) return bx;
  const float span = 304;
  float x = bx + bvx * ((214 - by) / bvy) - 8;
  x = fmodf(fmodf(x, 2 * span) + 2 * span, 2 * span);
  return 8 + (x > span ? 2 * span - x : x);
}

static void init() {
  ph = S_IN; pt = 0; el = 0; lives = 3; res = 0; reg = false; px = 160; aimOff = 0; err = 0;
  bx = 160; by = 212; bvx = 0; bvy = -1;
  int n = 0;
  for (int e = 0; e < 2; e++) for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) {
    br[n].x = (e ? 190 : 50) + c * 21; br[n].y = 36 + r * 15; br[n].s = 1; br[n].w = 0; br[n].a = true; n++;
  }
}

static bool draw(float t, float dt) {
  (void)t;
  pt += dt;
  g_knobUsed = true;
  if (g_steps) g_userT = g_now;
  bool u = user();
  float p = pt;
  if (ph == S_REACT) {
    float e = se(p, 0, 0.25f) * (1 - se(p, 1.3f, 1.6f));
    mood(ELX, 1, res, e); mood(ERX, -1, res, e);
    return p >= 1.6f;
  }
  float m = 1, gap = 1, pk = 1;
  if (ph == S_IN) {
    m = se(p, 0, 0.9f); gap = se(p, 0.9f, 1.2f); pk = se(p, 0.9f, 1.3f);
    if (p >= 1.4f) { serve(); ph = S_PLAY; }
  }
  if (ph == S_END) {
    if (!reg) { reg = true; for (int i = 0; i < 32; i++) if (!br[i].a) br[i].w = 0.1f + frand() * 0.55f; }
    pk = 1 - se(p, 0, 0.4f); gap = 1 - se(p, 0.9f, 1.2f); m = 1 - se(p, 1.2f, 2.1f);
    if (p >= 2.1f) { ph = S_REACT; pt = 0; eyes(1, 0, 0); return false; }
  }
  if (m < 1) { eyePair(m, BLK_L, BLK_R); return false; }
  if (ph == S_PLAY) {
    el += dt;
    for (int i = 0; i < 2; i++) {
      float h = dt / 2;
      bx += bvx * h; by += bvy * h;
      if (bx < 8) { bx = 8; bvx = fabsf(bvx); }
      if (bx > 312) { bx = 312; bvx = -fabsf(bvx); }
      if (by < 8) { by = 8; bvy = fabsf(bvy); }
      if (bvy > 0 && by >= 214 && by < 226 && fabsf(bx - px) < 31) {
        by = 214;
        float sp = fminf(300, hypotf(bvx, bvy) * 1.02f);
        float a = -PI_F / 2 + clf((bx - px) / 28, -1, 1) + (frand() * 2 - 1) * 0.08f;
        bvx = sp * cosf(a); bvy = sp * sinf(a);
        reroll();
      }
      for (int k = 0; k < 32; k++) {
        Brick &b = br[k];
        if (!b.a) continue;
        if (bx + 4 > b.x && bx - 4 < b.x + 18 && by + 4 > b.y && by - 4 < b.y + 12) {
          b.a = false;
          float ox = fminf(bx + 4 - b.x, b.x + 18 - (bx - 4)), oy = fminf(by + 4 - b.y, b.y + 12 - (by - 4));
          if (ox < oy) bvx = -bvx; else bvy = -bvy;
          break;
        }
      }
    }
    if (u) px = clf(px + g_steps * 16, 30, 290);
    else {
      float tgt = bvy > 0 ? predict() - aimOff + err : bx, sp = (bvy > 0 ? 250 : 120) * dt;
      px = clf(px + clf(tgt - px, -sp, sp), 30, 290);
    }
    bool any = false;
    for (int k = 0; k < 32; k++) any = any || br[k].a;
    if (by > 246) { lives--; ph = S_LOST; pt = 0; }
    else if (!any) { res = 1; ph = S_END; pt = 0; }
    else if (el > 34) { res = 0; ph = S_END; pt = 0; }
  } else if (u && ph == S_LOST) {
    px = clf(px + g_steps * 16, 30, 290);
  }
  if (ph == S_LOST && pt > 0.8f) {
    if (lives > 0) { serve(); ph = S_PLAY; }
    else { res = -1; ph = S_END; pt = 0; }
  }
  float ex = 3 * (1 - gap);
  for (int k = 0; k < 32; k++) {
    Brick &b = br[k];
    if (reg && !b.a) { b.w -= dt; if (b.w <= 0) b.a = true; }
    b.s = clf(b.s + sgn((b.a ? 1.0f : 0.0f) - b.s) * dt * 7);
    if (b.s < 0.05f) continue;
    float w = (18 + ex) * b.s, h = (12 + ex) * b.s;
    rect(b.x + 9 + ex / 2 - w / 2, b.y + 6 + ex / 2 - h / 2, w, h, 15);
  }
  for (int i = 0; i < lives; i++) rect(8 + i * 12, 8, 8, 8, 9 * pk);
  if (pk > 0.01f) rr(px - 26, 222 + (1 - pk) * 24, 52, 8, 3, 15);
  if (ph == S_PLAY) rect(bx - 4, by - 4, 8, 8, 15);
  return false;
}
}  // namespace bricks

// ---------- basic moods: look around, happy, suspicious, surprised, sleepy ----------
namespace moods {
static const float DUR = 9.4f;
enum { GX, GY, HL, HR, WD, HAPPY, SLANT, LID, NP };
static const float DEF[NP] = {0, 0, 1, 1, EW, 0, 0, 0};
static float p[NP];

static void target(float t, float *tg) {
  for (int i = 0; i < NP; i++) tg[i] = DEF[i];
  if (t >= 8.4f) return;
  if (t >= 6.6f) { tg[LID] = 0.56f; tg[GY] = 12; }
  else if (t >= 5.4f) { tg[WD] = EW + 12; tg[HL] = tg[HR] = 1.13f; tg[GY] = -4; }
  else if (t >= 3.8f) { tg[HL] = 0.5f; tg[HR] = 0.72f; tg[SLANT] = 0.7f; tg[GX] = 15; }
  else if (t >= 2.2f) { tg[HAPPY] = 1; tg[GY] = -6; }
  else if (t >= 1.1f) tg[GX] = 27;
  else tg[GX] = -27;
}

static void init() { for (int i = 0; i < NP; i++) p[i] = DEF[i]; }

static bool draw(float t, float dt) {
  float tg[NP];
  target(t, tg);
  float k = 1 - expf(-dt * 11);
  for (int i = 0; i < NP; i++) p[i] += (tg[i] - p[i]) * k;
  eye(ELX + p[GX], ECY + p[GY], p[WD], EH * p[HL], 15, p[HAPPY], p[LID], p[SLANT], 1);
  eye(ERX + p[GX], ECY + p[GY], p[WD], EH * p[HR], 15, p[HAPPY], p[LID], p[SLANT], -1);
  return t >= DUR;
}
}  // namespace moods

// ---------- manga moods: expressions switched on a blink ----------
namespace manga {
static const int N = 15;
static const float SEG = 2.6f;   // seconds each expression stays
static bool shortRun = false;    // true: three random expressions instead of all fifteen
static int order[N], n = N;
static float DUR = N * SEG + 0.4f;
static const char *const NAMES[N] = {"happy ^ ^", "wink", "sparkle", "love", "blush", "ouch > <", "nervous, sweat drop", "angry, vein mark",
                                     "crying T T", "shock", "dizzy @ @", "knocked out X X", "unimpressed - -", "starry", "curious"};

static void up(float cx, float y, float r, float w) { tarc(cx, y, r, PI_F + 0.45f, TAU_F - 0.45f, w, 15); }

static void drop(float x, float y, float r, float l) {
  tri(x - r * 0.92f, y - r * 0.4f, x, y - r * 2.3f, x + r * 0.92f, y - r * 0.4f, l);
  circ(x, y, r, l);
  tarc(x - 1, y + 1, r * 0.55f, 2.3f, 3.5f, 2, 0);
}

static void vein(float x, float y, float s) {
  static const int QD[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
  for (int i = 0; i < 4; i++) {
    float a = atan2f((float)-QD[i][1], (float)-QD[i][0]);
    tarc(x + QD[i][0] * 11 * s, y + QD[i][1] * 11 * s, 8 * s, a - 0.8f, a + 0.8f, 4, 15);
  }
}

static void expr(int i, float lt) {
  switch (i) {
    case 0: {  // happy ^ ^
      float b = -6 * fabsf(sinf(lt * 9)) * expf(-lt * 2.5f);
      up(ELX, ECY + 26 + b, 40, 16); up(ERX, ECY + 26 + b, 40, 16);
    } break;
    case 1: {  // wink
      eye(ELX, ECY, EW, EH, 15); up(ERX, ECY + 26, 40, 16);
      float s = se(lt, 0.1f, 0.35f);
      star(292, 46, 22 * s, 6 * s, 4, lt * 1.5f, 15);
    } break;
    case 2: {  // sparkle
      float j = sinf(lt * 14) * 1.5f;
      for (int e = 0; e < 2; e++) {
        float cx = e ? ERX : ELX;
        eye(cx, ECY, EW + 8, EH + 8, 15); circ(cx - 17 + j, ECY - 28, 16, 0); circ(cx + 19 - j, ECY + 32, 8, 0);
      }
      static const float SPK[4][3] = {{20, 36, 0}, {160, 26, 1.1f}, {304, 60, 2.2f}, {160, 214, 3.3f}};
      for (int k = 0; k < 4; k++) { float s = fabsf(sinf(lt * 4 + SPK[k][2])); star(SPK[k][0], SPK[k][1], 15 * s, 4 * s, 4, 0, 15); }
    } break;
    case 3: {  // love
      float s = 1 + 0.1f * sinf(lt * 12);
      heart(ELX, ECY + 4, 38 * s, 15); heart(ERX, ECY + 4, 38 * s, 15);
      heart(160, 60 - fmodf(lt, 1.3f) * 26, 8, 15 * (1 - fmodf(lt, 1.3f) / 1.3f));
    } break;
    case 4:  // blush
      for (int e = 0; e < 2; e++) {
        float cx = e ? ERX : ELX;
        up(cx, ECY + 12, 38, 15);
        for (int k = -1; k <= 1; k++) tline(cx + k * 14 - 5, ECY + 60, cx + k * 14 + 5, ECY + 46, 3.5f, 10);
      }
      break;
    case 5: {  // ouch > <
      float sx = sinf(lt * 40) * 2.5f;
      for (int e = 0; e < 2; e++) {
        float cx = e ? ERX : ELX, g = e ? -1 : 1;
        tline(cx - g * 28 + sx, ECY - 36, cx + g * 24 + sx, ECY, 15, 15);
        tline(cx + g * 24 + sx, ECY, cx - g * 28 + sx, ECY + 36, 15, 15);
      }
    } break;
    case 6: {  // nervous, sweat drop
      eye(ELX - 16, ECY + 8, 66, 78, 15); eye(ERX - 16, ECY + 8, 66, 78, 15);
      float y = fmodf(lt, 2.0f);
      drop(292, 40 + y * 36, 11, 12);
    } break;
    case 7:  // angry, vein mark
      eye(ELX, ECY + 6, EW, EH * 0.84f, 15, 0, 0, 0.85f, 1); eye(ERX, ECY + 6, EW, EH * 0.84f, 15, 0, 0, 0.85f, -1);
      vein(288, 40, 1 + 0.15f * sinf(lt * 16));
      break;
    case 8:  // crying T T
      for (int e = 0; e < 2; e++) {
        float cx = e ? ERX : ELX;
        rr(cx - EW / 2, ECY - 42, EW, 15, 6, 15);
        for (float y = ECY - 46 + fmodf(lt * 90, 20); y < 238; y += 20) {
          float y0 = fmaxf(ECY - 24, y);
          rect(cx - 12, y0, 24, fminf(14, y + 14 - y0), 11);
        }
      }
      break;
    case 9: {  // shock
      float sx = sinf(lt * 45) * 3 * expf(-lt * 2);
      for (int e = 0; e < 2; e++) {
        float cx = e ? ERX : ELX;
        rr(cx - 48 + sx, ECY - 66, 96, 132, 28, 15); rr(cx - 39 + sx, ECY - 57, 78, 114, 20, 0); circ(cx + sx, ECY, 7, 15);
      }
      chr('!', 288, 6, 5, 15);
      for (int k = 0; k < 5; k++) rect(8 + k * 8, 6, 3, 26 + (k % 2) * 12, 7);
    } break;
    case 10:  // dizzy @ @
      for (int e = 0; e < 2; e++) {
        float cx = e ? ERX : ELX, g = e ? -1 : 1, px = 0, py = 0;
        for (int k = 0; k <= 48; k++) {
          float a = k / 48.0f * TAU_F * 2.6f, r = 4 + a * 2.55f, q = (a + lt * 7) * g;
          float x = cx + r * cosf(q), y = ECY + r * sinf(q);
          if (k) tline(px, py, x, y, 7, 15);
          px = x; py = y;
        }
      }
      break;
    case 11:  // knocked out X X
      for (int e = 0; e < 2; e++) {
        float cx = e ? ERX : ELX;
        tline(cx - 30, ECY - 38, cx + 30, ECY + 38, 15, 15); tline(cx + 30, ECY - 38, cx - 30, ECY + 38, 15, 15);
      }
      break;
    case 12:  // unimpressed - -
      rr(ELX - EW / 2, ECY - 8, EW, 16, 7, 15); rr(ERX - EW / 2, ECY - 8, EW, 16, 7, 15);
      for (int k = 0; k < 3; k++) if (lt > 0.3f + k * 0.35f) circ(252 + k * 19, 50, 5.5f, 13);
      break;
    case 13: {  // starry
      float s = 1 + 0.08f * sinf(lt * 10);
      star(ELX, ECY, 56 * s, 24 * s, 5, lt * 0.8f, 15); star(ERX, ECY, 56 * s, 24 * s, 5, -lt * 0.8f, 15);
    } break;
    default:  // curious
      eye(ELX, ECY + 12, EW, 72, 15); eye(ERX, ECY - 8, EW + 4, EH + 10, 15);
      chr('?', 288, 8 + (int)lroundf(3 * sinf(lt * 6)), 5, 15);
      break;
  }
}

static void init() {
  for (int i = 0; i < N; i++) order[i] = i;
  n = N;
  if (shortRun) {
    for (int i = 0; i < 3; i++) { int j = i + (int)(frand() * (N - i)); int t = order[i]; order[i] = order[j]; order[j] = t; }
    n = 3;
  }
  DUR = n * SEG + 0.4f;
}

static bool draw(float t, float dt) {
  (void)dt;
  if (t >= n * SEG) { eyes(lerpf(0.06f, 1, se(t, n * SEG, DUR - 0.05f)), 0, 0); return t >= DUR; }
  int i = (int)(t / SEG);
  float lt = t - i * SEG;
  if (lt < 0.08f || lt > SEG - 0.08f) closedEyes();
  else expr(order[i], lt - 0.08f);
  return false;
}
}  // namespace manga

// ---------- code rain: glyphs inside the eye shapes stay bright ----------
namespace rain {
static const float DUR = 12;
static const char RSET[] = "0123456789ABCDEFHKLNPRSTXYZ<>=+*#%$&@/?";
struct Col { float y, v; int n; };
static Col col[20];
static uint8_t g[300];

static uint8_t rg() { return (uint8_t)RSET[(int)(frand() * (sizeof(RSET) - 1))]; }
static void respawn(Col &c, bool first) { c.y = first ? -1 - frand() * 14 : -frand() * 6; c.v = 7 + frand() * 9; c.n = 5 + (int)(frand() * 7); }

static void init() {
  for (int i = 0; i < 300; i++) g[i] = rg();
  for (int i = 0; i < 20; i++) respawn(col[i], true);
  sim.reset();
}

static bool draw(float t, float dt) {
  float k = se(t, 0, 0.9f) * (1 - se(t, DUR - 1, DUR));
  bool stop = t > DUR - 2.4f;
  float open = sim.step(dt, t < 1 || t > DUR - 1.6f);
  for (int i = 0; i < 20; i++) { col[i].y += col[i].v * dt; if (col[i].y - col[i].n > 15 && !stop) respawn(col[i], false); }
  for (int i = 0; i < 5; i++) g[(int)(frand() * 300)] = rg();
  float eh = fmaxf(6, EH * open), ex = sim.gx, ey = sim.gy;
  if (k < 1) eyes(open, ex, ey, 15 * (1 - k));
  int fl = (int)(t * 3);
  for (int x = 0; x < 20; x++) {
    const Col &c = col[x];
    for (int y = 0; y < 15; y++) {
      float d = c.y - y, l = 0;
      bool head = d >= 0 && d < 1;
      if (d >= 0 && d < c.n) l = head ? 9 : 1 + 5 * (1 - d / c.n);
      float px = x * 16 + 8, py = y * 16 + 8;
      uint8_t ch = g[y * 20 + x];
      if (inRR(px, py, ELX + ex, ECY + ey, EW, eh) || inRR(px, py, ERX + ex, ECY + ey, EW, eh))
        l = lerpf(l, fmaxf(l, head ? 15 : 12 + (ch + fl) % 4), k);
      if (l >= 1) chr(ch, x * 16 + 3, y * 16 + 1, 2, l);
    }
  }
  return t >= DUR;
}
}  // namespace rain

// ---------- wake screen: what the wake sequence is really doing, with timers ----------
// The platform fills `wk` from the real sequence every frame. When the act is started
// without a real wake ("next animation" on the knob), it plays a scripted example and
// says DEMO in the header.
struct WakeState {
  bool powerSent;    // TV power-on has gone out
  float elapsed;     // seconds since the sequence started; stops when it has finished
  float bootLeft;    // seconds left before the HDMI command is sent
  float expected;    // seconds the whole sequence normally takes (for the progress bar)
  int hdmiSent, hdmiTotal, keysSent, keysTotal;
  bool bleWaiting;   // the Mac is not connected over BLE, retrying
  bool finished;
};
static WakeState wk;
static bool wkLive = false;  // set by the platform right before it starts the act for a real wake

namespace wake {
static bool live;
static float tDone, finalT;
static bool finalOk;
static WakeState v;

static void simulate(float t, WakeState &s) {
  s.expected = 5.4f; s.hdmiTotal = 2; s.keysTotal = 5; s.bleWaiting = false;
  s.powerSent = t >= 0.05f;
  s.bootLeft = clf(4.05f - t, 0, 4);
  s.hdmiSent = t >= 4.55f ? 2 : t >= 4.05f ? 1 : 0;
  s.keysSent = (int)clf((float)(int)((t - 4.65f) / 0.15f + 1), 0, 5);
  s.finished = s.keysSent >= 5;
  s.elapsed = s.finished ? 5.25f : t;
}

static void right(const char *str, int y, float l) { text(str, 308 - ((int)strlen(str) * 18 - 3), y, 3, l); }

// state: 0 still to come, 1 happening now, 2 done
static void row(int i, const char *label, const char *status, int state) {
  int y = 50 + i * 32;
  text(label, 12, y, 3, state == 0 ? 5 : state == 1 ? 15 : 9);
  if (status[0]) right(status, y, 15);
}

static void list(const WakeState &s, float t) {
  char b[24];
  text(live ? "WAKE" : "DEMO", 12, 10, 3, 15);
  snprintf(b, sizeof b, "%.1fS", (double)s.elapsed);
  right(b, 10, 15);
  rect(12, 38, 296, 2, 8);
  int act = !s.powerSent ? 0 : s.hdmiSent == 0 ? 1 : s.hdmiSent < s.hdmiTotal ? 2 : s.finished ? 4 : 3;
  bool blink = ((int)(t * 3)) % 2 == 0;

  row(0, "TV POWER", s.powerSent ? "SENT" : "", act == 0 ? 1 : 2);

  if (act == 1) snprintf(b, sizeof b, "%.1fS", (double)s.bootLeft);
  else snprintf(b, sizeof b, "%s", act > 1 ? "DONE" : "");
  row(1, "WAIT FOR TV", b, act < 1 ? 0 : act == 1 ? 1 : 2);

  if (s.hdmiSent == 0) b[0] = 0;
  else if (s.hdmiSent < s.hdmiTotal) snprintf(b, sizeof b, "%d/%d", s.hdmiSent, s.hdmiTotal);
  else snprintf(b, sizeof b, "SENT");
  row(2, "HDMI2 INPUT", b, act < 2 ? 0 : act == 2 ? 1 : 2);

  if (act < 3) b[0] = 0;
  else if (s.keysSent >= s.keysTotal) snprintf(b, sizeof b, "SENT");
  else if (act == 3 && s.bleWaiting) snprintf(b, sizeof b, "%s", blink ? "WAIT BLE" : "");
  else if (act == 4 && s.keysSent == 0) snprintf(b, sizeof b, "NO BLE");
  else snprintf(b, sizeof b, "%d/%d", s.keysSent, s.keysTotal);
  row(3, "MAC KEY", b, act < 3 ? 0 : act == 3 ? 1 : 2);

  float frac = s.finished ? 1 : clf(s.expected > 0 ? s.elapsed / s.expected : 0, 0, 0.95f);
  int k = (int)(frac * 12 + 0.001f);
  for (int n = 0; n < 12; n++) rect(12 + n * 25, 190, 21, 18, n < k ? 15 : 3);
}

static void init() { live = wkLive; wkLive = false; tDone = -1; finalT = 0; finalOk = false; }

static bool draw(float t, float dt) {
  (void)dt;
  if (t < 0.25f) { eyes(lerpf(1, 0.06f, se(t, 0, 0.25f)), 0, 0); return false; }
  if (tDone < 0) {
    if (live) v = wk; else simulate(t - 0.25f, v);
    if (v.finished || t > 45) { tDone = t; finalT = v.elapsed; finalOk = v.keysSent >= v.keysTotal; }
  }
  float td = tDone < 0 ? -1 : t - tDone;
  if (td < 0.7f) { list(v, t); return false; }
  if (td < 2.7f) {  // result banner, then the picture collapses like a CRT switching off
    char b[24];
    if (finalOk) snprintf(b, sizeof b, "DONE %.1fS", (double)finalT);
    else snprintf(b, sizeof b, "BLE FAILED");
    int x = (W - ((int)strlen(b) * 30 - 5)) / 2;
    bool on = td < 2.2f && ((int)((td - 0.7f) * 2.5f)) % 2 == 0;
    rect(8, 58, 304, 2, 8); rect(8, 146, 304, 2, 8);
    if (on) { rect(8, 72, 304, 62, 15); text(b, x, 85, 5, -1); }
    else text(b, x, 85, 5, 15);
    if (td >= 2.2f) {
      float e = se(td, 2.2f, 2.7f);
      squash((int)lroundf(H * (1 - e)));
      if (e > 0.6f) rect(0, 119, W, 3, 15);
    }
    return false;
  }
  if (td < 3.1f) {
    float e = se(td, 2.7f, 3.1f);
    rect(lerpf(0, ELX - EW / 2, e), lerpf(119, 116, e), lerpf(160, EW, e), lerpf(3, 7, e), 15);
    rect(lerpf(160, ERX - EW / 2, e), lerpf(119, 116, e), lerpf(160, EW, e), lerpf(3, 7, e), 15);
    return false;
  }
  eyes(lerpf(0.06f, 1, se(td, 3.1f, 3.6f)), 0, 0);
  return td >= 3.8f;
}
}  // namespace wake

// ---------- sleep trace: eyes close, the line becomes a snoring oscilloscope trace ----------
namespace snooze {
static const float Y0 = 140;
static float D = 11.8f;  // end of the act; the director moves it to keep the eyes asleep

static void closed(float e) {
  float h = fmaxf(6, EH * lerpf(1, 0.06f, e)), cy = lerpf(ECY, Y0, e);
  eye(ELX, cy, EW, h, 15); eye(ERX, cy, EW, h, 15);
}

static void join(float e) {
  rect(lerpf(ELX - EW / 2, 0, e), Y0 - 3.5f + 2 * e, lerpf(EW, 160, e), lerpf(7, 3, e), lerpf(15, 13, e));
  rect(lerpf(ERX - EW / 2, 160, e), Y0 - 3.5f + 2 * e, lerpf(EW, 160, e), lerpf(7, 3, e), lerpf(15, 13, e));
}

static void init() { D = 11.8f; }

static bool draw(float t, float dt) {
  (void)dt;
  float gk = se(t, 1, 1.8f) * (1 - se(t, D - 1.8f, D - 1));
  if (gk > 0.05f) {
    for (int gx = 0; gx <= W; gx += 40) for (int gy = 20; gy < H; gy += 8) rect(gx == W ? W - 2 : gx, gy, 2, 2, 3 * gk);
    for (int gy = 20; gy < H; gy += 40) for (int gx = 0; gx < W; gx += 8) rect(gx, gy, 2, 2, 3 * gk);
  }
  if (t < 1) { closed(se(t, 0, 1)); return false; }
  if (t < 1.8f) { join(se(t, 1, 1.8f)); return false; }
  if (t < D - 1.8f) {
    float tt = t - 1.8f, sn = fmaxf(0, sinf(tt * TAU_F / 4 - 0.5f));
    float env = sn * sn * se(t, 1.8f, 2.6f) * (1 - se(t, D - 2.6f, D - 1.8f));
    for (int x = 0; x < W; x += 2) rect(x, Y0 - 1 - env * 24 * sinf(x / 11.0f - tt * 9) * sinf(PI_F * x / W), 2, 3, 13);
    float zk = se(t, 2.2f, 3) * (1 - se(t, D - 3, D - 2.2f));
    for (int i = 0; i < 3; i++) {
      float p = fmodf(tt / 3.2f + i / 3.0f, 1.0f);
      chr('Z', (int)lroundf(204 + p * 72), (int)lroundf(98 - p * 70), p < 0.5f ? 3 : 4, 15 * sinf(PI_F * p) * zk);
    }
    return false;
  }
  if (t < D - 1) { join(1 - se(t, D - 1.8f, D - 1)); return false; }
  closed(1 - se(t, D - 1, D - 0.2f));
  return t >= D;
}
}  // namespace snooze

// ---------- glitch that builds up, crashes to SYSTEM FAULT and reboots on screen ----------
namespace glitch {
static const float DUR = 15.3f;
struct Band { int y, h, dx, nn; float nz[9][4]; };
struct Cell { uint8_t x, y, ch; float l; };
static Band b[7];
static Cell g[46], g2[110];
static int nb, ng;
static float nt, gt;

static void mk(Band &d, int lv) {
  d.y = (int)(frand() * H);
  d.h = (int)(lv == 1 ? 4 + frand() * 8 : 6 + frand() * 26);
  d.dx = (int)((frand() < 0.5f ? -1 : 1) * (0.4f + 0.6f * frand()) * (lv == 1 ? 12 : lv == 2 ? 24 : 52));
  d.nn = lv == 1 ? 0 : lv == 2 ? 3 : 9;
  for (int i = 0; i < d.nn; i++) { d.nz[i][0] = frand() * W; d.nz[i][1] = frand(); d.nz[i][2] = 2 + frand() * 12; d.nz[i][3] = frand() * 11; }
}

static void bands() {
  for (int i = 0; i < nb; i++) {
    shiftBand(b[i].y, b[i].h, b[i].dx);
    for (int k = 0; k < b[i].nn; k++) rect(b[i].nz[k][0], b[i].y + b[i].nz[k][1] * b[i].h, b[i].nz[k][2], 2, b[i].nz[k][3]);
  }
}

static void crash(float t) {
  for (int i = 0; i < 110; i++) chr(g2[i].ch, g2[i].x * 16 + 3, g2[i].y * 16 + 1, 2, g2[i].l);
  rect(0, 62, W, 138, 0);
  bool on = ((int)((t - 8) * 3)) % 2 == 0;
  if (on) rect(10, 70, 300, 48, 15);
  text("SYSTEM FAULT", 18, 80, 4, on ? -1 : 15);
  text("SIGNAL LOST", 62, 134, 3, 11);
  if (t > 8.4f) {
    char s[12] = "REBOOT";
    int n = (int)clf((float)(int)((t - 8.4f) * 4), 0, 3);
    for (int i = 0; i < n; i++) s[6 + i] = '.';
    s[6 + n] = 0;
    text(s, 62, 168, 3, 11);
  }
}

// The reboot screen; f fades it out at the end
static void reboot(float t, float f) {
  static const char S0[] = "WN-13 REBOOT", S2[] = "SELF TEST";
  const float cps = 26;
  char tmp[24];
  int cx = 12, cy = 14, n = (int)((t - 11) * cps);
  if (n > 12) n = 12;
  if (n < 0) n = 0;
  memcpy(tmp, S0, (size_t)n); tmp[n] = 0;
  text(tmp, 12, 14, 3, 15 * f);
  cx = 12 + n * 18;
  if (t >= 11.6f) {
    int v = (int)((t - 11.6f) / 0.9f * 20) * 16;
    if (v > 320) v = 320;
    snprintf(tmp, sizeof tmp, "MEM %03dK", v);
    text(tmp, 12, 46, 3, 11 * f);
    cx = 12 + 8 * 18; cy = 46;
    if (t >= 12.6f) text("OK", 12 + 10 * 18, 46, 3, 15 * f);
  }
  if (t >= 12.7f) {
    n = (int)((t - 12.7f) * cps);
    if (n > 9) n = 9;
    memcpy(tmp, S2, (size_t)n); tmp[n] = 0;
    text(tmp, 12, 78, 3, 11 * f);
    cx = 12 + n * 18; cy = 78;
  }
  if (t >= 13.05f) {
    int k = (int)clf((float)(int)((t - 13.05f) / 0.75f * 12), 0, 12);
    for (int i = 0; i < 12; i++) rect(12 + i * 24, 110, 20, 20, (i < k ? 15 : 3) * f);
    cx = -40;
    if (k >= 12) text("OK", 12 + 10 * 18, 78, 3, 15 * f);
  }
  if (f >= 1 && cx > 0 && ((int)(t * 3)) % 2 == 0) rect(cx, cy, 15, 21, 15);
}

static void init() {
  sim.reset();
  nb = ng = 0; nt = gt = 0;
  for (int i = 0; i < 110; i++) { g2[i].x = (uint8_t)(frand() * 20); g2[i].y = (uint8_t)(frand() * 15); g2[i].ch = rain::rg(); g2[i].l = 2 + frand() * 5; }
}

static bool draw(float t, float dt) {
  if (t < 8) {
    int lv = t < 1 ? 0 : t < 3 ? 1 : t < 5.5f ? 2 : 3;
    float open = sim.step(dt, t < 0.3f);
    float sx = lv == 3 ? (frand() * 2 - 1) * 3 : 0, sy = lv == 3 ? (frand() * 2 - 1) * 2 : 0;
    float dim = (lv >= 2 && frand() < (lv == 3 ? 0.3f : 0.1f)) ? 9 : 15, h = fmaxf(6, EH * open * (lv == 3 ? 1.08f : 1));
    eye(ELX + sim.gx + sx, ECY + sim.gy + sy, EW, h, dim);
    eye(ERX + sim.gx + sx, ECY + sim.gy + sy, EW, h, dim);
    if (lv == 3) {
      gt -= dt;
      if (gt <= 0) {
        gt = 0.09f;
        ng = (int)((t - 5.5f) / 2.5f * 46);
        if (ng > 46) ng = 46;
        for (int i = 0; i < ng; i++) { g[i].x = (uint8_t)(frand() * 20); g[i].y = (uint8_t)(frand() * 15); g[i].ch = rain::rg(); g[i].l = 4 + frand() * 10; }
      }
      for (int i = 0; i < ng; i++) { rect(g[i].x * 16, g[i].y * 16, 16, 16, 0); chr(g[i].ch, g[i].x * 16 + 3, g[i].y * 16 + 1, 2, g[i].l); }
      int off = ((int)lroundf((t - 5.5f) * (t - 5.5f) * 38)) % H;
      if (off) { roll(off); rect(0, off - 3, W, 3, 6); }
    }
    if (lv > 0) {
      nt -= dt;
      if (nt <= 0) {
        if (lv == 1) {
          if (nb) { nb = 0; nt = 0.3f + frand() * 0.45f; }
          else { mk(b[0], 1); nb = 1; nt = 0.1f; }
        } else {
          nt = 0.07f;
          nb = lv == 2 ? 2 + (int)(frand() * 3) : 7;
          for (int i = 0; i < nb; i++) mk(b[i], lv);
        }
      }
      bands();
    }
    if (lv == 3) { float by = fmodf((t - 5.5f) * 250, (float)H); for (int y = 0; y < 22; y += 2) rect(0, by + y, W, 1, 5); }
    return false;
  }
  if (t < 9.6f) {
    crash(t);
    nt -= dt;
    if (nt <= 0) { nt = 0.12f; if (frand() < 0.4f) { mk(b[0], 2); nb = 1; } else nb = 0; }
    bands();
    return false;
  }
  if (t < 9.9f) { crash(9.0f); squash((int)lroundf(H * (1 - se(t, 9.6f, 9.9f)))); return false; }
  if (t < 10.1f) { float e = se(t, 9.9f, 10.1f); rect(157 * e, 119, 320 - 314 * e, 3, 15); return false; }
  if (t < 10.7f) { circ(160, 120, 2.5f, 15 * (1 - se(t, 10.1f, 10.35f))); return false; }
  if (t < 10.85f) { float e = se(t, 10.7f, 10.85f); rect(160 - 160 * e, 119, 320 * e, 3, 15); return false; }
  if (t < 11) { float e = se(t, 10.85f, 11), h = lerpf(3, H, e); rect(0, 120 - h / 2, W, h, lerpf(10, 0, e)); return false; }
  if (t < 14.3f) {
    float f = 1 - se(t, 13.95f, 14.25f);
    reboot(fminf(t, 13.9f), f);
    if (t > 14) closedEyes(15 * se(t, 14, 14.3f));
    return false;
  }
  float o = lerpf(0.06f, 1, se(t, 14.3f, 14.7f));
  if (fabsf(t - 14.82f) < 0.08f) o = fabsf(t - 14.82f) / 0.08f;
  if (fabsf(t - 15.02f) < 0.08f) o = fabsf(t - 15.02f) / 0.08f;
  eyes(o, 0, 0);
  return t >= DUR;
}
}  // namespace glitch

// ---------- director ----------
struct Act { const char *name; void (*init)(); bool (*draw)(float t, float dt); };
enum { A_PONG, A_MANGA, A_GLITCH, A_BRICKS, A_RAIN, A_GLYPH, A_WAKE, A_SNOOZE, A_MOODS, NACT };
static const Act ACTS[NACT] = {
    {"paddle duel", pong::init, pong::draw},       {"manga moods", manga::init, manga::draw},   {"glitch to reboot", glitch::init, glitch::draw},
    {"brick breaker", bricks::init, bricks::draw}, {"code rain", rain::init, rain::draw},       {"characters", glyph::init, glyph::draw},
    {"wake screen", wake::init, wake::draw},       {"sleep trace", snooze::init, snooze::draw}, {"basic moods", moods::init, moods::draw},
};
// Modes: PET is the desk companion the firmware uses (a random animation at random gaps,
// falls asleep when told). TOUR plays every animation in order, EYES shows idle eyes only,
// and 0..NACT-1 loops one animation; those three are handy when working on an animation.
static const int MODE_TOUR = -1, MODE_EYES = -2, MODE_PET = -3;

static int mode = MODE_TOUR, cur = -1, nextIdx = 0, lastAct = -1;
static bool inAct = false;
static float tp = 0, idleDur = 3;
static float gapMin = 5, gapMax = 5;  // seconds of idle eyes between animations
static int zz = 0;                    // 0 awake, 1 asleep, 2 waking up
static float zt = 0;

static void startAct(int i) {
  manga::shortRun = mode == MODE_PET;
  zz = 0; cur = i; lastAct = i; inAct = true; tp = 0;
  ACTS[i].init();
  onAct(ACTS[i].name);
}

static void toIdle() {
  inAct = false; tp = 0; cur = -1;
  sim.reset();
  idleDur = gapMin + frand() * (gapMax - gapMin);
}

static void begin() { zz = 0; sim.reset(); toIdle(); idleDur = 2; }

// Start animation i now. fromClosed: the eyes are shut (asleep), so skip the part where they close.
static void play(int i, bool fromClosed = false) {
  startAct(i);
  if (fromClosed) tp = 0.25f;
}

// Skip to the next animation now (in order), or switch to looping the next one
static void next() {
  if (mode >= 0) mode = (mode + 1) % NACT;
  if (mode == MODE_EYES) mode = MODE_TOUR;
  int i = mode >= 0 ? mode : nextIdx;
  if (mode < 0) nextIdx = (nextIdx + 1) % NACT;
  startAct(i);
}

static void setMode(int m) {
  mode = m;
  if (m >= 0 && m < NACT) startAct(m);
  else { zz = 0; toIdle(); idleDur = 1.5f; }
}

static bool asleep() { return zz == 1; }

// Asleep: eyes close and the snoring trace runs until woken. Waking takes about 3 s.
static void setAsleep(bool a) {
  if (a && zz != 1) {
    inAct = false; cur = -1; zz = 1; zt = 0;
    snooze::D = 1e6f;
    onAct("asleep");
  } else if (!a && zz == 1) {
    zz = 2;
    snooze::D = fmaxf(zt, 2.6f) + 3;
  }
}

static int pick() {
  static const int POOL[] = {A_PONG, A_MANGA, A_GLITCH, A_BRICKS, A_RAIN, A_GLYPH, A_MOODS};
  int i;
  do { i = POOL[(int)(frand() * 7)]; } while (i == lastAct);
  return i;
}

// Draw one frame into fb::buf. The caller clears the buffer first.
static void frame(float dt) {
  if (zz) {
    bool done = snooze::draw(zt, dt);
    zt += dt;
    if (zz == 1 && zt > 1601.8f) zt -= 1600;  // keep the float small; 1600 s is a whole number of snore and Z cycles
    if (zz == 2 && done) { zz = 0; toIdle(); }
    return;
  }
  if (!inAct) {
    bool settle = mode != MODE_EYES && tp > idleDur - 0.5f;
    eyes(sim.step(dt, settle), sim.gx, sim.gy);
    tp += dt;
    if (mode != MODE_EYES && tp >= idleDur && sim.bt < 0) {
      if (mode == MODE_TOUR) { int i = nextIdx; nextIdx = (nextIdx + 1) % NACT; startAct(i); }
      else if (mode == MODE_PET) startAct(pick());
      else startAct(mode);
    }
    return;
  }
  bool done = ACTS[cur].draw(tp, dt);
  tp += dt;
  if (done) toIdle();
}

}  // namespace anim
