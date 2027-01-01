// fb.h: 320x240 framebuffer, 4 bits per pixel (16 levels of green), with a small
// software rasteriser. It has no Arduino or TFT_eSPI dependency, so the same drawing
// code can be compiled on a PC to check frames. Include it from one .cpp file only.
#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

namespace fb {

static const int W = 320, H = 240, STRIDE = W / 2, BYTES = STRIDE * H;
static uint8_t *buf = nullptr;  // frame being drawn; high nibble = even x

// 5x7 font, ASCII 0x20..0x5F, 5 column bytes per glyph, bit 0 = top row
static const uint8_t FONT[64 * 5] = {
  0x00, 0x00, 0x00, 0x00, 0x00,  //  
  0x00, 0x00, 0x5F, 0x00, 0x00,  // !
  0x00, 0x07, 0x00, 0x07, 0x00,  // "
  0x14, 0x7F, 0x14, 0x7F, 0x14,  // #
  0x24, 0x2A, 0x7F, 0x2A, 0x12,  // $
  0x23, 0x13, 0x08, 0x64, 0x62,  // %
  0x36, 0x49, 0x56, 0x20, 0x50,  // &
  0x00, 0x08, 0x07, 0x03, 0x00,  // '
  0x00, 0x1C, 0x22, 0x41, 0x00,  // (
  0x00, 0x41, 0x22, 0x1C, 0x00,  // )
  0x2A, 0x1C, 0x7F, 0x1C, 0x2A,  // *
  0x08, 0x08, 0x3E, 0x08, 0x08,  // +
  0x00, 0x80, 0x70, 0x30, 0x00,  // ,
  0x08, 0x08, 0x08, 0x08, 0x08,  // -
  0x00, 0x00, 0x60, 0x60, 0x00,  // .
  0x20, 0x10, 0x08, 0x04, 0x02,  // /
  0x3E, 0x51, 0x49, 0x45, 0x3E,  // 0
  0x00, 0x42, 0x7F, 0x40, 0x00,  // 1
  0x72, 0x49, 0x49, 0x49, 0x46,  // 2
  0x21, 0x41, 0x49, 0x4D, 0x33,  // 3
  0x18, 0x14, 0x12, 0x7F, 0x10,  // 4
  0x27, 0x45, 0x45, 0x45, 0x39,  // 5
  0x3C, 0x4A, 0x49, 0x49, 0x31,  // 6
  0x41, 0x21, 0x11, 0x09, 0x07,  // 7
  0x36, 0x49, 0x49, 0x49, 0x36,  // 8
  0x46, 0x49, 0x49, 0x29, 0x1E,  // 9
  0x00, 0x00, 0x14, 0x00, 0x00,  // :
  0x00, 0x40, 0x34, 0x00, 0x00,  // ;
  0x00, 0x08, 0x14, 0x22, 0x41,  // <
  0x14, 0x14, 0x14, 0x14, 0x14,  // =
  0x00, 0x41, 0x22, 0x14, 0x08,  // >
  0x02, 0x01, 0x59, 0x09, 0x06,  // ?
  0x3E, 0x41, 0x5D, 0x59, 0x4E,  // @
  0x7C, 0x12, 0x11, 0x12, 0x7C,  // A
  0x7F, 0x49, 0x49, 0x49, 0x36,  // B
  0x3E, 0x41, 0x41, 0x41, 0x22,  // C
  0x7F, 0x41, 0x41, 0x41, 0x3E,  // D
  0x7F, 0x49, 0x49, 0x49, 0x41,  // E
  0x7F, 0x09, 0x09, 0x09, 0x01,  // F
  0x3E, 0x41, 0x41, 0x51, 0x73,  // G
  0x7F, 0x08, 0x08, 0x08, 0x7F,  // H
  0x00, 0x41, 0x7F, 0x41, 0x00,  // I
  0x20, 0x40, 0x41, 0x3F, 0x01,  // J
  0x7F, 0x08, 0x14, 0x22, 0x41,  // K
  0x7F, 0x40, 0x40, 0x40, 0x40,  // L
  0x7F, 0x02, 0x1C, 0x02, 0x7F,  // M
  0x7F, 0x04, 0x08, 0x10, 0x7F,  // N
  0x3E, 0x41, 0x41, 0x41, 0x3E,  // O
  0x7F, 0x09, 0x09, 0x09, 0x06,  // P
  0x3E, 0x41, 0x51, 0x21, 0x5E,  // Q
  0x7F, 0x09, 0x19, 0x29, 0x46,  // R
  0x26, 0x49, 0x49, 0x49, 0x32,  // S
  0x03, 0x01, 0x7F, 0x01, 0x03,  // T
  0x3F, 0x40, 0x40, 0x40, 0x3F,  // U
  0x1F, 0x20, 0x40, 0x20, 0x1F,  // V
  0x3F, 0x40, 0x38, 0x40, 0x3F,  // W
  0x63, 0x14, 0x08, 0x14, 0x63,  // X
  0x03, 0x04, 0x78, 0x04, 0x03,  // Y
  0x61, 0x59, 0x49, 0x4D, 0x43,  // Z
  0x00, 0x7F, 0x41, 0x41, 0x41,  // [
  0x02, 0x04, 0x08, 0x10, 0x20,  // backslash
  0x00, 0x41, 0x41, 0x41, 0x7F,  // ]
  0x04, 0x02, 0x01, 0x02, 0x04,  // ^
  0x40, 0x40, 0x40, 0x40, 0x40,  // _
};

static bool begin() {
  buf = (uint8_t *)malloc(BYTES);
  if (!buf) return false;
  memset(buf, 0, BYTES);
  return true;
}

static inline uint8_t lv(float l) {
  int i = (int)lroundf(l);
  return (uint8_t)(i < 0 ? 0 : i > 15 ? 15 : i);
}

static void clear() { memset(buf, 0, BYTES); }

// Horizontal run x0..x1 inclusive. Everything else is built from this.
static void hspan(int x0, int x1, int y, uint8_t c) {
  if (y < 0 || y >= H) return;
  if (x0 < 0) x0 = 0;
  if (x1 >= W) x1 = W - 1;
  if (x0 > x1) return;
  uint8_t *row = buf + y * STRIDE;
  if (x0 & 1) { row[x0 >> 1] = (uint8_t)((row[x0 >> 1] & 0xF0) | c); x0++; }
  if (x0 > x1) return;
  if (!(x1 & 1)) { row[x1 >> 1] = (uint8_t)((row[x1 >> 1] & 0x0F) | (c << 4)); x1--; }
  if (x0 <= x1) memset(row + (x0 >> 1), c * 0x11, (size_t)((x1 - x0 + 1) >> 1));
}

static void rect(float x, float y, float w, float h, float l) {
  int X = (int)lroundf(x), Y = (int)lroundf(y), Wd = (int)lroundf(w), Hh = (int)lroundf(h);
  if (Wd <= 0 || Hh <= 0) return;
  uint8_t c = lv(l);
  for (int j = 0; j < Hh; j++) hspan(X, X + Wd - 1, Y + j, c);
}

// Rounded rectangle, corner radius r
static void rr(float x, float y, float w, float h, float r, float l) {
  if (w <= 0 || h <= 0) return;
  if (r > w / 2) r = w / 2;
  if (r > h / 2) r = h / 2;
  if (r < 0) r = 0;
  uint8_t c = lv(l);
  int y0 = (int)ceilf(y - 0.5f), y1 = (int)floorf(y + h - 0.5f);
  for (int yy = y0; yy <= y1; yy++) {
    float cy = yy + 0.5f, dy = 0, in = 0;
    if (cy < y + r) dy = y + r - cy;
    else if (cy > y + h - r) dy = cy - (y + h - r);
    if (dy > 0) { float d = r * r - dy * dy; in = r - (d > 0 ? sqrtf(d) : 0); }
    hspan((int)ceilf(x + in - 0.5f), (int)floorf(x + w - in - 0.5f), yy, c);
  }
}

static void ell(float cx, float cy, float rx, float ry, float l) {
  if (rx <= 0 || ry <= 0) return;
  uint8_t c = lv(l);
  int y0 = (int)ceilf(cy - ry - 0.5f), y1 = (int)floorf(cy + ry - 0.5f);
  for (int yy = y0; yy <= y1; yy++) {
    float d = (yy + 0.5f - cy) / ry, q = 1 - d * d;
    if (q <= 0) continue;
    float dx = rx * sqrtf(q);
    hspan((int)ceilf(cx - dx - 0.5f), (int)floorf(cx + dx - 0.5f), yy, c);
  }
}

static void circ(float cx, float cy, float r, float l) { ell(cx, cy, r, r, l); }

// Convex polygon, p = x0,y0,x1,y1,... (n points)
static void poly(const float *p, int n, float l) {
  uint8_t c = lv(l);
  float ymin = p[1], ymax = p[1];
  for (int i = 1; i < n; i++) { if (p[i * 2 + 1] < ymin) ymin = p[i * 2 + 1]; if (p[i * 2 + 1] > ymax) ymax = p[i * 2 + 1]; }
  int y0 = (int)ceilf(ymin - 0.5f), y1 = (int)floorf(ymax - 0.5f);
  if (y0 < 0) y0 = 0;
  if (y1 >= H) y1 = H - 1;
  for (int yy = y0; yy <= y1; yy++) {
    float cy = yy + 0.5f, xa = 1e9f, xb = -1e9f;
    for (int i = 0; i < n; i++) {
      int j = (i + 1) % n;
      float ax = p[i * 2], ay = p[i * 2 + 1], bx = p[j * 2], by = p[j * 2 + 1];
      if ((ay <= cy && by > cy) || (by <= cy && ay > cy)) {
        float x = ax + (cy - ay) * (bx - ax) / (by - ay);
        if (x < xa) xa = x;
        if (x > xb) xb = x;
      }
    }
    if (xb >= xa) hspan((int)ceilf(xa - 0.5f), (int)floorf(xb - 0.5f), yy, c);
  }
}

static void tri(float x0, float y0, float x1, float y1, float x2, float y2, float l) {
  float p[6] = {x0, y0, x1, y1, x2, y2};
  poly(p, 3, l);
}

// Thick line with round ends
static void tline(float x0, float y0, float x1, float y1, float w, float l) {
  uint8_t c = lv(l);
  float r = w * 0.5f, dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy, r2 = r * r;
  int ya = (int)floorf(fminf(y0, y1) - r), yb = (int)ceilf(fmaxf(y0, y1) + r);
  int xa = (int)floorf(fminf(x0, x1) - r), xb = (int)ceilf(fmaxf(x0, x1) + r);
  if (ya < 0) ya = 0;
  if (yb >= H) yb = H - 1;
  if (xa < 0) xa = 0;
  if (xb >= W) xb = W - 1;
  for (int y = ya; y <= yb; y++) {
    float py = y + 0.5f - y0;
    int s = -1, e = -1;
    for (int x = xa; x <= xb; x++) {
      float px = x + 0.5f - x0, t = len2 > 0 ? (px * dx + py * dy) / len2 : 0;
      t = t < 0 ? 0 : t > 1 ? 1 : t;
      float ex = px - t * dx, ey = py - t * dy;
      if (ex * ex + ey * ey <= r2) { if (s < 0) s = x; e = x; }
      else if (s >= 0) break;
    }
    if (s >= 0) hspan(s, e, y, c);
  }
}

// Thick arc with round ends, angles in radians (0 = right, clockwise on screen)
static void tarc(float cx, float cy, float r, float a0, float a1, float w, float l) {
  if (r <= 0) return;
  int n = (int)ceilf(fabsf(a1 - a0) * r / 5.0f);
  if (n < 2) n = 2;
  float px = cx + r * cosf(a0), py = cy + r * sinf(a0);
  for (int i = 1; i <= n; i++) {
    float a = a0 + (a1 - a0) * i / n, x = cx + r * cosf(a), y = cy + r * sinf(a);
    tline(px, py, x, y, w, l);
    px = x; py = y;
  }
}

// Star with n points: outer radius ro, inner radius ri
static void star(float x, float y, float ro, float ri, int n, float rot, float l) {
  if (ro <= 0.5f) return;
  const float PI_F = 3.14159265f;
  float px = 0, py = 0;
  for (int i = 0; i <= n * 2; i++) {
    float r = (i % 2) ? ri : ro, a = rot + i * PI_F / n - PI_F / 2;
    float vx = x + r * cosf(a), vy = y + r * sinf(a);
    if (i) tri(x, y, px, py, vx, vy, l);
    px = vx; py = vy;
  }
}

static void heart(float x, float y, float s, float l) {
  if (s <= 0 || l < 0.5f) return;
  circ(x - s * 0.5f, y - s * 0.3f, s * 0.56f, l);
  circ(x + s * 0.5f, y - s * 0.3f, s * 0.56f, l);
  float p[8] = {x - s * 1.0f, y - s * 0.06f, x, y - s * 0.3f, x + s * 1.0f, y - s * 0.06f, x, y + s * 0.95f};
  tri(p[0], p[1], p[4], p[5], p[6], p[7], l);
  tri(p[0], p[1], p[2], p[3], p[4], p[5], l);
}

static void chr(int code, int x, int y, int s, float l) {
  int i = code - 32;
  if (i < 0 || i > 63) return;
  if (l >= 0 && l < 0.5f) return;  // faded out. Pass a negative level to draw in black (text on a bright bar)
  uint8_t c = lv(l);
  for (int col = 0; col < 5; col++) {
    uint8_t b = FONT[i * 5 + col];
    for (int r = 0; r < 7; r++)
      if ((b >> r) & 1)
        for (int j = 0; j < s; j++) hspan(x + col * s, x + col * s + s - 1, y + r * s + j, c);
  }
}

static void text(const char *str, int x, int y, int s, float l) {
  for (int i = 0; str[i]; i++) chr(str[i], x + i * 6 * s, y, s, l);
}

// ---- whole-frame operations for the glitch effects ----
// All of them work in place: with Wi-Fi and BLE running there is no heap for a second buffer.

// Move rows y..y+h-1 sideways by dx pixels (dx is made even); the gap is left black
static void shiftBand(int y, int h, int dx) {
  int db = dx / 2;
  if (db == 0) return;
  if (db > STRIDE) db = STRIDE;
  if (db < -STRIDE) db = -STRIDE;
  for (int r = y; r < y + h; r++) {
    if (r < 0 || r >= H) continue;
    uint8_t *d = buf + r * STRIDE;
    if (db > 0) { memmove(d + db, d, (size_t)(STRIDE - db)); memset(d, 0, (size_t)db); }
    else { memmove(d, d - db, (size_t)(STRIDE + db)); memset(d + STRIDE + db, 0, (size_t)(-db)); }
  }
}

static void reverseRows(int a, int b) {
  uint8_t t[STRIDE];
  for (; a < b; a++, b--) {
    memcpy(t, buf + a * STRIDE, STRIDE);
    memcpy(buf + a * STRIDE, buf + b * STRIDE, STRIDE);
    memcpy(buf + b * STRIDE, t, STRIDE);
  }
}

// Roll the picture down by off rows with wrap-around
static void roll(int off) {
  off %= H;
  if (off <= 0) return;
  reverseRows(0, H - 1);
  reverseRows(0, off - 1);
  reverseRows(off, H - 1);
}

// Squeeze the picture to h rows around the middle. The upper half is copied bottom-up and
// the lower half top-down, so no row is overwritten before it has been read.
static void squash(int h) {
  if (h < 3) h = 3;
  if (h >= H) return;
  int top = (H - h) / 2;
  for (int j = h / 2 - 1; j >= 0; j--) { int sr = j * H / h, dr = top + j; if (sr != dr) memcpy(buf + dr * STRIDE, buf + sr * STRIDE, STRIDE); }
  for (int j = h / 2; j < h; j++) { int sr = j * H / h, dr = top + j; if (sr != dr) memcpy(buf + dr * STRIDE, buf + sr * STRIDE, STRIDE); }
  memset(buf, 0, (size_t)(top * STRIDE));
  memset(buf + (top + h) * STRIDE, 0, (size_t)((H - top - h) * STRIDE));
}

}  // namespace fb
