// The folded paper: the Miura, pleat and hypar math from the fold pattern generator, drawn as flat shaded facets.
// Every screen draws its own piece of one big sheet from the same few numbers, so the pieces line up.
// ORANGE PHONE EDIT
#pragma once
#include <math.h>
#include <stdint.h>
#include <string.h>

#define PW 172
#define PH 320
#define NROW 400
#define MIDROW (NROW / 2)
#define NPAT 5
static const char *const PAT_NAME[NPAT] = { "MIURA", "WAVE", "RANDOM", "PLEAT", "HYPAR" };
enum { PAT_MIURA, PAT_WAVE, PAT_RANDOM, PAT_PLEAT, PAT_HYPAR };

static const float CELL_W = 52, CELL_H = 39, ZIG = 0.5774f;   // column width, row height, tangent of the zigzag angle
static const uint8_t INKS[4][3] = { { 0x7E, 0xC8, 0xE3 }, { 0xF4, 0xA2, 0x59 }, { 0x9A, 0xD1, 0xA4 }, { 0xE8, 0xA0, 0xBF } };

struct Paper {
  float d[NROW], h[NROW], a[NROW];      // flat sheet: sideways step, height and slant length of each row
  float X[NROW + 1], Y[NROW + 1];       // folded sheet: where each row line starts
  float c = 1, s = 0, tmax = 1;
  int pattern = -1;
  float fold = -1;
  uint16_t *fb = nullptr;
};
static Paper P;
static float hyparRing = 13;            // ring width, set from the size of the wall

static float rnd01(uint32_t seed, uint32_t idx) {
  uint32_t a = seed ^ ((idx + 1) * 0x9E3779B1u), t = 0;
  for (int k = 0; k < 2; k++) {
    a += 0x6D2B79F5u;
    t = (a ^ a >> 15) * (1 | a);
    t = (t + (t ^ t >> 7) * (61 | t)) ^ t;
    t ^= t >> 14;
  }
  return t / 4294967296.0f;
}

static void paperRows(int pattern) {
  float y = 0, sw[NROW + 1], base = pattern == PAT_PLEAT ? 0 : CELL_H * ZIG;
  for (int i = 0; i <= NROW; i++) {
    float v0 = 0, v1 = 0;
    if (pattern == PAT_WAVE) { v0 = sinf(6.2832f * y / 520); v1 = sinf(6.2832f * y / 520 + 1.3f); }
    if (pattern == PAT_RANDOM) { v0 = rnd01(1, i * 2) * 2 - 1; v1 = rnd01(1, i * 2 + 1) * 2 - 1; }
    float hi = pattern == PAT_PLEAT ? CELL_H * 3 : CELL_H * (1 + 0.3f * v0);
    sw[i] = (i & 1) ? base * (1 + 0.5f * v1) : 0;
    if (i < NROW) P.h[i] = hi;
    y += hi;
  }
  P.tmax = 1.5707963f;
  for (int i = 0; i < NROW; i++) {
    P.d[i] = sw[i + 1] - sw[i];
    P.a[i] = sqrtf(P.d[i] * P.d[i] + P.h[i] * P.h[i]);
    float t = acosf(fabsf(P.d[i]) / P.a[i]);
    if (t < P.tmax) P.tmax = t;
  }
}

static void paperFold(int pattern, float fold) {
  if (pattern == P.pattern && fold == P.fold) return;
  if (pattern != P.pattern && pattern != PAT_HYPAR) paperRows(pattern);
  P.pattern = pattern; P.fold = fold;
  if (pattern == PAT_HYPAR) return;
  float t = fold * P.tmax * 0.985f;
  P.c = cosf(t); P.s = sinf(t);
  P.X[0] = P.Y[0] = 0;
  for (int i = 0; i < NROW; i++) {
    float p = P.d[i] / P.c, q2 = P.a[i] * P.a[i] - p * p;
    P.X[i + 1] = P.X[i] + p;
    P.Y[i + 1] = P.Y[i] + sqrtf(q2 > 0 ? q2 : 0);
  }
  float y0 = P.Y[MIDROW];
  for (int i = 0; i <= NROW; i++) P.Y[i] -= y0;
}

// ---------- filling, corners in 1/256 pixel ----------
static int16_t eL[PH], eR[PH];
static inline int ceilQ(int32_t v) { return (v + 127) >> 8; }   // first pixel whose middle is at or past v
static void fillFacet(const int32_t *x, const int32_t *y, int n, uint16_t col) {
  int32_t mn = y[0], mx = y[0], xn = x[0], xx = x[0];
  for (int i = 1; i < n; i++) { if (y[i] < mn) mn = y[i]; if (y[i] > mx) mx = y[i]; if (x[i] < xn) xn = x[i]; if (x[i] > xx) xx = x[i]; }
  if (xx <= 0 || xn >= PW * 256) return;
  int ya = ceilQ(mn), yb = ceilQ(mx);
  if (ya < 0) ya = 0;
  if (yb > PH) yb = PH;
  if (ya >= yb) return;
  for (int j = ya; j < yb; j++) { eL[j] = PW; eR[j] = 0; }
  for (int i = 0; i < n; i++) {
    int k = i + 1 < n ? i + 1 : 0, a = i;
    if (y[a] == y[k]) continue;
    if (y[a] > y[k]) { a = k; k = i; }
    int j0 = ceilQ(y[a]), j1 = ceilQ(y[k]);
    if (j0 < 0) j0 = 0;
    if (j1 > PH) j1 = PH;
    if (j0 >= j1) continue;
    int32_t slope = (int32_t)(((int64_t)(x[k] - x[a]) << 12) / (y[k] - y[a]));   // 1/4096 pixel for each pixel down
    int64_t at = ((int64_t)x[a] << 4) + (((int64_t)slope * (j0 * 256 + 128 - y[a])) >> 8);
    for (int j = j0; j < j1; j++, at += slope) {
      int p = (int)((at + 2047) >> 12);
      if (p < 0) p = 0; else if (p > PW) p = PW;
      if (p < eL[j]) eL[j] = p;
      if (p > eR[j]) eR[j] = p;
    }
  }
  uint16_t *row = P.fb + ya * PW;
  for (int j = ya; j < yb; j++, row += PW) for (int i = eL[j]; i < eR[j]; i++) row[i] = col;
}

// ---------- light: from the upper left, over the viewer's shoulder ----------
static uint16_t shade(int ink, const float *u, const float *v) {
  float nx = u[1] * v[2] - u[2] * v[1], ny = u[2] * v[0] - u[0] * v[2], nz = u[0] * v[1] - u[1] * v[0];
  bool back = nz < 0;
  float l = (nx * -0.42f + ny * -0.50f + nz * 0.757f) / (sqrtf(nx * nx + ny * ny + nz * nz) + 1e-6f);
  if (back) l = -l;
  l = 0.60f + 0.47f * (l > 0 ? l : 0);
  float r = back ? 244 : INKS[ink][0], g = back ? 244 : INKS[ink][1], b = back ? 240 : INKS[ink][2];
  int R = r * l, G = g * l, B = b * l;
  if (R > 255) R = 255;
  if (G > 255) G = 255;
  if (B > 255) B = 255;
  return ((R & 0xF8) << 8) | ((G & 0xFC) << 3) | (B >> 3);
}
static inline int32_t q8(float v) { return (int32_t)lroundf(v * 256); }

// ox, oy: where the middle of the wall sits, measured from this screen's top left corner
static void drawHypar(const float *M, float ox, float oy) {
  const int n = 8;
  static const int CS[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
  float V[n + 1][4][3];
  float th = P.fold * 1.3f, sp = hyparRing, ct = cosf(th), st = sinf(th);
  for (int k = 0; k <= n; k++) for (int q = 0; q < 4; q++) {
    float rr = (n - k) * sp * ct, x = CS[q][0] * rr, y = CS[q][1] * rr, z = (k & 1) * sp * st - CS[q][0] * CS[q][1] * rr * 0.9f * P.fold;
    for (int r = 0; r < 3; r++) V[k][q][r] = M[r * 3] * x + M[r * 3 + 1] * y + M[r * 3 + 2] * z;
  }
  struct Tri { float z; uint8_t k, q, half; } T[n * 8];
  int nt = 0;
  for (int k = 0; k < n; k++) for (int q = 0; q < 4; q++) for (int hf = 0; hf < 2; hf++) {
    if (hf && k == n - 1) continue;
    int b = (q + 1) & 3;
    float z = hf ? V[k][q][2] + V[k + 1][b][2] + V[k + 1][q][2] : V[k][q][2] + V[k][b][2] + V[k + 1][b][2];
    int i = nt++;
    while (i > 0 && T[i - 1].z > z) { T[i] = T[i - 1]; i--; }
    T[i] = { z, (uint8_t)k, (uint8_t)q, (uint8_t)hf };
  }
  for (int i = 0; i < nt; i++) {
    int k = T[i].k, q = T[i].q, b = (q + 1) & 3;
    const float *A = V[k][q], *B = T[i].half ? V[k + 1][b] : V[k][b], *C = T[i].half ? V[k + 1][q] : V[k + 1][b];
    float u[3], v[3];
    int32_t x[3] = { q8(A[0] + ox), q8(B[0] + ox), q8(C[0] + ox) }, y[3] = { q8(A[1] + oy), q8(B[1] + oy), q8(C[1] + oy) };
    for (int r = 0; r < 3; r++) { u[r] = B[r] - A[r]; v[r] = C[r] - A[r]; }
    fillFacet(x, y, 3, shade((k & 1) + 2 * (q & 1), u, v));
  }
}

static void drawPaper(const float *M, float ox, float oy) {
  if (P.pattern == PAT_HYPAR) { drawHypar(M, ox, oy); return; }
  // one column step, and the lift between a valley line and the ridge next to it
  float w = CELL_W * P.c, lift = CELL_W * P.s;
  float bx = M[0] * w, by = M[3] * w, zx = M[2] * lift, zy = M[5] * lift;
  int32_t bx8 = q8(bx), by8 = q8(by), zx8 = q8(zx), zy8 = q8(zy);
  // which way the viewer is, in the paper's own directions: things nearer the viewer are drawn last
  float dx = M[1] * M[5] - M[2] * M[4], dy = M[2] * M[3] - M[0] * M[5];
  bool rowUp = dy >= 0;
  for (int k = 0; k < NROW; k++) {
    int i = rowUp ? k : NROW - 1 - k;
    float x0 = P.X[i], y0 = P.Y[i], x1 = P.X[i + 1], y1 = P.Y[i + 1], e = x1 - x0, f = y1 - y0;
    float ax = M[0] * x0 + M[1] * y0 + ox, ay = M[3] * x0 + M[4] * y0 + oy;
    float vx = M[0] * e + M[1] * f, vy = M[3] * e + M[4] * f;
    // columns of this row that can touch the screen
    float mx = fabsf(bx) + fabsf(vx) + fabsf(zx), my = fabsf(by) + fabsf(vy) + fabsf(zy), lo = -4000, hi = 4000;
    if (fabsf(bx) > 0.01f) {
      float t0 = (-mx - ax) / bx, t1 = (PW + mx - ax) / bx;
      if (t0 > t1) { float t = t0; t0 = t1; t1 = t; }
      if (t0 > lo) lo = t0;
      if (t1 < hi) hi = t1;
    } else if (ax < -mx || ax > PW + mx) continue;
    if (fabsf(by) > 0.01f) {
      float t0 = (-my - ay) / by, t1 = (PH + my - ay) / by;
      if (t0 > t1) { float t = t0; t0 = t1; t1 = t; }
      if (t0 > lo) lo = t0;
      if (t1 < hi) hi = t1;
    } else if (ay < -my || ay > PH + my) continue;
    if (lo > hi) continue;
    int j0 = (int)floorf(lo), j1 = (int)ceilf(hi);
    uint16_t col[2];
    for (int o = 0; o < 2; o++) {
      float up = o ? -lift : lift, u[3], v[3];
      for (int r = 0; r < 3; r++) { u[r] = M[r * 3] * w + M[r * 3 + 2] * up; v[r] = M[r * 3] * e + M[r * 3 + 1] * f; }
      col[o] = shade(P.pattern == PAT_PLEAT ? o : o + 2 * (i & 1), u, v);
    }
    int32_t ax8 = q8(ax), ay8 = q8(ay), cx8 = q8(M[0] * x1 + M[1] * y1 + ox), cy8 = q8(M[3] * x1 + M[4] * y1 + oy);
    bool colUp = dx * f - dy * e >= 0;
    for (int n = j1 - j0; n >= 0; n--) {
      int j = colUp ? j1 - n : j0 + n, o = j & 1;
      int32_t lx = j * bx8 + (o ? zx8 : 0), ly = j * by8 + (o ? zy8 : 0), rx = (j + 1) * bx8 + (o ? 0 : zx8), ry = (j + 1) * by8 + (o ? 0 : zy8);
      int32_t x[4] = { ax8 + lx, ax8 + rx, cx8 + rx, cx8 + lx }, y[4] = { ay8 + ly, ay8 + ry, cy8 + ry, cy8 + ly };
      fillFacet(x, y, 4, col[o]);
    }
  }
}

// how much screen one facet covers: keeps the paper from being shrunk to dust or turned edge on
static float facetArea(const float *M, float fold, int pattern) {
  float cell = fabsf(M[0] * M[4] - M[1] * M[3]);
  if (pattern == PAT_HYPAR) return cell * 1600;   // rings can get thin, there are only a few
  float t = fold * P.tmax * 0.985f, p = CELL_H * ZIG / cosf(t), a = CELL_H * CELL_H * (1 + ZIG * ZIG);
  float q = pattern == PAT_PLEAT ? CELL_H * 3 : sqrtf(a - p * p > 0 ? a - p * p : 0);
  return cell * CELL_W * cosf(t) * q;
}
