// GREEN PHONE EDIT
// Dick Deck launcher, the part you see. Plain C++ that draws into a 172 by 320 screen buffer.
// The deck (dickdeck.ino) and the browser preview (preview/preview.cpp) both run this same file.
// It never touches hardware itself: anything outside the picture goes through the host functions below.
#pragma once
#include <stdint.h>
#include <string.h>
#include "deck_font.h"
#include "deck_jokes.h"

#define DW 172
#define DH 320
#define LAUNCHER_VERSION "9"
typedef uint16_t px;

// ---------- shared state ----------
// where: 0 /games/NAME.bin, 1 /games/<first letter>/NAME.bin, 2 /NAME.bin, 255 not on the card
struct Game { char name[32]; uint8_t where; int8_t slot; uint8_t fav; uint8_t pad; };
static Game *games = nullptr;
static int nGames = 0;
static bool cardIn = false;
static char owner[17] = "DICK";
static int brightness = 3;     // 0 to 3
static uint32_t jokeCounter = 0;
static int homeSel = 0;

// ---------- what the machine underneath provides ----------
int hostLoadBegin(int g);      // 0 failed, 1 copying from the card, 2 already on the deck
int hostLoadStep();            // 0 to 1000 while copying, 1000 when finished, below 0 on failure
const char *hostError();
void hostBoot(int g);          // starts the game, does not come back on the deck
bool hostScanStep();           // looks at the card a little at a time, true when finished
void hostScanBegin();
int hostStashBegin();          // how many games are on the deck but not on the card
int hostStashStep();           // same numbers as hostLoadStep
void hostSave();               // favorites, brightness, joke position, last game
void hostLight(int level);

// ---------- color ----------
static px *fb = nullptr;
static inline px rgb565(int r, int g, int b) { return (px)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)); }
#define INK rgb565(43, 27, 61)
#define CREAM rgb565(255, 248, 236)
#define WHITE 0xFFFF
#define PINK rgb565(226, 38, 118)
#define BUTTER rgb565(255, 210, 63)
#define F_ORANGE rgb565(244, 140, 44)
#define F_SAND rgb565(236, 214, 170)
#define F_AGAVE rgb565(62, 140, 178)
#define F_AGAVE2 rgb565(128, 196, 214)
static inline px mix(px a, px b, int t) {  // t 0 to 16
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  return (px)(((ar + (((br - ar) * t) >> 4)) << 11) | ((ag + (((bg - ag) * t) >> 4)) << 5) | (ab + (((bb - ab) * t) >> 4)));
}
static inline int sn(int a) { return SIN8[a & 255]; }
static inline int cs(int a) { return SIN8[(a + 64) & 255]; }
static inline int iabs(int v) { return v < 0 ? -v : v; }
static inline int imin(int a, int b) { return a < b ? a : b; }
static inline int imax(int a, int b) { return a > b ? a : b; }
static inline int clampi(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
static int isqrt(int v) { int r = 0; for (int b = 1 << 14; b; b >>= 1) if ((r + b) * (r + b) <= v) r += b; return r; }
static int ease(int t) { t = clampi(t, 0, 256); return (t * t * (768 - 2 * t)) >> 16; }           // smooth 0 to 256
static int easeOut(int t) { t = 256 - clampi(t, 0, 256); return 256 - ((t * t) >> 8); }
static uint32_t rngState = 0x1D1CDECu;
static uint32_t rnd() { rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5; return rngState; }

static px hsv(int h, int s, int v) {  // all 0 to 255
  h = (h & 255) * 6; int i = h >> 8, f = h & 255;
  int p = v * (255 - s) / 255, q = v * (255 - s * f / 255) / 255, t = v * (255 - s * (255 - f) / 255) / 255;
  switch (i) { case 0: return rgb565(v, t, p); case 1: return rgb565(q, v, p); case 2: return rgb565(p, v, t);
    case 3: return rgb565(p, q, v); case 4: return rgb565(t, p, v); default: return rgb565(v, p, q); }
}
// the moving background palette slides toward whichever set is chosen, so colors melt and never flash
static px pal[256], palT[256], vivid[256], deep[256];  // deep is the same rainbow, dark enough to read on white
static int palKind = -1;
static void choosePalette(int k) {
  if (k == palKind) return;
  palKind = k;
  static const uint8_t stops[5][6][3] = {
    { {255,170,190}, {255,214,120}, {190,240,140}, {130,232,232}, {170,180,255}, {240,160,250} },   // candy
    { {255,150,60}, {255,200,90}, {255,236,170}, {255,170,140}, {250,120,130}, {255,190,110} },     // sunset
    { {120,250,200}, {190,255,110}, {255,245,110}, {120,230,255}, {150,190,255}, {130,245,230} },   // pool
    { {255,120,200}, {255,160,90}, {255,230,80}, {150,245,150}, {90,215,255}, {200,140,255} },      // squiggle
    { {255,190,220}, {230,200,255}, {190,220,255}, {190,255,235}, {255,250,190}, {255,215,185} } }; // pajamas
  for (int i = 0; i < 256; i++) {
    int f = i * 6, a = f >> 8, t = f & 255, b = (a + 1) % 6;
    const uint8_t *A = stops[k][a], *B = stops[k][b];
    palT[i] = rgb565(A[0] + (B[0] - A[0]) * t / 255, A[1] + (B[1] - A[1]) * t / 255, A[2] + (B[2] - A[2]) * t / 255);
  }
}
static void paletteStep(bool snap = false) {
  for (int i = 0; i < 256; i++) {
    if (snap) { pal[i] = palT[i]; continue; }
    if (pal[i] == palT[i]) continue;
    px m = mix(pal[i], palT[i], 3);
    pal[i] = m == pal[i] ? palT[i] : m;
  }
}

// ---------- shapes ----------
static inline void dot(int x, int y, px c) { if ((unsigned)x < DW && (unsigned)y < DH) fb[y * DW + x] = c; }
static void hline(int x0, int x1, int y, px c) {  // x1 not included
  if ((unsigned)y >= DH) return;
  x0 = imax(x0, 0); x1 = imin(x1, DW);
  px *p = fb + y * DW + x0;
  for (int x = x0; x < x1; x++) *p++ = c;
}
static void box(int x, int y, int w, int h, px c) { for (int j = 0; j < h; j++) hline(x, x + w, y + j, c); }
static void rbox(int x, int y, int w, int h, int r, px c) {
  r = imin(r, imin(w, h) / 2);
  for (int j = 0; j < h; j++) {
    int d = j < r ? r - j : j >= h - r ? j - (h - r) + 1 : 0, in = d ? r - isqrt(r * r - d * d + r) : 0;
    hline(x + imax(in, 0), x + w - imax(in, 0), y + j, c);
  }
}
static void disc(int cx, int cy, int r, px c) {
  if (cx + r < 0 || cx - r >= DW || cy + r < 0 || cy - r >= DH) return;
  if (r <= 0) { dot(cx, cy, c); return; }
  for (int d = -r; d <= r; d++) { int w = isqrt(r * r - d * d + r); hline(cx - w, cx + w + 1, cy + d, c); }
}
static void ring(int cx, int cy, int r, int th, px c) {
  for (int d = -r; d <= r; d++) {
    int o = isqrt(r * r - d * d), q = r - th, i = iabs(d) < q ? isqrt(q * q - d * d) : 0;
    hline(cx - o, cx - i, cy + d, c); hline(cx + i, cx + o + 1, cy + d, c);
  }
}
// a curved limb that can taper, used for agave leaves, crow wings, arms and fingers
static void limb(int x0, int y0, int cx, int cy, int x1, int y1, int r0, int r1, px c) {
  int n = imax(6, (iabs(x1 - x0) + iabs(y1 - y0) + iabs(cx - x0) + iabs(cy - y0)) / 3);
  for (int i = 0; i <= n; i++) {
    int t = i * 256 / n, u = 256 - t;
    int x = (u * u * x0 + 2 * u * t * cx + t * t * x1) >> 16, y = (u * u * y0 + 2 * u * t * cy + t * t * y1) >> 16;
    disc(x, y, r0 + (r1 - r0) * i / n, c);
  }
}

// ---------- text ----------
#define DEEP (1 << 28)
static int textW(const Font &f, const char *s, int n = 999) {
  int w = 0;
  for (; *s && n > 0; s++, n--) if (*s >= 32 && *s < 127) w += f.g[*s - 32].adv;
  return w;
}
// c is the fill; pass rainbow >= 0 to fill with the vivid palette starting at that position
static void text(const Font &f, const char *s, int x, int y, px c, int rainbow = -1, int wob = 0, int phase = 0, int n = 999) {
  for (int k = 0; *s && n > 0; s++, n--, k++) {
    if (*s < 32 || *s >= 127) continue;
    const Glyph &g = f.g[*s - 32];
    const uint8_t *b = f.bits + g.off;
    int gy = y + g.yo + (wob ? (sn(phase + k * 40) * wob) >> 7 : 0), gx = x + g.xo, i = 0;
    for (int j = 0; j < g.h; j++) for (int q = 0; q < g.w; q++, i++) {
      int a = (i & 1) ? b[i >> 1] & 15 : b[i >> 1] >> 4;
      if (!a) continue;
      int X = gx + q, Y = gy + j;
      if ((unsigned)X >= DW || (unsigned)Y >= DH) continue;
      px col = rainbow < 0 ? c : rainbow >= DEEP ? deep[(rainbow + X * 2 + Y) & 255] : vivid[(rainbow + X * 2 + Y) & 255];
      px &d = fb[Y * DW + X];
      d = a == 15 ? col : mix(d, col, a + 1);
    }
    x += g.adv;
  }
}
static void textOut(const Font &f, const char *s, int x, int y, px c, px edge, int o, int rainbow = -1, int wob = 0, int phase = 0, int n = 999) {
  static const int8_t O[8][2] = { {-1,0},{1,0},{0,-1},{0,1},{-1,-1},{1,-1},{-1,1},{1,1} };
  for (int i = 0; i < 8; i++) text(f, s, x + O[i][0] * o, y + O[i][1] * o, edge, -1, wob, phase, n);
  text(f, s, x, y, c, rainbow, wob, phase, n);
}
static void textMid(const Font &f, const char *s, int y, px c) { text(f, s, (DW - textW(f, s)) / 2, y, c); }
// word wrapped and centered; returns the height. draw false only measures
static int textWrap(const Font &f, const char *s, int cx, int y, int w, int lh, px c, int edge = 0, bool draw = true) {
  int y0 = y;
  while (*s) {
    while (*s == ' ') s++;
    int n = 0, last = 0, wid = 0;
    while (s[n]) {
      wid += f.g[clampi(s[n], 32, 126) - 32].adv;
      if (wid > w) break;
      n++;
      if (!s[n] || s[n] == ' ') last = n;
    }
    if (!last) last = imax(n, 1);
    if (draw) { int x = cx - textW(f, s, last) / 2; if (edge) textOut(f, s, x, y, c, edge == 1 ? INK : WHITE, 1, -1, 0, 0, last); else text(f, s, x, y, c, -1, 0, 0, last); }
    s += last; y += lh;
    while (*s == ' ') s++;
  }
  return y - y0;
}
static char numBuf[12];
static const char *num(int v) { int i = 11; numBuf[i] = 0; if (!v) numBuf[--i] = '0'; while (v && i) { numBuf[--i] = '0' + v % 10; v /= 10; } return numBuf + i; }
static void cat(char *d, int cap, const char *s) { int n = strlen(d); while (*s && n < cap - 1) d[n++] = *s++; d[n] = 0; }

// ---------- names ----------
static char nameCh(char c) { return c == '-' || c == '_' ? ' ' : (c >= 'a' && c <= 'z') ? c - 32 : c; }
static int nameCmp(const char *a, const char *b) { while (*a && nameCh(*a) == nameCh(*b)) { a++; b++; } return (uint8_t)nameCh(*a) - (uint8_t)nameCh(*b); }
static void showName(const char *s, char *out) { int i = 0; for (; s[i] && i < 31; i++) out[i] = nameCh(s[i]); out[i] = 0; }
static uint32_t nameHash(const char *s) { uint32_t h = 2166136261u; for (; *s; s++) h = (h ^ (uint8_t)nameCh(*s)) * 16777619u; return h ^ (h >> 15); }
static void sortGames() {  // shell sort, small and quick enough for thousands
  for (int gap = nGames / 2; gap > 0; gap /= 2)
    for (int i = gap; i < nGames; i++) { Game t = games[i]; int j = i; for (; j >= gap && nameCmp(games[j - gap].name, t.name) > 0; j -= gap) games[j] = games[j - gap]; games[j] = t; }
}

// ---------- moving color ----------
static uint32_t nowMs = 0;
static void plasma(int speed = 24) {
  int t = nowMs / speed;
  static uint8_t ax[DW], ay[DH], ad[(DW + DH) / 2 + 1];
  for (int x = 0; x < DW; x++) ax[x] = (sn(x + t) >> 2) + (sn((x >> 1) - t * 2 + 60) >> 2);
  for (int y = 0; y < DH; y++) ay[y] = (sn((y >> 1) + t * 2) >> 2) + (y >> 1) + t;
  for (int d = 0; d <= (DW + DH) / 2; d++) ad[d] = sn(d - t * 3) >> 2;
  px *p = fb;
  for (int y = 0; y < DH; y++) { int b = ay[y]; for (int x = 0; x < DW; x++) *p++ = pal[(uint8_t)(ax[x] + b + ad[(x + y) >> 1])]; }
}
// the Skwiggle line as a rule: it never sits still and it is never one color
static void wiggle(int x0, int x1, int y, int amp, int r, int from = 0, int plain = -1) {
  int t = nowMs / 6;
  for (int x = x0; x <= x1; x += 2) disc(x, y + ((sn(x * 4 + t) * amp) >> 7), r + ((sn(x * 3 - t) + 127) >> 7), plain >= 0 ? (px)plain : vivid[(from + x * 2 - t) & 255]);
}

// ---------- pictures ----------
static void tinyDeck(int x, int y, int w) {  // centered
  int h = w * 7 / 4, e = imax(1, w / 9);
  rbox(x - w / 2, y - h / 2, w, h, w / 5, INK);
  for (int j = e; j < h - e; j++) hline(x - w / 2 + e, x - w / 2 + w - e, y - h / 2 + j, vivid[(j * 6 + nowMs / 5) & 255]);
}
static void agave(int x, int y, int s) {  // s 0 to 256
  static const int8_t L[9][4] = { {-52,-20,-34,-26},{52,-20,34,-26},{-44,-46,-26,-40},{44,-46,26,-40},{-30,-66,-18,-44},{30,-66,18,-44},{-13,-78,-8,-46},{13,-78,8,-46},{0,-84,0,-46} };
  for (int i = 0; i < 9; i++) {
    int sway = sn(nowMs / 12 + i * 30) >> 6;
    int tx = x + L[i][0] * s / 256 + sway, ty = y + L[i][1] * s / 256, mx = x + L[i][2] * s / 256, my = y + L[i][3] * s / 256;
    limb(x, y, mx, my, tx, ty, 1 + 8 * s / 256, 0, F_AGAVE);
    limb(x, y - 2, mx, my - 1, (tx + mx) / 2, (ty + my) / 2, 1 + 3 * s / 256, 0, F_AGAVE2);
  }
}
static void crow(int x, int y, int s, bool carrying) {  // s is size in eighths
  int f = sn(nowMs / 2) * 14 / 127;
  px K = rgb565(30, 26, 40);
#define CS(v) ((v) * s / 8)
  limb(x - CS(2), y, x - CS(12), y - CS(f + 4), x - CS(26), y - CS(f / 2 - 2), CS(5), 1, K);
  limb(x + CS(2), y, x + CS(12), y - CS(f + 4), x + CS(26), y - CS(f / 2 - 2), CS(5), 1, K);
  limb(x + CS(9), y + CS(1), x, y, x - CS(9), y - CS(2), CS(3), CS(5), K);
  disc(x - CS(13), y - CS(4), CS(5), K);
  limb(x - CS(17), y - CS(4), x - CS(20), y - CS(3), x - CS(23), y - CS(2), CS(2), 0, BUTTER);
  dot(x - CS(14), y - CS(5), WHITE); dot(x - CS(14) + 1, y - CS(5), WHITE);
  if (carrying) { limb(x, y + CS(4), x, y + CS(8), x, y + CS(12), 0, 0, K); tinyDeck(x, y + CS(20), CS(9)); }
#undef CS
}
static void flag(int grow, int crowX, int crowY, bool carrying) {
  int t = nowMs / 14;
  for (int y = 0; y < DH; y++) {
    for (int x = 0; x < DW; x += 4) {
      int hz = 214 + ((sn(x + t) * 4) >> 7), shade = (sn(x * 2 + t + y / 3) + 127) >> 6;
      px c = y < hz ? mix(F_ORANGE, rgb565(255, 206, 96), imin(16, y * 13 / 214 + shade)) : mix(F_SAND, rgb565(252, 238, 206), shade * 3);
      for (int k = 0; k < 4; k++) fb[y * DW + x + k] = c;
    }
  }
  if (grow > 0) agave(86, 226, grow);
  if (crowX > -60 && crowX < DW + 60) crow(crowX, crowY, 8, carrying);
}
// the hand of Pajamastan: a striped sleeve and one careful finger. the fingertip is at x, y
static void hand(int x, int y) {
  px skin = rgb565(244, 184, 140), dark = rgb565(206, 136, 96), s1 = rgb565(94, 170, 226), s2 = WHITE;
  for (int i = 0; i < 26; i++) { int sx = x + 50 + i * 4, sy = y + 78 + i * 6; disc(sx, sy, 27, (i / 3) & 1 ? s2 : s1); }
  limb(x + 34, y + 54, x + 44, y + 64, x + 52, y + 76, 20, 20, skin);
  limb(x + 46, y + 40, x + 52, y + 46, x + 46, y + 58, 7, 8, dark);
  limb(x + 45, y + 39, x + 51, y + 45, x + 45, y + 57, 6, 7, skin);
  limb(x + 5, y + 7, x + 16, y + 24, x + 28, y + 48, 8, 9, dark);
  limb(x + 4, y + 6, x + 15, y + 23, x + 27, y + 47, 7, 9, skin);
  disc(x + 4, y + 4, 4, rgb565(255, 222, 200));
  limb(x + 72, y + 82, x + 52, y + 92, x + 36, y + 104, 5, 5, BUTTER);
}
static const px *cartColors(uint32_t h) {
  static px c[3];
  int k = h & 255;
  c[0] = hsv(k, 190, 250); c[1] = hsv(k + 40 + ((h >> 8) & 63), 120, 255); c[2] = hsv(k + 128, 200, 235);
  return c;
}
static void heart(int x, int y, int r, px c) { disc(x - r / 2 - 1, y - r / 3, r / 2 + 1, c); disc(x + r / 2 + 1, y - r / 3, r / 2 + 1, c); for (int j = 0; j <= r + 1; j++) hline(x - r - 1 + j, x + r + 2 - j, y + j, c); }
// every game gets its own cartridge label, worked out from its name, so thousands of games need no artwork files
static void cartridge(int x, int y, int g, int wob) {  // top left, 112 by 132
  const char *nm = games[g].name;
  uint32_t h = nameHash(nm);
  const px *c = cartColors(h);
  px body = c[0], lab = c[1], art = c[2];
  rbox(x - 3, y - 3, 118, 138, 13, INK);
  rbox(x, y, 112, 132, 10, body);
  for (int i = 0; i < 5; i++) { box(x + 22 + i * 15, y + 5, 8, 8, mix(body, INK, 6)); box(x + 22 + i * 15, y + 5, 8, 2, mix(body, WHITE, 8)); }
  box(x + 10, y + 121, 92, 11, mix(body, INK, 8));
  for (int i = 0; i < 8; i++) box(x + 14 + i * 11, y + 123, 7, 9, BUTTER);
  int lx = x + 9, ly = y + 19, lw = 94, lh = 96, t = nowMs / 20;
  for (int j = 0; j < lh; j++) {
    int Y = ly + j;
    if ((unsigned)Y >= DH) continue;
    int in = j < 5 ? 5 - j : j >= lh - 5 ? j - lh + 6 : 0;
    for (int i = in; i < lw - in; i++) {
      int X = lx + i;
      if ((unsigned)X >= DW) continue;
      int a = i - lw / 2, b = j - lh / 2, v;
      switch ((h >> 16) % 8) {
        case 0: v = ((i + j + t) >> 4) & 1; break;
        case 1: v = (((i + ((sn(j * 4 + t * 3) * 6) >> 7)) >> 3)) & 1; break;
        case 2: v = ((isqrt(a * a + b * b) - t + 4096) >> 3) & 1; break;
        case 3: v = ((i >> 4) ^ ((j + t) >> 4)) & 1; break;
        case 4: v = (iabs(a) + iabs(b) + t) >> 3 & 1; break;
        case 5: { int p = ((i + t) & 15) - 8, q = (j & 15) - 8; v = p * p + q * q < 22; break; }
        case 6: v = ((j + ((sn(i * 5 + t * 4) * 5) >> 7)) >> 3) & 1; break;
        default: v = (a * b > 0) ^ (((iabs(a) > iabs(b) ? iabs(b) * 8 / (iabs(a) + 1) : 8 + iabs(a) * 8 / (iabs(b) + 1)) + (t >> 2)) >> 2 & 1); break;
      }
      fb[Y * DW + X] = v ? lab : mix(lab, art, 7);
    }
  }
  char L[2] = { nameCh(nm[0]), 0 };
  int w = textW(F_L, L);
  textOut(F_L, L, x + 56 - w / 2, y + 51 + wob, WHITE, INK, 3, -1);
  if (games[g].fav) { heart(x + 92, y + 103, 9, WHITE); heart(x + 92, y + 103, 7, PINK); }
}

// ---------- jokes ----------
static const char *nextJoke() {
  jokeCounter++;
  if (rnd() % 500 == 0) return J_RARE;
  return J_LOAD[(jokeCounter * 37u + 11u) % COUNT(J_LOAD)];  // 37 shares no factor with the list size, so nothing repeats until all have been seen
}
#define PICK(a) ((a)[rnd() % COUNT(a)])

// ---------- screens ----------
enum Scene { S_BOOT, S_CUSTOMS, S_HOME, S_AZ, S_LIST, S_LOAD, S_SYS, S_NATION, S_SKWIG, S_NOTE, S_STASH };
static int scene = S_BOOT, nextScene = -1;
static uint32_t sceneT0 = 0, wipeT0 = 0;
static bool autoStuff = true;   // games sent over USB move onto the card by themselves, tried once per power on
static bool wiping = false, quickBoot = false, scanned = false, attract = false;
static const char *line1 = "", *line2 = "";
static char noteBuf[64];
static int afterNote = S_HOME;

// touch, worked out once per frame
static bool tDown = false, tWas = false, tTap = false, tHold = false, tDrag = false, tHeld = false, tStart = false;
static int tX = 0, tY = 0, tX0 = 0, tY0 = 0, tDX = 0, tDY = 0;
static uint32_t tT0 = 0, lastTouch = 0;
static void touchStep(bool down, int x, int y) {
  tTap = tHold = tStart = false; tDX = tDY = 0;
  if (down && !tWas) { tX0 = tX = x; tY0 = tY = y; tT0 = nowMs; tDrag = tHeld = false; tStart = true; }
  if (down) {
    tDX = x - tX; tDY = y - tY; tX = x; tY = y;
    if (iabs(tX - tX0) > 9 || iabs(tY - tY0) > 9) tDrag = true;
    if (!tDrag && !tHeld && nowMs - tT0 > 550) tHeld = tHold = true;
    lastTouch = nowMs;
  } else if (tWas && !tDrag && !tHeld) tTap = true;
  tWas = tDown = down;
}
static bool hit(int x, int y, int w, int h) { return tX0 >= x && tX0 < x + w && tY0 >= y && tY0 < y + h; }

static void setScene(int s) { scene = s; sceneT0 = nowMs; }
static void go(int s) { if (wiping) return; nextScene = s; wiping = true; wipeT0 = nowMs; }
static void note(const char *a, const char *b, int after) { line1 = a; line2 = b; afterNote = after; go(S_NOTE); }
// wavy rainbow bands sweep in, the screen changes behind them, and they sweep out
static void drawWipe() {
  int t = nowMs - wipeT0, D = 230;
  if (t >= D && nextScene >= 0) { setScene(nextScene); nextScene = -1; }
  if (t >= 2 * D) { wiping = false; return; }
  int cover = t < D ? ease(t * 256 / D) : 256 - ease((t - D) * 256 / D);
  for (int y = 0; y < DH; y++) {
    int band = y / 20, w = (cover * (DW + 24) >> 8) + (sn(y * 6 + nowMs / 3) >> 5) - 4;
    px c = vivid[(band * 18 + nowMs / 8) & 255];
    bool left = (band & 1) ^ (t >= D);
    if (left) hline(0, w, y, c); else hline(DW - w, DW, y, c);
  }
}

// ---------- Skwiggle: the line never stops. fast makes it thin, slow makes it fat ----------
static int qx, qy, qvx, qvy, qh, qr;   // positions in 1/64 pixel
static void skwigReset(px bg) { box(0, 0, DW, DH, bg); qx = 86 * 64; qy = 160 * 64; qvx = 90; qvy = 40; qr = 4 * 16; }
static void skwigRun(int steps, bool steer, int gx, int gy) {
  for (int i = 0; i < steps; i++) {
    if (steer) { qvx += clampi((gx * 64 - qx) / 90, -22, 22); qvy += clampi((gy * 64 - qy) / 90, -22, 22); qvx -= qvx / 14; qvy -= qvy / 14; }
    else {
      int a = sn(qh * 2 + 40) + sn(qh * 3 / 7), turn = a / 12;
      int nx = qvx - qvy * turn / 128, ny = qvy + qvx * turn / 128, want = 70 + (sn(qh) + 127) * 3 / 4, sp = imax(1, isqrt(nx * nx + ny * ny));
      qvx = nx * (sp + (want - sp) / 8) / sp; qvy = ny * (sp + (want - sp) / 8) / sp;
      if (iabs(qvx) + iabs(qvy) < 40) { qvx += 30; qvy += 20; }
    }
    qx += qvx; qy += qvy;
    if (qx < 6 * 64) { qx = 6 * 64; qvx = iabs(qvx); } if (qx > (DW - 7) * 64) { qx = (DW - 7) * 64; qvx = -iabs(qvx); }
    if (qy < 6 * 64) { qy = 6 * 64; qvy = iabs(qvy); } if (qy > (DH - 7) * 64) { qy = (DH - 7) * 64; qvy = -iabs(qvy); }
    int sp = isqrt(qvx * qvx + qvy * qvy), want = clampi(13 - sp / 24, 2, 13) * 16;
    qr += (want - qr) / 8; qh++;
    int r = imax(2, qr / 16);
    disc(qx >> 6, qy >> 6, r, vivid[(qh >> 1) & 255]);
  }
}

// ---------- boot show ----------
static void drawLogo(int y, int pop) {
  int t = nowMs / 5;
  const Font &f = textW(F_L, owner) <= DW - 14 ? F_L : F_M;
  int w1 = textW(f, owner), w2 = textW(F_L, "DECK");
  textOut(f, owner, (DW - w1) / 2 - pop, y + (F_L.lh - f.lh) / 2, WHITE, INK, 3, t, 4, t);
  textOut(F_L, "DECK", (DW - w2) / 2 + pop, y + 46, WHITE, INK, 3, t + 120, 4, t + 90);
}
static void sceneBoot() {
  static uint32_t seen = 0xFFFFFFFF, base = 0; static int lastT = 0, p = 0;
  if (seen != sceneT0) {
    seen = sceneT0; base = nowMs; lastT = 0; p = quickBoot ? 3 : 0;
    line1 = quickBoot ? PICK(J_BACK) : PICK(J_TAG);
    if (p) hostScanBegin(); else skwigReset(CREAM);
    scanned = false;
  }
  static const int len[4] = { 1700, 3000, 3700, 2300 };
  int t = nowMs - base;
  if (!wiping && (tTap || t > (quickBoot ? 1300 : len[p]))) {
    if (p < 3) { p++; base = nowMs; t = lastT = 0; }
    else if (!quickBoot) go(S_CUSTOMS);
    else if (scanned) go(S_HOME);
  }
  if (p == 0) {  // one line draws itself across the glass
    choosePalette(3);
    skwigRun(clampi((t - lastT) / 4, 1, 14), false, 0, 0);
  } else if (p == 1) {  // the flag: agave rises, crow delivers the deck
    int cx = 210 - t * 260 / 3000, drop = 1500;
    flag(ease((t - 100) * 256 / 1100), cx, 92 + (sn(t / 9) >> 4), t < drop);
    if (t >= drop) { int f = t - drop, y = 112 + f * f / 2600; tinyDeck(80 + f / 60, imin(y, 246), 9); }
    int in = easeOut((t - 500) * 256 / 600);
    if (t > 500) textOut(F_M, "PAJAMASTAN", (DW - textW(F_M, "PAJAMASTAN")) / 2, -30 + in * 54 / 256, WHITE, INK, 2, nowMs / 6, 2, nowMs / 5);
    if (t > 1500) textWrap(F_S, "presents, very quietly,", 86, 274, 160, 15, INK);
  } else if (p == 2) {  // the hand, the deck, and the problem
    choosePalette(4); plasma(16);
    for (int i = 0; i < 12; i++) { int a = i * 21 + t / 18; limb(86, 130, 86 + cs(a) * 20 / 127, 130 + sn(a) * 20 / 127, 86 + cs(a) * 34 / 127, 130 + sn(a) * 34 / 127, 1, 0, WHITE); }
    tinyDeck(86, 130, 12);
    int hx, hy;  // two misses and a landing
    if (t < 1100) { int k = ease(imin(t, 600) * 256 / 600); hx = 190 - k * 142 / 256; hy = 300 - k * 190 / 256; }
    else if (t < 2200) { int k = ease(imin(t - 1100, 600) * 256 / 600); hx = 48 + k * 68 / 256; hy = 110 + k * 46 / 256; }
    else { int k = ease(imin(t - 2300, 700) * 256 / 700); hx = 116 - k * 29 / 256; hy = 156 - k * 22 / 256; }
    hand(hx, hy);
    const char *s = t < 600 ? "" : t < 1100 ? "Almost" : t < 1700 ? "Other way" : t < 2900 ? "Too far" : "There it is";
    textOut(F_M, s, (DW - textW(F_M, s)) / 2, 34, WHITE, INK, 2);
    if (t > 3100) { int r = (t - 3100) * 300 / 600; for (int i = 0; i < 4; i++) if (r - i * 22 > 0) disc(86, 130, r - i * 22, vivid[(i * 50 + t / 4) & 255]); }
  } else {
    choosePalette(3); plasma(9);
    drawLogo(96, quickBoot ? 0 : (256 - easeOut(t * 256 / 500)) * 200 / 256);
    if (t > 300) { int h = textWrap(F_M, line1, 86, 0, 150, 23, WHITE, 1, false); textWrap(F_M, line1, 86, 222 - h / 2, 150, 23, WHITE, 1); }
    wiggle(0, DW, 290, 6, 3);
    if (quickBoot && !scanned) scanned = hostScanStep();
  }
  lastT = t;
}

// ---------- customs: the card is checked at the border ----------
static void sceneCustoms() {
  static uint32_t seen = 0xFFFFFFFF, stampT = 0;
  int t = nowMs - sceneT0;
  if (seen != sceneT0) { seen = sceneT0; stampT = 0; hostScanBegin(); scanned = false; }
  if (!scanned) scanned = hostScanStep();
  box(0, 0, DW, DH, CREAM);
  for (int y = 0; y < DH; y += 8) for (int x = (y >> 3) & 1 ? 4 : 0; x < DW; x += 8) dot(x, y + (sn(x * 3 + y + nowMs / 10) >> 6), vivid[(x + y + nowMs / 12) & 255]);
  for (int i = 0; i < 6; i++) hline(0, DW, i, vivid[(i * 10 + nowMs / 10) & 255]);
  textOut(F_M, "CUSTOMS", (DW - textW(F_M, "CUSTOMS")) / 2, 26, WHITE, INK, 2, nowMs / 8);
  textMid(F_S, "Pajamastan border", 54, INK);
  crow(86, 98, 10, false);
  if (t > 350) textWrap(F_S, "Anything to declare?", 86, 138, 150, 15, INK);
  if (t > 1000) textWrap(F_S, cardIn || !scanned ? "Something small." : "Nothing. The slot is empty.", 86, 158, 150, 15, PINK);
  if (t > 1500 && scanned) {
    if (!stampT) stampT = nowMs;
    int s = nowMs - stampT, r = 52 + (s < 140 ? (140 - s) / 2 : 0), jig = s < 260 ? (sn(s * 2) >> 5) : 0;
    px c = cardIn ? rgb565(20, 150, 120) : PINK;
    int y = 240 + jig;
    disc(86, y, r, CREAM); ring(86, y, r, 4, c); ring(86, y, r - 7, 1, c);
    const char *a = cardIn ? "ADMITTED" : "NO CARD";
    textOut(F_M, a, 86 - textW(F_M, a) / 2 + 1, y - 13, c, CREAM, 2);
    char b[24]; b[0] = 0; cat(b, 24, num(nGames)); cat(b, 24, nGames == 1 ? " game" : " games");
    text(F_S, b, 86 - textW(F_S, b) / 2, y + 12, c);
    if (tTap || s > 1300) {
      bool stuff = autoStuff && cardIn && hostStashBegin() > 0;
      autoStuff = false;
      go(stuff ? S_STASH : S_HOME);
    }
  } else if (!scanned && nGames) { char b[24]; b[0] = 0; cat(b, 24, num(nGames)); cat(b, 24, " so far"); textMid(F_S, b, 240, INK); }
}

// ---------- home shelf ----------
static int shelfX = 0, shelfV = 0;            // position in 1/16 pixel, one game is 128 pixels
static bool spin = false; static int spinFrom, spinTo; static uint32_t spinT0;
static const char *homeTag = "Tap to insert"; static uint32_t homeTagT = 0;
#define STEP (128 * 16)
static void icon(int k, int x, int y, bool on) {
  px c = on ? PINK : INK;
  if (k == 0) { text(F_M, "AZ", x - textW(F_M, "AZ") / 2, y - 8, c); }
  if (k == 1) heart(x, y - 2, 9, c);
  if (k == 2) for (int i = -11; i <= 11; i++) disc(x + i, y + ((sn(i * 18 + nowMs / 3) * 6) >> 7), 2, vivid[(i * 9 + nowMs / 6) & 255]);
  if (k == 3) { rbox(x - 10, y - 10, 20, 20, 4, c); disc(x - 5, y - 5, 1, WHITE); disc(x, y, 1, WHITE); disc(x + 5, y + 5, 1, WHITE); disc(x + 5, y - 5, 1, WHITE); disc(x - 5, y + 5, 1, WHITE); }
  if (k == 4) { for (int i = 0; i < 8; i++) disc(x + cs(i * 32) * 9 / 127, y + sn(i * 32) * 9 / 127, 2, c); ring(x, y, 8, 4, c); }
}
static void topBar() {
  char b[24]; b[0] = 0; cat(b, 20, owner); cat(b, 24, " DECK");
  textOut(F_S, b, 8, 9, INK, WHITE, 1);
  rbox(140, 5, 25, 17, 3, cardIn ? rgb565(20, 150, 120) : PINK);
  if (cardIn) { for (int i = 0; i < 4; i++) box(144 + i * 5, 8, 3, 6, BUTTER); }
  else { limb(146, 9, 152, 13, 159, 18, 1, 1, WHITE); limb(159, 9, 152, 13, 146, 18, 1, 1, WHITE); }
}
static void launch(int g) { homeSel = g; shelfX = g * STEP; shelfV = 0; go(S_LOAD); }
static int listN = 0, listLo = 0, listScroll = 0, listV = 0; static bool listFav = false;
static char query[12] = "";
static void openFaves();
static void sceneHome() {
  static uint32_t seen = 0xFFFFFFFF;
  if (seen != sceneT0) { seen = sceneT0; homeSel = clampi(homeSel, 0, imax(0, nGames - 1)); shelfX = homeSel * STEP; shelfV = 0; spin = false; homeTag = "Tap to insert"; homeTagT = nowMs; }
  if (nGames == 0) {
    choosePalette(2); plasma(); topBar();
    textWrap(F_M, cardIn ? "This card is empty" : "Nothing's in", 86, 96, 150, 24, WHITE, 1);
    textWrap(F_S, cardIn ? "Send games from the Dick Deck site, then copy them to the card in settings." : "Put a card in, then tap. Or send a game from the Dick Deck site.", 86, 160, 144, 16, INK, 2);
    rbox(6, 268, DW - 12, 46, 14, WHITE); icon(2, 52, 291, false); icon(4, 120, 291, false);
    if (tTap) { if (tY0 > 262) go(tX0 < 86 ? S_SKWIG : S_SYS); else go(S_CUSTOMS); }
    return;
  }
  homeSel = clampi(homeSel, 0, nGames - 1);
  int maxX = (nGames - 1) * STEP;
  if (spin) {
    int t = nowMs - spinT0;
    shelfX = spinFrom + (int)((int64_t)(spinTo - spinFrom) * easeOut(easeOut(imin(t, 1700) * 256 / 1700)) / 256);
    if (t >= 1700) { spin = false; shelfX = spinTo; homeTag = PICK(J_PICK); homeTagT = nowMs; }
  } else if (tDown && tDrag && tY0 > 26 && tY0 < 262) {
    shelfX = clampi(shelfX - tDX * 16, -STEP / 3, maxX + STEP / 3); shelfV = (shelfV - tDX * 16 * 2) / 2;
  } else {
    if (!tDown && iabs(shelfV) > 260) { shelfX += shelfV; shelfV = shelfV * 15 / 16; if (shelfX < 0 || shelfX > maxX) shelfV = 0; }
    else { shelfV = 0; int to = clampi((shelfX + STEP / 2) / STEP, 0, nGames - 1) * STEP; shelfX += (to - shelfX) / 4; if (iabs(to - shelfX) < 8) shelfX = to; }
  }
  int s = clampi((shelfX + STEP / 2) / STEP, 0, nGames - 1);
  if (s != homeSel) { homeSel = s; if (!spin) homeTag = "Tap to insert"; }
  if (nowMs - homeTagT > 6000) { homeTagT = nowMs; homeTag = (rnd() & 1) ? PICK(J_TAG) : "Tap to insert"; }
  choosePalette(nameHash(games[homeSel].name) % 5);
  plasma();
  for (int i = homeSel - 1; i <= homeSel + 1; i++) {
    if (i < 0 || i >= nGames) continue;
    int x = 30 + (i * STEP - shelfX) / 16, off = iabs(x - 30);
    if (x > DW + 4 || x < -118) continue;
    cartridge(x, 46 + off / 8 + (sn(nowMs / 10 + i * 60) >> 5), i, 0);
  }
  topBar();
  char nm[33]; showName(games[homeSel].name, nm);
  int h = textWrap(F_M, nm, 86, 0, 160, 22, WHITE, 1, false);
  textWrap(F_M, nm, 86, h > 22 ? 194 : 204, 160, 22, WHITE, 1);
  int tw = textW(F_S, homeTag); textOut(F_S, homeTag, (DW - tw) / 2, 241, INK, WHITE, 1);
  wiggle(0, DW, 263, 3, 1);
  rbox(5, 270, DW - 10, 45, 15, INK); rbox(7, 272, DW - 14, 41, 13, WHITE);
  for (int i = 0; i < 5; i++) icon(i, 23 + i * 32, 292, tDown && !tDrag && tY0 > 262 && clampi((tX0 - 7) / 32, 0, 4) == i);
  if (spin || wiping) return;
  if (tHold && tY0 < 262) { games[homeSel].fav ^= 1; hostSave(); homeTag = games[homeSel].fav ? "Marked as a favorite" : "We can still be friends"; homeTagT = nowMs; }
  if (tTap) {
    if (tY0 > 262) {
      int i = clampi((tX0 - 7) / 32, 0, 4);
      if (i == 0) { query[0] = 0; go(S_AZ); }
      if (i == 1) openFaves();
      if (i == 2) { attract = false; go(S_SKWIG); }
      if (i == 3) { spin = true; spinT0 = nowMs; spinFrom = shelfX; spinTo = (rnd() % nGames) * STEP; if (spinTo == spinFrom && nGames > 1) spinTo = ((spinFrom / STEP + 1) % nGames) * STEP; }
      if (i == 4) go(S_SYS);
    } else if (tY0 < 26) go(S_CUSTOMS);
    else if (tX0 < 28 && homeSel > 0) shelfX -= STEP * 5 / 8;
    else if (tX0 > DW - 28 && homeSel < nGames - 1) shelfX += STEP * 5 / 8;
    else launch(homeSel);
  }
}

// ---------- search: letters that still lead to a game, until the list is short ----------
static bool starts(const char *n, const char *q) { for (; *q; q++, n++) if (nameCh(*n) != *q) return false; return true; }
static int range(const char *q, int &lo) { lo = 0; while (lo < nGames && !starts(games[lo].name, q)) lo++; int n = 0; while (lo + n < nGames && starts(games[lo + n].name, q)) n++; return n; }
static uint16_t favIdx[200];
static void openList(int lo, int n, bool fav) { listLo = lo; listN = n; listFav = fav; listScroll = listV = 0; go(S_LIST); }
static void openFaves() {
  int n = 0; for (int i = 0; i < nGames && n < 200; i++) if (games[i].fav) favIdx[n++] = i;
  if (!n) { note("No favorites yet", "Hold your finger on a cartridge until it likes you back.", S_HOME); return; }
  openList(0, n, true);
}
static bool backBar(const char *title, const char *right) {
  rbox(5, 5, DW - 10, 32, 11, INK); rbox(7, 7, DW - 14, 28, 9, WHITE);
  limb(22, 14, 16, 21, 16, 21, 1, 1, PINK); limb(16, 21, 22, 28, 22, 28, 1, 1, PINK);
  text(F_M, title, 34, 13, INK, DEEP + (nowMs / 8 & 255));
  if (right) text(F_S, right, DW - 16 - textW(F_S, right), 17, INK);
  return tTap && tY0 < 42 && !wiping;
}
static void sceneAZ() {
  static char lastQ[12] = "?"; static int lastN = -1, found = 0, lo = 0, nc = 0; static char ch[48];
  if (strcmp(lastQ, query) || lastN != nGames) {
    strcpy(lastQ, query); lastN = nGames; found = range(query, lo); nc = 0;
    int ql = strlen(query); char prev = 0;
    for (int i = lo; i < lo + found && nc < 47; i++) { char c = nameCh(games[i].name[ql]); if (c && c != prev) ch[nc++] = c; prev = c; }
  }
  choosePalette(3); plasma(18);
  char t[16]; t[0] = 0; cat(t, 16, query[0] ? query : "A to Z");
  bool back = backBar(t, num(found));
  int cols = nc <= 6 ? 2 : nc <= 15 ? 3 : nc <= 28 ? 4 : 5, rows = imax(1, (nc + cols - 1) / cols);
  int cw = (DW - 8) / cols, chh = imin(72, (DH - 52) / rows);
  for (int i = 0; i < nc; i++) {
    int x = 4 + (i % cols) * cw, y = 46 + (i / cols) * chh;
    bool on = tDown && !tDrag && hit(x, y, cw, chh);
    int bob = sn(nowMs / 6 + i * 25) >> 6;
    rbox(x + 2, y + 2 + bob, cw - 4, chh - 4, 9, INK);
    rbox(x + 4, y + 4 + bob, cw - 8, chh - 8, 7, on ? WHITE : mix(vivid[(i * 23 + nowMs / 14) & 255], WHITE, 5));
    char s[2] = { ch[i], 0 }; const Font &f = chh > 60 ? F_L : F_M;
    const char *lab = ch[i] == ' ' ? "_" : s;
    textOut(f, lab, x + (cw - textW(f, lab)) / 2, y + (chh - f.lh) / 2 + bob, WHITE, INK, 2);
    if (tTap && !wiping && hit(x, y, cw, chh)) {
      int ql = strlen(query);
      if (ql < 10) { query[ql] = ch[i]; query[ql + 1] = 0; }
      int l2, n2 = range(query, l2);
      // run ahead while there is only one way to go
      while (n2 > 8 && strlen(query) < 10) { int k = strlen(query); char c = nameCh(games[l2].name[k]); if (!c || nameCh(games[l2 + n2 - 1].name[k]) != c) break; query[k] = c; query[k + 1] = 0; }
      if (n2 <= 8 || strlen(query) >= 10) openList(l2, n2, false);
      tTap = false;
    }
  }
  if (back) { int k = strlen(query); if (k) query[k - 1] = 0; else go(S_HOME); }
}
static void sceneList() {
  const int RH = 46, top = 44;
  int maxS = imax(0, listN * RH - (DH - top - 4)) * 16;
  if (tDown && tDrag) { listScroll -= tDY * 16; listV = -tDY * 16; } else { listScroll += listV; listV = listV * 15 / 16; }
  if (listScroll < 0) { listScroll = 0; listV = 0; } if (listScroll > maxS) { listScroll = maxS; listV = 0; }
  choosePalette(4); plasma();
  int pick = -1;
  for (int i = listScroll / 16 / RH; i < listN && top + i * RH - listScroll / 16 < DH; i++) {
    int g = listFav ? favIdx[i] : listLo + i, y = top + i * RH - listScroll / 16;
    if (g >= nGames) break;
    bool on = tDown && !tDrag && tY0 >= top && hit(0, y, DW, RH);
    const px *c = cartColors(nameHash(games[g].name)); px body = c[0];
    rbox(5, y + 2, DW - 10, RH - 4, 11, INK); rbox(7, y + 4, DW - 14, RH - 8, 9, on ? BUTTER : WHITE);
    rbox(11, y + 8, 28, RH - 16, 6, body);
    char L[2] = { nameCh(games[g].name[0]), 0 }; textOut(F_M, L, 25 - textW(F_M, L) / 2, y + 16, WHITE, INK, 1);
    char nm[33]; showName(games[g].name, nm);
    int h = textWrap(F_S, nm, 0, 0, 112, 15, INK, 0, false), yy = y + RH / 2 - h / 2 + 2; const char *s = nm;
    while (*s) { int n = 0, last = 0, wid = 0; while (s[n]) { wid += F_S.g[s[n] - 32].adv; if (wid > 112) break; n++; if (!s[n] || s[n] == ' ') last = n; } if (!last) last = imax(1, n); text(F_S, s, 46, yy, INK, -1, 0, 0, last); s += last; while (*s == ' ') s++; yy += 15; }
    if (tTap && tY0 >= top && hit(0, y, DW, RH)) pick = g;
  }
  bool back = backBar(listFav ? "Favorites" : query, num(listN));
  if (back) { if (!listFav && strlen(query) > 0) { query[0] = 0; go(S_AZ); } else go(S_HOME); }
  else if (pick >= 0 && !wiping) launch(pick);
}

// ---------- loading: the cartridge goes in and the jokes come out ----------
static void squigBar(int y, int p) {  // p 0 to 1000
  wiggle(16, DW - 16, y, 5, 5, 0, INK); wiggle(16, DW - 16, y, 5, 3, 0, WHITE);
  int x = 16 + (DW - 32) * p / 1000;
  if (p > 0) { wiggle(16, x, y, 5, 4); tinyDeck(x, y + ((sn(x * 4 + nowMs / 6) * 5) >> 7), 12); }
}
static void jokeCard(const char *j, int y0) {
  int h = textWrap(F_M, j, 86, 0, 140, 23, INK, 0, false);
  bool big = h <= 23 * 6;
  if (!big) h = textWrap(F_S, j, 86, 0, 140, 16, INK, 0, false);
  int H = h + 26, y = y0 - H / 2;
  rbox(6, y, DW - 12, H, 15, INK); rbox(9, y + 3, DW - 18, H - 6, 12, WHITE);
  textWrap(big ? F_M : F_S, j, 86, y + 16, 140, big ? 23 : 16, INK);
}
static void sceneLoad() {
  static uint32_t t0 = 0, jokeT = 0, doneT = 0; static int mode = 0, p = 0; static const char *j = "";
  int t = nowMs - sceneT0;
  if (t0 != sceneT0) { t0 = sceneT0; mode = -1; p = 0; doneT = 0; j = nextJoke(); jokeT = nowMs; }
  choosePalette(nameHash(games[homeSel].name) % 5); plasma(t > 900 ? 10 : 20);
  if (t < 950) {  // in it goes
    int k = ease((t - 250) * 256 / 600);
    textOut(F_M, t < 500 ? "Going in" : "It's in", 86 - textW(F_M, t < 500 ? "Going in" : "It's in") / 2, 18, WHITE, INK, 2);
    cartridge(30, 50 + k * 214 / 256, homeSel, 0);
    rbox(8, 250, DW - 16, 90, 16, INK); rbox(11, 253, DW - 22, 90, 13, PINK); rbox(22, 250, DW - 44, 12, 6, INK);
    return;
  }
  if (mode < 0) {
    mode = hostLoadBegin(homeSel);
    if (!mode) { line2 = hostError(); note(PICK(J_BLOW), line2, S_HOME); mode = 9; }
  }
  if (mode == 1) { int r = hostLoadStep(); if (r < 0) { line2 = hostError(); note(PICK(J_BLOW), line2, S_HOME); mode = 9; } else p = r; }
  if (mode == 2) {  // nothing is loading; it stalls at 98 percent because of course it does
    int f = t - 950;
    p = f < 1500 ? f * 980 / 1500 : f < 2300 ? 980 : 1000;
    if (tTap) p = 1000;
  } else if (tTap) { j = nextJoke(); jokeT = nowMs; }
  if (nowMs - jokeT > 3600) { j = nextJoke(); jokeT = nowMs; }
  jokeCard(j, 120);
  squigBar(246, p);
  char b[16]; b[0] = 0; cat(b, 16, num(p / 10)); cat(b, 16, "%");
  textOut(F_M, b, 86 - textW(F_M, b) / 2, 270, WHITE, INK, 2);
  char nm[33]; showName(games[homeSel].name, nm); int w = textW(F_S, nm); textOut(F_S, nm, imax(4, 86 - w / 2), 298, INK, WHITE, 1);
  if (p >= 1000 && mode < 9 && !wiping) { if (!doneT) { doneT = nowMs; hostSave(); } else if (nowMs - doneT > 250) { mode = 9; hostBoot(homeSel); } }
}

// ---------- settings ----------
static void sceneSys() {
  choosePalette(0); plasma();
  bool back = backBar("Settings", "v" LAUNCHER_VERSION);
  static const char *const N[6] = { "Brightness", "Check the card", "Stuff the card", "Pajamastan", "Replay boot", "Just Skwiggle" };
  static const char *const D[6] = { "", "Look for new games", "Copy games onto it", "Visit the homeland", "The whole show, again", "The line never stops" };
  for (int i = 0; i < 6; i++) {
    int y = 43 + i * 46; bool on = tDown && !tDrag && hit(0, y, DW, 46);
    rbox(5, y + 2, DW - 10, 42, 11, INK); rbox(7, y + 4, DW - 14, 38, 9, on ? BUTTER : WHITE);
    text(F_M, N[i], 16, y + 10, INK, on ? -1 : DEEP + ((nowMs / 10 + i * 40) & 255));
    if (i) text(F_S, D[i], 16, y + 29, INK); else for (int k = 0; k < 4; k++) rbox(16 + k * 34, y + 29, 30, 8, 4, k <= brightness ? PINK : rgb565(226, 214, 200));
    if (tTap && !wiping && hit(0, y, DW, 46)) {
      if (i == 0) { brightness = (brightness + 1) & 3; hostLight(brightness); hostSave(); }
      if (i == 1) go(S_CUSTOMS);
      if (i == 2) go(S_STASH);
      if (i == 3) go(S_NATION);
      if (i == 4) { quickBoot = false; go(S_BOOT); }
      if (i == 5) { attract = false; go(S_SKWIG); }
    }
  }
  if (back) go(S_HOME);
}
static void sceneNation() {
  int t = nowMs - sceneT0, cyc = t % 9000;
  flag(256, 210 - cyc * 260 / 9000, 104 + (sn(nowMs / 16) >> 4), true);
  textOut(F_M, "PAJAMASTAN", (DW - textW(F_M, "PAJAMASTAN")) / 2, 18, WHITE, INK, 2, nowMs / 6, 2, nowMs / 5);
  textWrap(F_S, "A sovereign state of comfort", 86, 46, 160, 15, INK);
  textWrap(F_M, NATION[(t / 2600) % COUNT(NATION)], 86, 254, 156, 23, INK);
  if (tTap) go(S_HOME);
}
static void sceneStash() {
  static uint32_t t0 = 0; static int total = 0, p = 0; static const char *j = ""; static uint32_t jt = 0;
  if (t0 != sceneT0) {
    t0 = sceneT0; p = 0; j = nextJoke(); jt = nowMs;
    total = cardIn ? hostStashBegin() : -1;
    if (total < 0) { note(PICK(J_NOCARD), "Copying games needs a card.", S_SYS); total = 0; return; }
    if (!total) { note("Already stuffed", "Every game on the deck is on the card too.", S_SYS); return; }
  }
  if (wiping && !total) { choosePalette(1); plasma(); return; }
  if (nowMs - jt > 3600) { j = nextJoke(); jt = nowMs; }
  choosePalette(1); plasma(10);
  textOut(F_M, "Stuffing", 86 - textW(F_M, "Stuffing") / 2, 16, WHITE, INK, 2);
  jokeCard(j, 136);
  if (!wiping) {
    int r = hostStashStep();
    if (r < 0) { note(PICK(J_BLOW), hostError(), S_SYS); return; }
    p = r;
    if (r >= 1000) { noteBuf[0] = 0; cat(noteBuf, 64, num(total)); cat(noteBuf, 64, total == 1 ? " game copied to the card." : " games copied to the card."); note("Fully stuffed", noteBuf, S_CUSTOMS); }
  }
  squigBar(262, p);
}
static void sceneNote() {
  choosePalette(1); plasma();
  int h1 = textWrap(F_M, line1, 86, 0, 138, 24, INK, 0, false), h2 = textWrap(F_S, line2, 86, 0, 138, 16, INK, 0, false), H = h1 + h2 + 34, y = 150 - H / 2;
  rbox(6, y, DW - 12, H, 15, INK); rbox(9, y + 3, DW - 18, H - 6, 12, WHITE);
  textWrap(F_M, line1, 86, y + 16, 138, 24, INK); textWrap(F_S, line2, 86, y + 22 + h1, 138, 16, INK);
  textOut(F_S, "Tap", 86 - textW(F_S, "Tap") / 2, 284, INK, WHITE, 1);
  wiggle(0, DW, 306, 4, 2);
  if (tTap) go(afterNote);
}
static void sceneSkwig() {
  static uint32_t t0 = 0;
  if (t0 != sceneT0) { t0 = sceneT0; skwigReset(CREAM); }
  skwigRun(attract ? 5 : 7, tDown && !attract && !(tY0 < 34 && tX0 > 134), tX, tY);
  if (!attract) { rbox(142, 4, 26, 26, 8, INK); rbox(144, 6, 22, 22, 6, WHITE); limb(150, 12, 155, 17, 160, 22, 1, 1, PINK); limb(160, 12, 155, 17, 150, 22, 1, 1, PINK); }
  if (attract ? tStart : (tTap && tY0 < 40 && tX0 > 128)) go(S_HOME);
  if (attract && nowMs - sceneT0 > 24000) { sceneT0 = nowMs; }
}

// ---------- one frame ----------
static void launcherInit(px *buffer, uint32_t seed, bool quick) {
  fb = buffer; rngState ^= seed * 2654435761u; if (!rngState) rngState = 1;
  for (int i = 0; i < 256; i++) { vivid[i] = hsv(i, 205, 255); deep[i] = hsv(i, 235, 178); }
  choosePalette(3); paletteStep(true); quickBoot = quick; scanned = false; homeTagT = 0;
}
static void launcherCardGone() {
  homeSel = 0; shelfX = 0; spin = false; wiping = false;
  note(PICK(J_PULL), "The card came out. Put it back in and tap.", S_CUSTOMS);
}
static void launcherFrame(uint32_t ms, bool down, int x, int y) {
  if (!nowMs) { sceneT0 = ms; lastTouch = ms; }
  nowMs = ms;
  touchStep(down, x, y);
  if (wiping) tTap = tHold = tStart = false;
  paletteStep();
  switch (scene) {
    case S_BOOT: sceneBoot(); break;
    case S_CUSTOMS: sceneCustoms(); break;
    case S_HOME: sceneHome(); if (nowMs - lastTouch > 60000 && !wiping) { attract = true; lastTouch = nowMs; go(S_SKWIG); } break;
    case S_AZ: sceneAZ(); break;
    case S_LIST: sceneList(); break;
    case S_LOAD: sceneLoad(); break;
    case S_SYS: sceneSys(); break;
    case S_NATION: sceneNation(); break;
    case S_SKWIG: sceneSkwig(); break;
    case S_STASH: sceneStash(); break;
    default: sceneNote(); break;
  }
  if (wiping) drawWipe();
}
