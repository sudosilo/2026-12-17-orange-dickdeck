// GREEN PHONE EDIT
// Apartment Complex Micro for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Small version of the browser game sudosilo/2026-12-19-green-apartment-complex-simulator.
// Thirty blocks. Own a duplex, buy the neighbors, bulldoze, join lots and build denser. Every unit brings cars,
// and units without parking sit empty. Parking goes regular, covered, under the units, garage, underground.
// Drag to move around, tap a lot to open it. One day on the clock is one year on the books.
// The city is saved in the deck's flash. Starting a new city puts your unit count on the high score table.
// Back to the Dick Deck menu: the DECK button on the pause screen, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "game_types.h"
#include "deck_scores.h"

#define SW 172
#define SH 320

#define PIN_SCK 1
#define PIN_MOSI 2
#define PIN_SD_CS 4
#define PIN_CS 14
#define PIN_DC 15
#define PIN_RST 22
#define PIN_BL 23
#define PIN_SDA 18
#define PIN_SCL 19
#define PIN_TP_RST 20
#define PIN_TP_INT 21
#define PIN_BOOT 9
#define TOUCH_ADDR 0x63

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;
Preferences prefs;
DeckScores scores;
bool onDeck = false;

#define HEXC(c) ((uint16_t)((((c) >> 8) & 0xF800) | (((c) >> 5) & 0x07E0) | (((c) >> 3) & 0x001F)))
// MobbyHill colors: ink on cream, tan panels, orange for what is yours
#define C_BG HEXC(0xF6ECDD)
#define C_WALK HEXC(0xE6E0D4)
#define C_ROAD HEXC(0xFDFAF2)
#define C_PANEL HEXC(0xECEAE3)
#define C_EDGE HEXC(0x9D9A8F)
#define C_INK HEXC(0x2E3338)
#define C_SOFT HEXC(0x5F6469)
#define C_ORG HEXC(0xD2601A)
#define C_ORGL HEXC(0xFBE6D6)
#define C_WALL HEXC(0xECC7A6)
#define C_BRN HEXC(0x70604E)
#define C_OLD HEXC(0xF3EBDD)
#define C_YEL HEXC(0xF2C230)
#define C_AMB HEXC(0xC27A12)
#define C_BLUE HEXC(0x2A62B0)
#define C_BLUL HEXC(0xCFE0F4)
#define C_RED HEXC(0xC8362B)
#define C_GRN HEXC(0x3F8A3F)
#define C_STALL HEXC(0xB9B5A8)
const uint16_t CARC[7] = { HEXC(0xD2601A), HEXC(0x2A62B0), HEXC(0xC8362B), HEXC(0x3F8A3F), HEXC(0x2E3338), HEXC(0x7B5AA6), HEXC(0x4D8B93) };

void jd9853Init() {
  static const uint8_t ops[] = {
    BEGIN_WRITE, WRITE_COMMAND_8, 0x11, END_WRITE, DELAY, 120,
    BEGIN_WRITE,
    WRITE_C8_D16, 0xDF, 0x98, 0x53,
    WRITE_C8_D8, 0xB2, 0x23,
    WRITE_COMMAND_8, 0xB7, WRITE_BYTES, 4, 0x00, 0x47, 0x00, 0x6F,
    WRITE_COMMAND_8, 0xBB, WRITE_BYTES, 6, 0x1C, 0x1A, 0x55, 0x73, 0x63, 0xF0,
    WRITE_C8_D16, 0xC0, 0x44, 0xA4,
    WRITE_C8_D8, 0xC1, 0x16,
    WRITE_COMMAND_8, 0xC3, WRITE_BYTES, 8, 0x7D, 0x07, 0x14, 0x06, 0xCF, 0x71, 0x72, 0x77,
    WRITE_COMMAND_8, 0xC4, WRITE_BYTES, 12, 0x00, 0x00, 0xA0, 0x79, 0x0B, 0x0A, 0x16, 0x79, 0x0B, 0x0A, 0x16, 0x82,
    WRITE_COMMAND_8, 0xC8, WRITE_BYTES, 32,
    0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
    0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
    WRITE_COMMAND_8, 0xD0, WRITE_BYTES, 5, 0x04, 0x06, 0x6B, 0x0F, 0x00,
    WRITE_C8_D16, 0xD7, 0x00, 0x30,
    WRITE_C8_D8, 0xE6, 0x14,
    WRITE_C8_D8, 0xDE, 0x01,
    WRITE_COMMAND_8, 0xB7, WRITE_BYTES, 5, 0x03, 0x13, 0xEF, 0x35, 0x35,
    WRITE_COMMAND_8, 0xC1, WRITE_BYTES, 3, 0x14, 0x15, 0xC0,
    WRITE_C8_D16, 0xC2, 0x06, 0x3A,
    WRITE_C8_D16, 0xC4, 0x72, 0x12,
    WRITE_C8_D8, 0xBE, 0x00,
    WRITE_C8_D8, 0xDE, 0x02,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x00, 0x02, 0x00,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x01, 0x02, 0x00,
    WRITE_C8_D8, 0xDE, 0x00,
    WRITE_C8_D8, 0x35, 0x00,
    WRITE_C8_D8, 0x3A, 0x05,
    WRITE_COMMAND_8, 0x2A, WRITE_BYTES, 4, 0x00, 0x22, 0x00, 0xCD,
    WRITE_COMMAND_8, 0x2B, WRITE_BYTES, 4, 0x00, 0x00, 0x01, 0x3F,
    WRITE_C8_D8, 0xDE, 0x02,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x00, 0x02, 0x00,
    WRITE_C8_D8, 0xDE, 0x00,
    WRITE_C8_D8, 0x36, 0x00,
    WRITE_COMMAND_8, 0x21,
    END_WRITE, DELAY, 10,
    BEGIN_WRITE, WRITE_COMMAND_8, 0x29, END_WRITE
  };
  bus->batchOperation(ops, sizeof(ops));
}

// ---------- touch ----------
volatile bool touchIrq = false;
bool touchDown = false;
int touchX = 0, touchY = 0;
uint32_t lastTouchMs = 0, lastTouchPoll = 0;
void IRAM_ATTR onTouchIrq() { touchIrq = true; }

void touchInit() {
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, LOW);
  delay(200);
  digitalWrite(PIN_TP_RST, HIGH);
  delay(300);
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  attachInterrupt(PIN_TP_INT, onTouchIrq, FALLING);
}

void touchRead() {
  uint32_t now = millis();
  if (touchIrq || digitalRead(PIN_TP_INT) == LOW || now - lastTouchPoll > 40) {
    touchIrq = false;
    lastTouchPoll = now;
    Wire.beginTransmission(TOUCH_ADDR);
    Wire.write(0x01);
    if (Wire.endTransmission() == 0 && Wire.requestFrom((uint16_t)TOUCH_ADDR, (size_t)14, true) == 14) {
      uint8_t d[14];
      for (int i = 0; i < 14; i++) d[i] = Wire.read();
      uint8_t n = d[1];
      if (n >= 1 && n <= 5) {
        int rx = ((d[2] & 0x0F) << 8) | d[3];
        int ry = ((d[4] & 0x0F) << 8) | d[5];
        touchX = constrain(SW - 1 - rx, 0, SW - 1);
        touchY = constrain(ry, 0, SH - 1);
        touchDown = true;
        lastTouchMs = now;
      } else if (n == 0) {
        touchDown = false;
      }
    }
  }
  if (touchDown && now - lastTouchMs > 120) touchDown = false;
}



// ---------- the map ----------
#define NX 5
#define NY 6
#define NB (NX * NY)
#define NL (NB * 8)
#define LW 18
#define LH 26
#define BWP 72
#define BHP 52
#define RD 12
#define PXB (BWP + RD)
#define PYB (BHP + RD)
#define WW (NX * PXB + RD)
#define WH (NY * PYB + RD)
#define HUD 26
#define DAYS 70.0f   // seconds in a day, and a day is a year on the books
#define M 24.0f      // one lot is 24 by 36 meters
#define ACRE 0.2135f

enum { HOUSE, DUPLEX, OLD4, LOWR, WALKUP, MID, HIGHR, TOWER, NBT };
const BldType BT[NBT] = {
  { "HOUSE", 1, 1, 1, 0, 0, 1250, 1, 0 }, { "DUPLEX", 1, 1, 2, 0, 0, 1080, 1, 0 }, { "OLD FOURPLEX", 2, 1, 4, 0, 0, 960, 1, 0 },
  { "LOW-RISE", 2, 1, 0, 0, 47e3f, 1480, 1, 0.35f }, { "WALK-UP", 3, 1, 0, 12, 49e3f, 1540, 1, 0.45f },
  { "MID-RISE", 6, 2, 0, 35, 57e3f, 1860, 0.95f, 0.7f }, { "HIGH-RISE", 12, 4, 0, 110, 70e3f, 2300, 0.62f, 1.0f },
  { "TOWER", 24, 8, 0, 320, 86e3f, 3000, 0.42f, 1.4f } };
enum { SURF, COVER, UNDER, GARAGE, DEEP, NPK };
const ParkType PK[NPK] = { { "REGULAR", 0, 3e3f, 1, 1 }, { "COVERED", 6, 7e3f, 1.04f, 1 }, { "UNDER UNITS", 20, 12e3f, 1.05f, 1 },
  { "GARAGE", 50, 17e3f, 1.06f, 7 }, { "UNDERGROUND", 150, 29e3f, 1.1f, 6 } };
enum { OPEN, LAND, RAZE, BUILDING };

Parcel par[NL];
uint8_t headOf[NL];
uint32_t seed = 1;
double cash = 0, debt = 0;
float day = 0.3f, netYr = 0, roi = 0;
int units = 0, lotsOwned = 0, own = 0;
uint16_t peak = 2;
uint8_t goal = 0, built = 0;

uint32_t hash2(uint32_t a, uint32_t b) {
  uint32_t h = (a ^ seed) * 0x9E3779B1u ^ (b + 77) * 0x85EBCA6Bu;
  h = (h ^ h >> 15) * 0x2C1B3C6Du; h = (h ^ h >> 12) * 0x297A2D39u;
  return h ^ h >> 15;
}
int lotB(int l) { return l / 8; }
int lotI(int l) { return l % 4; }
int lotJ(int l) { return l / 4 % 2; }
int blkX(int b) { return (b % NX) * PXB + RD; }
int blkY(int b) { return (b / NX) * PYB + RD; }
float lotBase(int l) {
  int c = lotB(l) % NX, r = lotB(l) / NX;
  return 38e3f + (4 - abs(c - 2) - fabsf(r - 2.5f)) * 6e3f + (hash2(l, 9) % 5) * 1e3f;
}
float landVal(int l) { return lotBase(l) * (1 + 0.0133f * sqrtf(units)); }
bool ownedOld(const Parcel &p) { return BT[p.bt].oldUnits > 0; }

// the building footprint in meters, u along the street and v back from it. The driveway is at the far end of u.
int footprints(int bt, int pk, int cols, RectM *out) {
  float W = cols * M;
  if (bt == HOUSE) { out[0] = { 2.5f, 6, 12, 15 }; return 1; }
  if (bt == DUPLEX) { out[0] = { 2, 5, 12.5f, 15.5f }; return 1; }
  if (bt == OLD4) { out[0] = { 1.5f, 3.5f, 13, 15.6f }; return 1; }
  RectM r = pk == UNDER ? RectM{ 1, 9, W - 1, 30 } : pk == DEEP ? RectM{ 1, 3, W - 1, 34 } : RectM{ 1, 2.5f, W - 9.8f, pk == GARAGE ? 15.2f : 15.6f };
  bool tall = BT[bt].floors >= 12;
  int n = tall ? max(1, (int)roundf(W / 48)) : 1;
  float k = tall ? sqrtf(BT[bt].cov) : 1, w = (r.u1 - r.u0) / n;
  for (int i = 0; i < n; i++) {
    float cu = r.u0 + (i + 0.5f) * w, cvv = (r.v0 + r.v1) / 2, hu = (w / 2 - (n > 1 ? 1.5f : 0)) * k, hv = (r.v1 - r.v0) / 2 * (pk == DEEP || pk == UNDER ? k : 1);
    out[i] = { cu - hu, cvv - hv, cu + hu, cvv + hv };
  }
  return n;
}
Plan planFor(int bt, int pk, int cols, int rows) {
  Plan q; float W = cols * M, area = 0; RectM r[4]; int n = footprints(bt, pk, cols, r);
  for (int i = 0; i < n; i++) area += (r[i].u1 - r[i].u0) * (r[i].v1 - r[i].v0);
  q.units = BT[bt].oldUnits ? BT[bt].oldUnits : (int)(area * BT[bt].floors * 0.86f / 42) * rows;
  q.need = (int)ceilf(q.units * 1.1f);
  int per;
  if (BT[bt].oldUnits) per = BT[bt].oldUnits + 1;
  else if (pk == SURF || pk == COVER) per = (int)((W - 1) / 2.6f) + (int)((W - 12.3f) / 2.6f) + 1;
  else if (pk == UNDER) per = (int)((W - 2) * 21 / 22);
  else if (pk == GARAGE) per = (int)(W * 18 / 25);
  else per = (int)((W - 2) * 32 / 25);
  per *= BT[bt].oldUnits ? 1 : rows;
  q.levels = constrain((q.need + per - 1) / per, 1, (int)PK[pk].maxLv);
  q.stalls = per * q.levels;
  q.cost = BT[bt].oldUnits ? 0 : q.units * BT[bt].cost + q.stalls * PK[pk].cost;
  q.fit = min(1.0f, q.stalls / (float)q.need);
  return q;
}
float parkCap(float f) { return f >= 1 ? 1 : 0.4f + 0.6f * f; }
float rentMul(uint8_t rl) { return 0.7f + rl * 0.1f; }
float unitNet(int bt, int pk) { return BT[bt].rent * 12 * PK[pk].bonus * 0.7f; }
void statP(Parcel &p) {
  if (p.st == LAND) { p.units = p.stalls = p.lv = 0; p.fit = 1; return; }
  Plan q = planFor(p.bt, p.pk, p.w, p.rows);
  p.units = q.units; p.stalls = q.stalls; p.lv = q.levels; p.fit = q.fit;
}
float landOf(int h) { const Parcel &p = par[h]; float v = 0; for (int r = 0; r < p.rows; r++) for (int i = 0; i < p.w; i++) v += landVal(h + r * 4 + i); return v; }
float capRate(int bt) { return bt == HOUSE ? 0.15f : BT[bt].oldUnits ? 0.165f : 0.115f; }
float parNet(int h) { const Parcel &p = par[h]; float t = -landOf(h) * 0.01f; return p.st == OPEN ? t + p.units * p.occ * unitNet(p.bt, p.pk) * rentMul(p.rl) : t; }
float valueOf(int h) {
  const Parcel &p = par[h]; float v = landOf(h);
  if (p.st == OPEN) { float a = p.units * p.occ * unitNet(p.bt, p.pk) * rentMul(p.rl) / capRate(p.bt), b = ownedOld(p) ? 0 : planFor(p.bt, p.pk, p.w, p.rows).cost * 0.85f; v += max(a, b); }
  else if (p.st == BUILDING) v += planFor(p.bt, p.pk, p.w, p.rows).cost * 0.7f;
  return v;
}
float priceOf(int h) {
  const Parcel &p = par[h];
  if (!ownedOld(p)) return roundf(valueOf(h) * 1.1f / 1e3f) * 1e3f;
  int mine = 0, b0 = h / 8 * 8;
  for (int i = 0; i < 8; i++) if (par[headOf[b0 + i]].own) mine++;
  return roundf((landOf(h) + BT[p.bt].oldUnits * BT[p.bt].rent * 12 * 0.7f / capRate(p.bt)) * (1 + 0.05f * mine) / 1e3f) * 1e3f;
}
float razeCost(int h) { return 6e3f + par[h].units * 2500.0f; }
double creditLeft() { double v = 0; for (int h = 0; h < NL; h++) if (headOf[h] == h && par[h].own) v += valueOf(h); return max(0.0, v * 0.68 - debt); }
double power() { return max(0.0, cash + creditLeft()); }
bool pay(float a) {
  if (a > power() + 1) return false;
  if (cash < a) { double d = a - max(0.0, cash); debt += d; cash += d; }
  cash -= a;
  return true;
}
void tally() {
  units = lotsOwned = own = 0; float n = 0, inv = 0;
  for (int h = 0; h < NL; h++) {
    if (headOf[h] != h || !par[h].own) continue;
    Parcel &p = par[h]; own++; lotsOwned += p.w * p.rows; inv += p.inv; n += parNet(h);
    if (p.st == OPEN) units += p.units;
  }
  if (units > peak) peak = units;
  netYr = n - debt * 0.065f; roi = inv > 0 ? n / inv : 0;
}
float awayFrac() {
  float h = (day - floorf(day)) * 24;
  return h < 5.5f ? 0.06f : h < 10 ? 0.06f + (h - 5.5f) / 4.5f * 0.4f : h < 14.5f ? 0.46f : h < 21 ? 0.46f - (h - 14.5f) / 6.5f * 0.34f : 0.1f;
}
int wantCars(const Parcel &p) { return min((int)p.stalls, (int)(p.units * p.occ * 1.1f)); }

char msgBuf[40]; uint32_t msgUntil = 0;
void say(const char *m) { strncpy(msgBuf, m, sizeof(msgBuf) - 1); msgBuf[sizeof(msgBuf) - 1] = 0; msgUntil = millis() + 3200; }
char mb[4][14]; uint8_t mbi = 0;
const char *money(double v) {
  char *b = mb[mbi = (mbi + 1) & 3]; const char *s = v < 0 ? "-$" : "$"; double a = fabs(v);
  if (a >= 1e9) snprintf(b, 14, "%s%.2fB", s, a / 1e9); else if (a >= 1e7) snprintf(b, 14, "%s%.1fM", s, a / 1e6);
  else if (a >= 1e6) snprintf(b, 14, "%s%.2fM", s, a / 1e6); else snprintf(b, 14, "%s%dK", s, (int)(a / 1e3 + 0.5));
  return b;
}

// ---------- traffic ----------
#define NCAR 64
#define NN ((NX + 1) * (NY + 1))
Car car[NCAR];
uint8_t nodeBusy[NN];
int nodeAt(int i, int j) { return j * (NX + 1) + i; }
// a lane is node * 4 + direction: 0 east, 1 south, 2 west, 3 north
int nodeTo(int n, int d) {
  int i = n % (NX + 1), j = n / (NX + 1);
  if (d == 0) i++; else if (d == 1) j++; else if (d == 2) i--; else j--;
  return i < 0 || j < 0 || i > NX || j > NY ? -1 : nodeAt(i, j);
}
float laneLen(int l) { return l & 1 ? BHP : BWP; }
void lanePos(int l, float s, float &x, float &y) {
  int n = l >> 2, d = l & 3; float cx = (n % (NX + 1)) * PXB + RD / 2, cy = (n / (NX + 1)) * PYB + RD / 2; s += RD / 2;
  if (d == 0) { x = cx + s; y = cy + 2.5f; } else if (d == 1) { x = cx - 2.5f; y = cy + s; }
  else if (d == 2) { x = cx - s; y = cy - 2.5f; } else { x = cx + 2.5f; y = cy - s; }
}
// where parcel h meets the street, for its front row or its back row
void drive(int h, int row, int &lane, float &s) {
  const Parcel &p = par[h]; int b = lotB(h), j = p.rows == 2 ? row : lotJ(h), c = b % NX, r = b / NX;
  if (j == 0) { lane = nodeAt(c, r) * 4; s = (lotI(h) + p.w) * LW - 4; }
  else { lane = nodeAt(c + 1, r + 1) * 4 + 2; s = BWP - lotI(h) * LW - 4; }
}
bool laneClear(int l, float s, float back, float ahead) {
  for (Car &c : car) if (c.st == 1 && c.lane == l && c.s > s - back && c.s < s + ahead) return false;
  return true;
}
float tailOf(int l) { float t = 999; for (Car &c : car) if ((c.st == 1 && c.lane == l) || (c.st == 4 && c.lane == l && c.s >= c.len)) t = min(t, c.s); return t; }
int dist(int a, int b) { return abs(a % (NX + 1) - b % (NX + 1)) + abs(a / (NX + 1) - b / (NX + 1)); }
int chooseNext(const Car &c, int n, int d) {
  if (c.tLane >= 0 && n == c.tLane >> 2 && (c.tLane & 3) != ((d + 2) & 3)) return c.tLane;
  int goalN = c.tLane >= 0 ? c.tLane >> 2 : c.tNode, best = -1; float bs = 1e9f;
  for (int q = 0; q < 4; q++) {
    if (q == ((d + 2) & 3)) continue;
    int m = nodeTo(n, q); if (m < 0) continue;
    float sc = dist(m, goalN) + random(100) * 0.004f;
    if (c.tLane >= 0 && m == goalN && q == ((c.tLane + 2) & 3)) sc += 2.5f;   // would have to turn around there
    if (tailOf(n * 4 + q) < 9) sc += 3;
    if (sc < bs) { bs = sc; best = n * 4 + q; }
  }
  return best;
}
int freeCar() { for (int i = 0; i < NCAR; i++) if (!car[i].st) return i; return -1; }
int borderNode() { int n; do n = random(NN); while (n % (NX + 1) != 0 && n % (NX + 1) != NX && n / (NX + 1) != 0 && n / (NX + 1) != NY); return n; }
float stallX(const Parcel &p) { return 2 + random(max(1, p.w * LW - 8)); }
bool arrive(int h) {
  int i = freeCar(); if (i < 0) return false;
  Parcel &p = par[h]; int tl; float ts; drive(h, random(p.rows), tl, ts);
  int bn = -1; for (int k = 0; k < 3; k++) { int n = borderNode(); if (bn < 0 || dist(n, tl >> 2) < dist(bn, tl >> 2)) bn = n; }
  for (int k = 0; k < 4; k++) {
    int d = random(4), m = nodeTo(bn, d); if (m < 0) continue;
    int l = bn * 4 + d; if (tailOf(l) < 10) continue;
    Car &c = car[i]; c = Car(); c.st = 1; c.lane = l; c.next = -1; c.tLane = tl; c.ts = ts; c.par = h; c.v = 16; c.col = CARC[random(7)];
    c.k = max(1, wantCars(p) / 16); p.inb += c.k; return true;
  }
  return false;
}
bool depart(int h) {
  int i = freeCar(); if (i < 0) return false;
  Parcel &p = par[h]; Car &c = car[i]; int l; float s; drive(h, random(p.rows), l, s);
  for (Car &o : car) if (o.st == 4 && o.lane == l && fabsf(o.ts - s) < 3) return false;
  c = Car(); c.st = 4; c.lane = l; c.ts = s; c.tLane = -1; c.tNode = borderNode(); c.par = h; c.sx = stallX(p); c.len = c.sx + 17; c.next = -1; c.col = CARC[random(7)];
  c.k = max(1, wantCars(p) / 16); if (c.k > p.home) c.k = p.home; p.home -= c.k;
  return true;
}
void dropCars(int h) {
  for (Car &c : car) if (c.st && c.par == h) {
    if (c.st >= 3) c.st = 0;
    else if (c.tLane >= 0) { c.tLane = -1; c.par = -1; c.tNode = borderNode(); }
    else c.par = -1;
  }
  par[h].inb = 0;
}
void stepCars(float dt) {
  for (int i = 0; i < NCAR; i++) {
    Car &c = car[i]; if (!c.st) continue;
    c.t += dt;
    if (c.st == 1) {
      float L = laneLen(c.lane), gap = 999, vt = 22;
      for (Car &o : car) if (&o != &c && o.st == 1 && o.lane == c.lane && o.s > c.s) gap = min(gap, o.s - c.s - 7);
      int n = nodeTo(c.lane >> 2, c.lane & 3);
      if (c.lane == c.tLane && c.s <= c.ts) {
        gap = min(gap, c.ts - c.s + 1); vt = min(vt, 7 + (c.ts - c.s) * 0.8f);
        if (c.ts - c.s < 0.6f) { Parcel &p = par[c.par]; c.st = 3; c.s = 0; c.sx = stallX(p); c.len = c.sx + 17; continue; }
      } else if (c.tLane < 0 && n == c.tNode) {
        if (c.s > L - 1) { c.st = 0; continue; }
      } else {
        float e = L - c.s; bool first = gap > 900;   // only the front car may claim the crossing
        if (!first && nodeBusy[n] == i + 1) nodeBusy[n] = 0;
        if (first && e < 14 && !nodeBusy[n]) { c.next = chooseNext(c, n, c.lane & 3); if (c.next >= 0 && tailOf(c.next) > 9) nodeBusy[n] = i + 1; }
        if (nodeBusy[n] != i + 1) gap = min(gap, e - 0.3f);
        else { vt = 16; if (e < 0.5f) { c.st = 2; c.s = 0; c.len = ((c.next & 3) == (c.lane & 3)) ? 12 : 9; continue; } }
      }
      vt = gap <= 0.05f ? 0 : min(vt, sqrtf(40 * gap));
      c.v += constrain(vt - c.v, -60 * dt, 30 * dt);
      c.s += min(c.v * dt, max(0.0f, gap));
      // nobody waits forever: a car that has been out too long is let go
      if (c.t > 120) { if (nodeBusy[n] == i + 1) nodeBusy[n] = 0; if (c.tLane >= 0) { par[c.par].home += c.k; par[c.par].inb -= c.k; } c.st = 0; }
    } else if (c.st == 2) {
      c.s += 16 * dt;
      if (c.s >= c.len) { int n = c.next >> 2; if (nodeBusy[n] == i + 1) nodeBusy[n] = 0; c.lane = c.next; c.next = -1; c.s = 0; c.v = 16; c.st = 1; }
    } else if (c.st == 3) {
      c.s += 11 * dt;
      if (c.s >= c.len) { Parcel &p = par[c.par]; p.inb = max(0, p.inb - c.k); p.home = min((int)p.stalls, p.home + c.k); c.st = 0; }
    } else {
      if (c.s < c.len) { c.s = min(c.len, c.s + 11 * dt); }
      if (c.s >= c.len && laneClear(c.lane, c.ts, 13, 9)) { c.st = 1; c.s = c.ts; c.v = 8; c.t = 0; }
    }
  }
}
float carX = 0, carY = 0;   // camera, the middle of the map view
float tripT = 0;
void trips(float dt) {
  tripT -= dt; if (tripT > 0) return;
  tripT = 0.35f;
  int h;
  if (random(10) < 7) {   // mostly busy where you are looking
    int x = carX + random(-110, 110), y = carY + random(-130, 130), c = (x - RD) / PXB, r = (y - RD) / PYB;
    if (x < RD || y < RD || c >= NX || r >= NY) return;
    int lx = (x - RD) % PXB / LW, ly = (y - RD) % PYB / LH; if (lx > 3 || ly > 1) return;
    h = headOf[(r * NX + c) * 8 + ly * 4 + lx];
  } else h = headOf[random(NL)];
  Parcel &p = par[h]; if (p.st != OPEN) return;
  int tgt = roundf(wantCars(p) * (1 - awayFrac()));
  if (p.home > tgt) depart(h); else if (p.home + p.inb < tgt) arrive(h);
}

// ---------- business ----------
int sel = -1;            // selected parcel
Span sp[8]; int nsp = 0, isp = 0, bBt = LOWR, bPk = SURF, bLot = 0;
enum { S_MAP, S_BUILD, S_PAUSE, S_SCORES, S_INTRO };
uint8_t state = S_INTRO, speedX = 1; int newRank = -1; bool sureNew = false;

struct GoalDef { const char *t; float pay; };
const GoalDef GOALS[] = { { "BUY A 2ND BUILDING", 2e4f }, { "BUILD SOMETHING NEW", 4e4f }, { "REACH 20 UNITS", 6e4f }, { "JOIN LOTS", 8e4f }, { "REACH 60 UNITS", 1.5e5f },
  { "OPEN A GARAGE", 2e5f }, { "OWN A WHOLE BLOCK", 4e5f }, { "REACH 400 UNITS", 1e6f }, { "OPEN A TOWER", 3e6f }, { "REACH 2500 UNITS", 1e7f }, { "REACH 10000 UNITS", 5e7f } };
#define NGOAL 11
bool goalMet(int g) {
  if (g == 0) return own >= 2; if (g == 1) return built > 0; if (g == 2) return units >= 20; if (g == 4) return units >= 60;
  if (g == 7) return units >= 400; if (g == 9) return units >= 2500; if (g == 10) return units >= 10000;
  if (g == 6) { for (int b = 0; b < NB; b++) { int n = 0; for (int i = 0; i < 8; i++) n += par[headOf[b * 8 + i]].own; if (n == 8) return true; } return false; }
  for (int h = 0; h < NL; h++) { const Parcel &p = par[h]; if (headOf[h] != h || !p.own || p.st != OPEN) continue;
    if (g == 3 && p.w * p.rows > 1) return true; if (g == 5 && p.pk == GARAGE && !ownedOld(p)) return true; if (g == 8 && p.bt == TOWER) return true; }
  return false;
}
#define SAVE_MAGIC 0x41505431
uint32_t lastSave = 0;
void saveGame() {
  static uint8_t buf[sizeof(SaveHead) + NL * sizeof(SavePar)];
  SaveHead &H = *(SaveHead *)buf; memset(&H, 0, sizeof(H)); SavePar *q = (SavePar *)(buf + sizeof(SaveHead));
  H.magic = SAVE_MAGIC; H.seed = seed; H.cash = cash; H.debt = debt; H.day = day; H.peak = peak; H.goal = goal; H.built = built;
  int n = 0;
  for (int h = 0; h < NL; h++) { const Parcel &p = par[h]; if (headOf[h] != h || !p.touched) continue;
    q[n].head = h; q[n].a = p.bt | (p.w - 1) << 3 | (p.rows - 1) << 5 | (p.own ? 64 : 0); q[n].b = p.pk | p.st << 3 | p.rl << 5; q[n].occ = p.occ * 255; q[n].inv = min(65535.0f, p.inv / 4e3f); n++; }
  H.n = n;
  prefs.putBytes("city", buf, sizeof(SaveHead) + n * sizeof(SavePar)); lastSave = millis();
}
void blankCity() {
  for (int h = 0; h < NL; h++) {
    Parcel &p = par[h]; p = Parcel(); headOf[h] = h; uint32_t r = hash2(h, 5) % 100;
    p.w = p.rows = 1; p.bt = r < 55 ? HOUSE : r < 83 ? DUPLEX : OLD4; p.rl = 3; p.occ = 0.95f; statP(p);
  }
  memset(car, 0, sizeof(car)); memset(nodeBusy, 0, sizeof(nodeBusy));
}
void fillCars() { for (int h = 0; h < NL; h++) if (headOf[h] == h && par[h].st == OPEN) par[h].home = wantCars(par[h]) * (1 - awayFrac()); }
#define START_LOT (12 * 8 + 5)
void look(int h) { carX = blkX(lotB(h)) + (lotI(h) + par[h].w / 2.0f) * LW; carY = blkY(lotB(h)) + (par[h].rows == 2 ? LH : lotJ(h) * LH + LH / 2); }
void newCity() {
  seed = esp_random() | 1; cash = 250e3; debt = 0; day = 0.27f; peak = 2; goal = built = 0; sel = -1;
  blankCity();
  Parcel &me = par[START_LOT]; me.bt = DUPLEX; me.own = me.touched = true; me.inv = 150e3f; statP(me);
  par[START_LOT + 1].bt = OLD4; statP(par[START_LOT + 1]); par[START_LOT + 1].touched = true;
  fillCars(); tally(); look(START_LOT);
}
bool loadGame() {
  size_t n = prefs.getBytesLength("city"); static uint8_t buf[sizeof(SaveHead) + NL * sizeof(SavePar)];
  if (n < sizeof(SaveHead) || n > sizeof(buf)) return false;
  prefs.getBytes("city", buf, n); const SaveHead &H = *(const SaveHead *)buf; const SavePar *q = (const SavePar *)(buf + sizeof(SaveHead));
  if (H.magic != SAVE_MAGIC || n < sizeof(SaveHead) + H.n * sizeof(SavePar)) return false;
  seed = H.seed; cash = H.cash; debt = H.debt; day = H.day; peak = H.peak; goal = H.goal; built = H.built;
  blankCity(); int big = -1;
  for (int i = 0; i < H.n; i++) {
    int h = q[i].head; if (h >= NL) continue; Parcel &p = par[h];
    p.bt = q[i].a & 7; p.w = (q[i].a >> 3 & 3) + 1; p.rows = (q[i].a >> 5 & 1) + 1; p.own = q[i].a & 64; p.pk = q[i].b & 7; p.st = q[i].b >> 3 & 3; p.rl = q[i].b >> 5; p.occ = q[i].occ / 255.0f; p.inv = q[i].inv * 4e3f; p.touched = true;
    if (p.pk >= NPK || lotI(h) + p.w > 4) { p.pk = SURF; p.w = 1; }
    for (int r = 0; r < p.rows; r++) for (int k = 0; k < p.w; k++) if (h + r * 4 + k < NL) headOf[h + r * 4 + k] = h;
    statP(p); if (p.own && (big < 0 || p.units > par[big].units)) big = h;
  }
  fillCars(); tally(); look(big < 0 ? START_LOT : big); return true;
}
void makeSpans(int l) {
  nsp = 0; int b0 = l / 8 * 8, li = lotI(l), lj = lotJ(l);
  for (int two = 0; two < 2; two++) for (int a = 0; a <= li; a++) for (int e = li; e < 4; e++) {
    bool ok = true;
    for (int r = two ? 0 : lj; r <= (two ? 1 : lj); r++) for (int i = a; i <= e; i++) { const Parcel &p = par[headOf[b0 + r * 4 + i]]; if (!p.own || p.st != LAND) ok = false; }
    if (!ok) continue;
    bool dup = false; for (int k = 0; k < nsp; k++) if (sp[k].w == e - a + 1 && sp[k].rows == two + 1) dup = true;
    if (!dup && nsp < 8) sp[nsp++] = { (uint8_t)(b0 + (two ? 0 : lj) * 4 + a), (uint8_t)(e - a + 1), (uint8_t)(two + 1) };
  }
  for (int i = 1; i < nsp; i++) for (int k = i; k > 0 && sp[k].w * sp[k].rows < sp[k - 1].w * sp[k - 1].rows; k--) { Span t = sp[k]; sp[k] = sp[k - 1]; sp[k - 1] = t; }
}
bool canB(int bt) { return bt >= LOWR && peak >= BT[bt].unlock && sp[isp].w * sp[isp].rows >= BT[bt].minLots; }
float quoteRoi(int bt, int pk, Plan &q, float &net) {
  const Span &s = sp[isp]; q = planFor(bt, pk, s.w, s.rows); float land = 0;
  for (int r = 0; r < s.rows; r++) for (int i = 0; i < s.w; i++) land += landVal(s.head + r * 4 + i);
  net = q.units * 0.97f * parkCap(q.fit) * unitNet(bt, pk); return net / (land + q.cost);
}
void pickBest() {
  double pw = power(); float br = -1, bc = 1e12f; bool got = false; Plan q; float net;
  for (int b = LOWR; b < NBT; b++) if (canB(b)) for (int k = 0; k < NPK; k++) if (peak >= PK[k].unlock) {
    float r = quoteRoi(b, k, q, net); bool a = q.cost <= pw;
    if ((a && (!got || r > br)) || (!a && !got && q.cost < bc)) { bBt = b; bPk = k; br = r; bc = q.cost; if (a) got = true; }
  }
}
void openBuild(int l) { bLot = l; makeSpans(l); if (!nsp) return; isp = nsp - 1; pickBest(); state = S_BUILD; }
void doBuy(int h) { float c = priceOf(h); if (!pay(c)) { say("NOT ENOUGH MONEY"); return; } par[h].own = par[h].touched = true; par[h].inv = c; tally(); say("BOUGHT"); saveGame(); }
void doRaze(int h) { Parcel &p = par[h]; float c = razeCost(h); if (!pay(c)) { say("NOT ENOUGH MONEY"); return; } p.inv += c; dropCars(h); p.home = 0; p.st = RAZE; p.pr = 0; tally(); saveGame(); }
void doSell(int h) {
  Parcel &p = par[h]; cash += valueOf(h) * 0.94f; p.own = false; p.rl = 3; double a = -creditLeft();
  double v = 0; for (int i = 0; i < NL; i++) if (headOf[i] == i && par[i].own) v += valueOf(i);
  a = min(debt, max(0.0, debt - v * 0.68)); a = min(a, max(0.0, cash)); debt -= a; cash -= a; tally(); say("SOLD"); saveGame();
}
void doBuild() {
  Span s = sp[isp]; Plan q; float net; quoteRoi(bBt, bPk, q, net);
  if (!pay(q.cost)) { say("NOT ENOUGH MONEY"); return; }
  float inv = q.cost; for (int r = 0; r < s.rows; r++) for (int i = 0; i < s.w; i++) { int l = s.head + r * 4 + i; if (headOf[l] == l) inv += par[l].inv; }
  Parcel p = Parcel(); p.w = s.w; p.rows = s.rows; p.bt = bBt; p.pk = bPk; p.st = BUILDING; p.rl = 3; p.own = p.touched = true; p.inv = inv; statP(p);
  for (int r = 0; r < s.rows; r++) for (int i = 0; i < s.w; i++) { int l = s.head + r * 4 + i; par[l] = Parcel(); par[l].w = par[l].rows = 1; headOf[l] = s.head; }
  par[s.head] = p; sel = s.head; state = S_MAP; tally(); say("BUILDING"); saveGame();
}
void stepBiz(float dt) {
  float d = dt / DAYS; day += d;
  for (int h = 0; h < NL; h++) {
    Parcel &p = par[h]; if (headOf[h] != h || !p.own) continue;
    if (p.st == OPEN) { float r = rentMul(p.rl), t = 0.97f; t -= r > 1 ? (r - 1) * 1.5f : (r - 1) * 0.15f; t = constrain(t * parkCap(p.fit), 0.05f, 1.0f); p.occ += (t - p.occ) * min(1.0f, d * 3); }
    else if (p.st == RAZE) { p.pr += d / 0.12f; if (p.pr >= 1) { p.st = LAND; statP(p); say("CLEARED. TAP TO BUILD"); saveGame(); } }
    else if (p.st == BUILDING) { p.pr += d / (BT[p.bt].time * (1 + p.w * p.rows * 0.05f)); if (p.pr >= 1) { p.st = OPEN; p.occ = 0.1f; built = 1; say("OPEN FOR RENT"); saveGame(); } }
  }
  tally(); cash += (double)netYr * d;
  if (cash < 0) { double c = min(creditLeft(), -cash); cash += c; debt += c; }
  if (goal < NGOAL && goalMet(goal)) { char b[40]; snprintf(b, sizeof(b), "GOAL DONE +%s", money(GOALS[goal].pay)); cash += GOALS[goal].pay; goal++; say(b); }
}

// ---------- drawing ----------
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void textAt(const char *s, int x, int y, uint16_t col, uint8_t size = 1) { cv->setTextSize(size); cv->setTextColor(col); cv->setCursor(x, y); cv->print(s); }
void textC(const char *s, int cx, int y, uint16_t col, uint8_t size = 1) { textAt(s, cx - (int)strlen(s) * 3 * size, y, col, size); }
void textR(const char *s, int x, int y, uint16_t col) { textAt(s, x - (int)strlen(s) * 6, y, col); }
void drawBtn(const Btn &b, const char *s, uint16_t fill = 0xFFFF, uint16_t edge = C_EDGE, const char *s2 = nullptr, uint16_t ink = C_INK) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 4, fill); cv->drawRoundRect(b.x, b.y, b.w, b.h, 4, edge);
  if (s2) { textC(s, b.x + b.w / 2, b.y + b.h / 2 - 9, ink); textC(s2, b.x + b.w / 2, b.y + b.h / 2 + 2, ink); } else textC(s, b.x + b.w / 2, b.y + b.h / 2 - 4, ink);
}
int ox, oy;                      // world to screen
#define MCX (SW / 2)
int MCY = 160;
// lot meters to world pixels for one street facing half of a parcel
void halfFrame(int h, int row, Frame &F) {
  const Parcel &p = par[h]; int b = lotB(h), j = p.rows == 2 ? row : lotJ(h);
  F.W = p.w; F.f = j ? -1 : 1; F.x0 = blkX(b) + (lotI(h) + (j ? p.w : 0)) * LW; F.y0 = blkY(b) + (j ? BHP : 0);
}
#define PM 0.75f
#define PV 0.722f
void mrect(const Frame &F, float u0, float v0, float u1, float v1, int &x, int &y, int &w, int &h) {
  int a = F.x0 + F.f * (int)roundf(u0 * PM) + ox, b = F.x0 + F.f * (int)roundf(u1 * PM) + ox, c = F.y0 + F.f * (int)roundf(v0 * PV) + oy, d = F.y0 + F.f * (int)roundf(v1 * PV) + oy;
  x = min(a, b); w = abs(b - a); y = min(c, d); h = abs(d - c);
}
void quad(int x0, int y0, int x1, int y1, int x2, int y2, int x3, int y3, uint16_t fill, uint16_t edge) {
  cv->fillTriangle(x0, y0, x1, y1, x2, y2, fill); cv->fillTriangle(x0, y0, x2, y2, x3, y3, fill);
  cv->drawLine(x0, y0, x3, y3, edge); cv->drawLine(x1, y1, x2, y2, edge);
}
// a block with height, leaning away from the middle of the view like the browser version
void box(int x, int y, int w, int h, float h0, float h1, int floors, uint16_t edge, uint16_t wall, uint16_t roof) {
  float a = h0 / 240, b = h1 / 240; int X1 = x + w, Y1 = y + h;
  #define UPX(q, k) ((int)roundf((q) + ((q) - MCX) * (k)))
  #define UPY(q, k) ((int)roundf((q) + ((q) - MCY) * (k)))
  int lx = UPX(x, a), rx = UPX(X1, a), ty = UPY(y, a), by = UPY(Y1, a), Lx = UPX(x, b), Rx = UPX(X1, b), Ty = UPY(y, b), By = UPY(Y1, b);
  if (Lx > lx) quad(lx, ty, lx, by, Lx, By, Lx, Ty, wall, edge);
  if (Rx < rx) quad(rx, ty, rx, by, Rx, By, Rx, Ty, wall, edge);
  if (Ty > ty) quad(lx, ty, rx, ty, Rx, Ty, Lx, Ty, wall, edge);
  if (By < by) quad(lx, by, rx, by, Rx, By, Lx, By, wall, edge);
  if (floors > 1 && h1 - h0 > 5) for (int f = 1; f < floors; f += floors > 8 ? 3 : 1) {
    float k = (h0 + (h1 - h0) * f / floors) / 240; int Fx = UPX(x, k), Gx = UPX(X1, k), Fy = UPY(y, k), Gy = UPY(Y1, k);
    if (Lx > lx) cv->drawFastVLine(Fx, Fy, Gy - Fy, edge);
    if (Rx < rx) cv->drawFastVLine(Gx, Fy, Gy - Fy, edge);
    if (Ty > ty) cv->drawFastHLine(Fx, Fy, Gx - Fx, edge);
    if (By < by) cv->drawFastHLine(Fx, Gy, Gx - Fx, edge);
  }
  cv->fillRect(Lx, Ty, Rx - Lx, By - Ty, roof); cv->drawRect(Lx, Ty, Rx - Lx + 1, By - Ty + 1, edge);
}
void drawSite(int h) {
  const Parcel &p = par[h]; int x, y, w, hh;
  for (int r = 0; r < p.rows; r++) {
    Frame F; halfFrame(h, r, F); float W = F.W * M;
    if (p.own) { mrect(F, 0, 0, W, 36, x, y, w, hh); cv->fillRect(x, y, w, hh, C_ORGL); }
    if (p.st == OPEN) {
      bool hid = p.pk >= UNDER; float ve = hid ? (p.pk == GARAGE ? 18 : p.pk == UNDER ? 10 : 16) : 33;
      mrect(F, W - 9.3f, -3, W - 2.6f, ve, x, y, w, hh); cv->fillRect(x, y, w, hh, p.pk == DEEP && hid ? C_STALL : C_ROAD);
      if (!hid) {
        int nr = ownedOld(p) ? p.stalls : F.W * 8, nf = ownedOld(p) ? 0 : F.W * 8 - 4, tot = nr + nf, on = p.stalls ? (int)(tot * (long)p.home / p.stalls) : 0;
        float uu = W - nr * 3; mrect(F, uu, 19, W, 34, x, y, w, hh); cv->fillRect(x, y, w, hh, C_ROAD);
        if (nf) { mrect(F, 1, 16.5f, W - 8, 34, x, y, w, hh); cv->fillRect(x, y, w, hh, C_ROAD); }
        for (int i = 0; i < tot; i++) {   // stalls fill in a scattered order
          bool back = i < nr; float u = back ? W - 2 - i * 3 : W - 13 - (i - nr) * 3;
          mrect(F, u - 1.4f, back ? 28 : 16.5f, u + 1.4f, back ? 34 : 21.5f, x, y, w, hh);
          if ((i * 7 + h) % tot < on && p.pk == SURF) { cv->fillRect(x, y, 2, hh, CARC[(i * 5 + h) % 7]); } else cv->drawFastVLine(x, y, hh, C_STALL);
        }
        if (p.pk == COVER) { mrect(F, uu, 28, W, 34.5f, x, y, w, hh); cv->fillRect(x, y, w, hh, C_PANEL); cv->drawRect(x, y, w, hh, p.own ? C_ORG : C_BRN); if (nf) { mrect(F, 1, 16.5f, W - 9, 22, x, y, w, hh); cv->fillRect(x, y, w, hh, C_PANEL); cv->drawRect(x, y, w, hh, p.own ? C_ORG : C_BRN); } }
      }
    } else { mrect(F, 1, 1, W - 1, 35, x, y, w, hh); for (int k = 3; k < w; k += 5) cv->drawLine(x + k, y, x + max(0, k - 5), y + hh, p.st == BUILDING ? C_AMB : C_STALL); }
  }
  int X = blkX(lotB(h)) + lotI(h) * LW + ox, Y = blkY(lotB(h)) + (p.rows == 2 ? 0 : lotJ(h) * LH) + oy;
  cv->drawRect(X, Y, p.w * LW, p.rows * LH, p.own ? C_ORG : HEXC(0xD8CDBB));
}
void drawTall(int h) {
  const Parcel &p = par[h]; if (p.st == LAND) return;
  float g = p.st == OPEN ? 1 : p.st == BUILDING ? p.pr : 1 - p.pr; uint16_t c = h == sel ? C_BLUE : p.st != OPEN ? C_AMB : p.own ? C_ORG : C_BRN;
  for (int r = 0; r < p.rows; r++) {
    Frame F; halfFrame(h, r, F); int x, y, w, hh; float W = F.W * M;
    if (p.pk == GARAGE) {
      float z = 3 * p.lv * g; mrect(F, 1, 17.5f, W - 1, 35, x, y, w, hh); box(x, y, w, hh, 0, z, p.lv, C_SOFT, HEXC(0xDEDBD1), HEXC(0xF4F1E8));
      if (p.st == OPEN && p.stalls) { float k = z / 240; int n = F.W * 5, on = n * 2 * (long)p.home / p.stalls; for (int i = 0; i < n * 2; i++) if ((i * 7 + h) % (n * 2) < on) cv->fillRect(UPX(x + 2 + (i % n) * 3, k), UPY(y + (i < n ? 2 : hh - 5), k), 2, 4, CARC[(i * 5 + h) % 7]); }
    }
    RectM R[4]; int n = footprints(p.bt, p.pk, F.W, R); float lift = p.pk == UNDER ? 3.2f : 0;
    if (lift && g > 0.2f) { mrect(F, 1, 9, W - 1, 30, x, y, w, hh); box(x, y, w, hh, 0, lift, 1, C_SOFT, HEXC(0xDEDBD1), HEXC(0xDEDBD1)); }
    for (int i = 0; i < n; i++) {
      mrect(F, R[i].u0, R[i].v0, R[i].u1, R[i].v1, x, y, w, hh); int fl = max(1, (int)roundf(BT[p.bt].floors * g)); float top = lift + fl * 3.2f, k = top / 240;
      box(x, y, w, hh, lift, top, fl, c, p.own ? C_WALL : C_WALK, p.st != OPEN ? HEXC(0xFFF0CC) : p.own ? HEXC(0xFDF0E3) : C_OLD);
      int rx = UPX(x, k), ry = UPY(y, k), rr = UPX(x + w, k), rb = UPY(y + hh, k);
      if (ownedOld(p)) cv->drawFastVLine((rx + rr) / 2, ry, rb - ry, c); else for (int q = rx + 4; q < rr - 4; q += 6) cv->drawRect(q, (ry + rb) / 2 - 1, 3, 3, c);
    }
  }
}
void carPos(const Car &c, float &x, float &y, bool &vert) {
  if (c.st == 1) { lanePos(c.lane, c.s, x, y); vert = c.lane & 1; return; }
  if (c.st == 2) {
    float ax, ay, bx, by; lanePos(c.lane, laneLen(c.lane), ax, ay); lanePos(c.next, 0, bx, by); float t = c.s / c.len, q = 1 - t;
    bool st = (c.lane & 3) == (c.next & 3); float mx = st ? (ax + bx) / 2 : (c.lane & 1) ? ax : bx, my = st ? (ay + by) / 2 : (c.lane & 1) ? by : ay;
    x = q * q * ax + 2 * q * t * mx + t * t * bx; y = q * q * ay + 2 * q * t * my + t * t * by; vert = (t < 0.5f ? c.lane : c.next) & 1; return;
  }
  // between the street and a stall: straight in off the lane, then along the aisle
  float lx, ly; lanePos(c.lane, c.ts, lx, ly); float f = (c.lane & 3) == 0 ? 1 : -1, d = c.st == 3 ? c.s : c.len - c.s, side = c.st == 3 ? -1 : 1;
  vert = d < 17; x = lx + f * side * 1.2f; y = ly + f * min(d, 17.0f); if (d > 17) x -= f * (d - 17);
}
int camTop() { return HUD; }
int camBot() { return sel >= 0 ? 212 : 302; }
void drawMap() {
  MCY = (camTop() + camBot()) / 2;
  carX = constrain(carX, 60.0f, WW - 60.0f); carY = constrain(carY, 60.0f, WH - 60.0f);
  ox = MCX - (int)carX; oy = MCY - (int)carY;
  cv->fillScreen(C_BG);
  for (int i = 0; i <= NX; i++) { int x = i * PXB + ox; if (x < SW && x + RD > 0) cv->fillRect(x, oy, RD, WH, C_WALK); }
  for (int j = 0; j <= NY; j++) { int y = j * PYB + oy; if (y < SH && y + RD > 0) cv->fillRect(ox, y, WW, RD, C_WALK); }
  for (int i = 0; i <= NX; i++) { int x = i * PXB + ox; if (x < SW && x + RD > 0) cv->fillRect(x + 1, oy + 1, RD - 2, WH - 2, C_ROAD); }
  for (int j = 0; j <= NY; j++) { int y = j * PYB + oy; if (y < SH && y + RD > 0) cv->fillRect(ox + 1, y + 1, WW - 2, RD - 2, C_ROAD); }
  for (int b = 0; b < NB; b++) {   // curbs and yellow center lines
    int x = blkX(b) + ox, y = blkY(b) + oy; if (x > SW + 12 || y > SH + 12 || x + BWP < -12 || y + BHP < -12) continue;
    cv->drawRect(x - 1, y - 1, BWP + 2, BHP + 2, C_SOFT); cv->fillRect(x, y, BWP, BHP, C_BG);
    for (int q = 2; q < BWP - 3; q += 8) { cv->drawFastHLine(x + q, y - RD / 2, 4, C_YEL); if (b / NX == NY - 1) cv->drawFastHLine(x + q, y + BHP + RD / 2 - 1, 4, C_YEL); }
    for (int q = 2; q < BHP - 3; q += 8) { cv->drawFastVLine(x - RD / 2, y + q, 4, C_YEL); if (b % NX == NX - 1) cv->drawFastVLine(x + BWP + RD / 2 - 1, y + q, 4, C_YEL); }
  }
  static uint8_t vis[NL]; static int16_t key[NL]; int n = 0;
  for (int h = 0; h < NL; h++) {
    if (headOf[h] != h) continue;
    int x = blkX(lotB(h)) + lotI(h) * LW + ox, y = blkY(lotB(h)) + (par[h].rows == 2 ? 0 : lotJ(h) * LH) + oy, w = par[h].w * LW, q = par[h].rows * LH;
    if (x > SW + 30 || y > SH + 30 || x + w < -30 || y + q < -30) continue;
    drawSite(h); int d = abs(x + w / 2 - MCX) + abs(y + q / 2 - MCY), k = n++;
    while (k > 0 && key[k - 1] < d) { key[k] = key[k - 1]; vis[k] = vis[k - 1]; k--; }
    key[k] = d; vis[k] = h;
  }
  for (const Car &c : car) {
    if (!c.st) continue; float x, y; bool v; carPos(c, x, y, v); int X = (int)roundf(x) + ox, Y = (int)roundf(y) + oy;
    if (X < -4 || Y < -4 || X > SW + 4 || Y > SH + 4) continue;
    if (v) cv->fillRect(X - 1, Y - 2, 3, 5, c.col), cv->drawPixel(X, Y, 0xFFFF); else cv->fillRect(X - 2, Y - 1, 5, 3, c.col), cv->drawPixel(X, Y, 0xFFFF);
  }
  for (int i = 0; i < n; i++) drawTall(vis[i]);
  if (sel >= 0) { const Parcel &p = par[sel]; int X = blkX(lotB(sel)) + lotI(sel) * LW + ox, Y = blkY(lotB(sel)) + (p.rows == 2 ? 0 : lotJ(sel) * LH) + oy; cv->drawRect(X, Y, p.w * LW, p.rows * LH, C_BLUE); cv->drawRect(X - 1, Y - 1, p.w * LW + 2, p.rows * LH + 2, C_BLUE); }
}
Btn bSpd = { 110, 2, 28, 22 }, bPause = { 141, 2, 29, 22 };
void drawHud() {
  cv->fillRect(0, 0, SW, HUD, C_PANEL); cv->drawFastHLine(0, HUD, SW, C_EDGE); char b[40];
  textAt(money(cash), 4, 4, C_INK); snprintf(b, sizeof(b), "%s%s/YR", netYr >= 0 ? "+" : "", money(netYr)); textAt(b, 4, 15, netYr >= 0 ? C_GRN : C_RED);
  snprintf(b, sizeof(b), "Y%d", 1 + (int)day); textR(b, 106, 4, C_SOFT);
  snprintf(b, sizeof(b), "X%d", speedX); drawBtn(bSpd, b, speedX > 1 ? C_BLUL : 0xFFFF); drawBtn(bPause, "II");
}
void drawFoot() {   // the goal line when nothing is selected
  if (millis() < msgUntil || goal < NGOAL) {
    char b[40]; if (millis() < msgUntil) strcpy(b, msgBuf); else snprintf(b, sizeof(b), "NEXT: %s", GOALS[goal].t);
    int w = strlen(b) * 6 + 8, y = sel >= 0 ? 30 : 303; cv->fillRoundRect(2, y, w, 14, 3, C_YEL); cv->drawRoundRect(2, y, w, 14, 3, C_AMB); textAt(b, 6, y + 3, C_INK);
  }
  if (sel < 0) { char b[16]; snprintf(b, sizeof(b), "%dU", units); int w = strlen(b) * 6 + 6; if (2 + 8 + 6 * 24 + w < SW || true) { cv->fillRoundRect(SW - w - 2, 29, w, 12, 3, C_PANEL); cv->drawRoundRect(SW - w - 2, 29, w, 12, 3, C_EDGE); textAt(b, SW - w + 1, 31, C_INK); } }
}
Btn b1 = { 3, 280, 53, 37 }, b2 = { 59, 280, 54, 37 }, b3 = { 116, 280, 53, 37 }, bX = { 140, 214, 30, 24 }, bWide = { 3, 280, 166, 37 }, rMinus = { 3, 250, 40, 27 }, rPlus = { 129, 250, 40, 27 };
void line(const char *k, const char *v, int y, uint16_t c = C_INK) { textAt(k, 5, y, C_SOFT); textR(v, 136, y, c); }
void drawPanel() {
  const Parcel &p = par[sel]; char b[40]; double pw = power();
  cv->fillRect(0, 211, SW, SH - 211, C_PANEL); cv->drawFastHLine(0, 211, SW, C_EDGE);
  if (p.st == OPEN) {
    textAt(BT[p.bt].name, 5, 216, C_ORG); drawBtn(bX, "X");
    snprintf(b, sizeof(b), "%d UNITS  %d%% FULL", p.units, (int)(p.occ * 100 + 0.5f)); textAt(b, 5, 228, p.occ < 0.7f ? C_RED : C_INK);
    snprintf(b, sizeof(b), "PARK %d NEEDS %d", p.stalls, (int)ceilf(p.units * 1.1f)); textAt(b, 5, 239, p.fit < 1 ? C_RED : C_INK);
    if (p.own) {
      drawBtn(rMinus, "-"); drawBtn(rPlus, "+"); snprintf(b, sizeof(b), "RENT $%d", (int)(BT[p.bt].rent * rentMul(p.rl) * PK[p.pk].bonus)); textC(b, 86, 253, C_INK); snprintf(b, sizeof(b), "%s/YR", money(parNet(sel))); textC(b, 86, 265, C_GRN);
      Btn L = { 3, 280, 81, 37 }, Rr = { 88, 280, 81, 37 }; drawBtn(L, p.sure ? "TAP AGAIN" : "BULLDOZE", 0xFFFF, C_RED, money(razeCost(sel)), C_RED); drawBtn(Rr, own < 2 ? "ONLY ONE" : "SELL", 0xFFFF, C_EDGE, own < 2 ? "" : money(valueOf(sel) * 0.94f), own < 2 ? C_EDGE : C_INK);
    } else {
      float c = priceOf(sel); snprintf(b, sizeof(b), "ROI %.1f%%  %s/YR", parNet(sel) / c * 100, money(parNet(sel))); textAt(b, 5, 252, C_GRN);
      snprintf(b, sizeof(b), "YOU CAN SPEND %s", money(pw)); textAt(b, 5, 265, pw < c ? C_RED : C_INK); snprintf(b, sizeof(b), "BUY %s", money(c)); drawBtn(bWide, b, pw < c ? C_PANEL : C_YEL, C_AMB);
    }
  } else {
    textAt(p.st == LAND ? "EMPTY LOT" : p.st == RAZE ? "BULLDOZING" : BT[p.bt].name, 5, 216, C_ORG); drawBtn(bX, "X");
    if (p.st == LAND) { textAt("CLEAR THE LOTS NEXT", 5, 244, C_SOFT); textAt("DOOR TO BUILD WIDER", 5, 255, C_SOFT); drawBtn(bWide, "BUILD HERE", C_YEL, C_AMB); }
    else { snprintf(b, sizeof(b), "%d%% DONE", (int)(p.pr * 100)); textAt(b, 5, 230, C_INK); if (p.st == BUILDING) { snprintf(b, sizeof(b), "%d UNITS COMING", p.units); textAt(b, 5, 242, C_INK); } cv->drawRect(5, 262, 162, 12, C_EDGE); cv->fillRect(6, 263, (int)(160 * p.pr), 10, C_AMB); }
  }
}
const int RY[3] = { 34, 84, 134 };
void drawBuild() {
  cv->fillScreen(C_PANEL); drawHud(); char b[40]; Plan q; float net; const Span &s = sp[isp]; float r = quoteRoi(bBt, bPk, q, net); double pw = power();
  const char *lab[3] = { "LAND", "BUILDING", "PARKING" };
  for (int i = 0; i < 3; i++) {
    textC(lab[i], 86, RY[i], C_SOFT); Btn l = { 3, RY[i] + 10, 38, 34 }, m = { 43, RY[i] + 10, 86, 34 }, rr = { 131, RY[i] + 10, 38, 34 }; drawBtn(l, "<"); drawBtn(rr, ">");
    if (i == 0) { snprintf(b, sizeof(b), "%d LOT%s", s.w * s.rows, s.w * s.rows > 1 ? "S" : ""); drawBtn(m, s.w * s.rows == 8 ? "WHOLE BLOCK" : b, C_ORGL, C_ORG, s.rows == 2 ? "STREET TO ST" : nullptr); }
    else if (i == 1) { snprintf(b, sizeof(b), "%d FLOORS", BT[bBt].floors); drawBtn(m, BT[bBt].name, C_ORGL, C_ORG, b); }
    else { if (q.levels > 1) snprintf(b, sizeof(b), "%d LEVELS", q.levels); drawBtn(m, PK[bPk].name, C_ORGL, C_ORG, q.levels > 1 ? b : nullptr); }
  }
  int y = 184; snprintf(b, sizeof(b), "%d", q.units); textAt("UNITS", 5, y, C_SOFT); textR(b, 167, y, C_INK);
  snprintf(b, sizeof(b), "%d NEEDS %d", q.stalls, q.need); textAt("PARKING", 5, y + 13, C_SOFT); textR(b, 167, y + 13, q.fit < 1 ? C_RED : C_GRN);
  textAt("NET A YEAR", 5, y + 26, C_SOFT); textR(money(net), 167, y + 26, C_INK); snprintf(b, sizeof(b), "%.1f%%", r * 100); textAt("ROI", 5, y + 39, C_SOFT); textR(b, 167, y + 39, C_INK);
  textAt("CAN SPEND", 5, y + 52, C_SOFT); textR(money(pw), 167, y + 52, pw < q.cost ? C_RED : C_INK);
  int nb = NBT; for (int i = LOWR; i < NBT; i++) if (peak < BT[i].unlock) { nb = i; break; } int np = NPK; for (int i = 0; i < NPK; i++) if (peak < PK[i].unlock) { np = i; break; }
  if (millis() < msgUntil) textC(msgBuf, 86, 260, C_RED);
  else if (nb < NBT && (np >= NPK || BT[nb].unlock <= PK[np].unlock)) { snprintf(b, sizeof(b), "%s AT %d UNITS", BT[nb].name, BT[nb].unlock); textC(b, 86, 260, C_SOFT); }
  else if (np < NPK) { snprintf(b, sizeof(b), "%s AT %d UNITS", PK[np].name, PK[np].unlock); textC(b, 86, 260, C_SOFT); }
  Btn bk = { 3, 276, 50, 41 }, go = { 56, 276, 113, 41 }; drawBtn(bk, "BACK"); drawBtn(go, "BUILD", pw < q.cost ? C_PANEL : C_YEL, C_AMB, money(q.cost));
}
void tapBuild(int x, int y) {
  if (y >= 272) { if (x < 55) state = S_MAP; else doBuild(); return; }
  for (int i = 0; i < 3; i++) if (y >= RY[i] + 4 && y < RY[i] + 48 && (x < 43 || x > 129)) {
    int d = x < 43 ? -1 : 1;
    if (i == 0) { isp = (isp + d + nsp) % nsp; if (!canB(bBt)) pickBest(); }
    else if (i == 1) { do bBt = LOWR + (bBt - LOWR + d + (NBT - LOWR)) % (NBT - LOWR); while (!canB(bBt)); float br = -1; Plan q; float n; for (int k = 0; k < NPK; k++) if (peak >= PK[k].unlock) { float r = quoteRoi(bBt, k, q, n); if (r > br) { br = r; bPk = k; } } }
    else do bPk = (bPk + d + NPK) % NPK; while (peak < PK[bPk].unlock);
    return;
  }
}
Btn pRes = { 16, 120, 140, 34 }, pPay = { 16, 160, 140, 34 }, pNew = { 16, 200, 140, 34 }, pSc = { 16, 240, 140, 34 }, pDeck = { 16, 280, 140, 34 };
void drawPause() {
  cv->fillScreen(C_BG); char b[40]; textC("APARTMENT COMPLEX", 86, 8, C_ORG); textC("MICRO", 86, 20, C_ORG, 2);
  snprintf(b, sizeof(b), "%d UNITS", units); textC(b, 86, 44, C_INK); snprintf(b, sizeof(b), "%.0f AN ACRE  ROI %.1f%%", lotsOwned ? units / (lotsOwned * ACRE) : 0, roi * 100); textC(b, 86, 57, C_INK);
  snprintf(b, sizeof(b), "DEBT %s AT 6.5%%", money(debt)); textC(b, 86, 70, C_INK); snprintf(b, sizeof(b), "CAN BORROW %s", money(creditLeft())); textC(b, 86, 83, C_INK); snprintf(b, sizeof(b), "GOALS %d OF %d", goal, NGOAL); textC(b, 86, 96, C_INK);
  drawBtn(pRes, "KEEP PLAYING", C_YEL, C_AMB); drawBtn(pPay, "PAY DOWN DEBT"); drawBtn(pNew, sureNew ? "TAP AGAIN" : "NEW CITY", 0xFFFF, C_RED, sureNew ? "SCORE IS SAVED" : nullptr, C_RED); drawBtn(pSc, "HIGH SCORES"); if (onDeck) drawBtn(pDeck, "DECK MENU");
}
void drawScores() {
  cv->fillScreen(C_BG); textC("MOST UNITS", 86, 24, C_ORG, 2); char b[20];
  for (int i = 0; i < scores.count; i++) { uint16_t c = i == newRank ? C_RED : C_INK; textAt(scores.list[i].tag, 20, 70 + i * 22, c); snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score); textR(b, 152, 70 + i * 22, c); }
  if (!scores.count) { textC("NONE YET", 86, 80, C_SOFT); textC("START A NEW CITY", 86, 96, C_SOFT); textC("TO BANK A SCORE", 86, 108, C_SOFT); }
  if (millis() / 500 % 2) textC("TAP TO GO BACK", 86, 280, C_INK);
}
void drawIntro() {
  drawMap(); cv->fillRoundRect(8, 60, 156, 200, 6, C_PANEL); cv->drawRoundRect(8, 60, 156, 200, 6, C_EDGE); cv->fillRect(14, 260, 144, 3, C_STALL);
  textC("APARTMENT", 86, 72, C_ORG, 2); textC("COMPLEX", 86, 90, C_ORG, 2); textC("MICRO", 86, 110, C_INK);
  const char *t[6] = { "YOU OWN ONE DUPLEX.", "BUY, BULLDOZE, JOIN", "LOTS, BUILD BIGGER.", "NO PARKING MEANS", "NO RENTERS. DRAG TO", "MOVE, TAP A LOT." };
  for (int i = 0; i < 6; i++) textC(t[i], 86, 130 + i * 12, C_INK);
  Btn g = { 22, 212, 128, 38 }; drawBtn(g, "PLAY", C_YEL, C_AMB);
}

// ---------- Dick Deck ----------
uint32_t bootHeldSince = 0;
void deckInit() {
  const esp_partition_t *fac = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
  const esp_partition_t *run = esp_ota_get_running_partition();
  if (!fac || !run || run == fac) return;
  onDeck = true;
  if (esp_ota_get_boot_partition() != fac) esp_ota_set_boot_partition(fac);
}
void toMenu() { cv->fillScreen(0xFFFF); cv->flush(); delay(100); ESP.restart(); }
void deckPoll() {
  if (!onDeck) return;
  if (digitalRead(PIN_BOOT) == LOW) {
    if (bootHeldSince == 0) bootHeldSince = millis();
    else if (millis() - bootHeldSince > 3000) toMenu();
  } else bootHeldSince = 0;
}



void mapTap(int x, int y) {
  if (y <= HUD + 2) {
    if (x >= 139) { state = S_PAUSE; sureNew = false; saveGame(); }
    else if (x >= 106) speedX = speedX == 1 ? 3 : speedX == 3 ? 8 : 1;
    return;
  }
  if (sel >= 0 && y >= 211) {
    Parcel &p = par[sel];
    if (x >= 136 && y < 242) { p.sure = false; sel = -1; return; }
    if (p.st == OPEN && p.own) {
      if (y >= 247 && y < 278) { if (x < 46 && p.rl > 0) p.rl--; else if (x > 126 && p.rl < 7) p.rl++; tally(); }
      else if (y >= 278) { if (x < 86) { if (p.sure) { p.sure = false; doRaze(sel); } else p.sure = true; } else if (own > 1) { doSell(sel); sel = -1; } }
    } else if (p.st == OPEN) { if (y >= 276) doBuy(sel); }
    else if (p.st == LAND && y >= 276) openBuild(sel);
    return;
  }
  int wx = x - ox, wy = y - oy, old = sel; sel = -1; if (old >= 0) par[old].sure = false;
  if (wx < RD || wy < RD) return; int c = (wx - RD) / PXB, r = (wy - RD) / PYB, lx = (wx - RD) % PXB / LW, ly = (wy - RD) % PYB / LH;
  if (c >= NX || r >= NY || lx > 3 || ly > 1) return;
  sel = headOf[(r * NX + c) * 8 + ly * 4 + lx]; if (old < 0) carY = carY + (wy - carY) * 0.5f;
}
void doTap(int x, int y) {
  if (state == S_INTRO) state = S_MAP;
  else if (state == S_MAP) mapTap(x, y);
  else if (state == S_BUILD) { if (y <= HUD) return; tapBuild(x, y); }
  else if (state == S_SCORES) { state = S_PAUSE; newRank = -1; }
  else if (inBtn(pRes, x, y)) state = S_MAP;
  else if (inBtn(pPay, x, y)) { double a = min(debt, max(0.0, cash)); debt -= a; cash -= a; tally(); saveGame(); }
  else if (inBtn(pNew, x, y)) { if (!sureNew) sureNew = true; else { sureNew = false; newRank = scores.add(units); newCity(); saveGame(); state = newRank >= 0 ? S_SCORES : S_MAP; } }
  else if (inBtn(pSc, x, y)) state = S_SCORES;
  else if (onDeck && inBtn(pDeck, x, y)) { saveGame(); toMenu(); }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  bus = new Arduino_ESP32SPI(PIN_DC, PIN_CS, PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED);
  panel = new Arduino_ST7789(bus, PIN_RST, 0, false, SW, SH, 34, 0, 34, 0);
  panel->begin(40000000);
  jd9853Init();
  panel->setRotation(0);
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);
  cv = new Arduino_Canvas(SW, SH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  deckInit();
  touchInit();
  randomSeed(esp_random());
  prefs.begin("aptcomplex", false);
  scores.begin(prefs);
  if (!loadGame()) newCity();
}

bool wasDown = false; int downX = 0, downY = 0, lastX = 0, lastY = 0, moved = 0;
uint32_t lastFrame = 0; float bizT = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 25) { delay(1); return; }
  float dt = min(0.1f, (now - lastFrame) / 1000.0f);
  lastFrame = now;
  touchRead();
  deckPoll();
  if (touchDown && !wasDown) { downX = lastX = touchX; downY = lastY = touchY; moved = 0; }
  else if (touchDown) {
    moved = max(moved, abs(touchX - downX) + abs(touchY - downY));
    if (moved > 8 && state == S_MAP && downY > HUD && (sel < 0 || downY < 211)) { carX -= touchX - lastX; carY -= touchY - lastY; }
    lastX = touchX; lastY = touchY;
  } else if (wasDown && moved <= 8) doTap(downX, downY);
  wasDown = touchDown;
  if (state == S_MAP) {
    float left = dt * speedX;
    while (left > 0) { float s = min(left, 0.05f); stepCars(s); trips(s); left -= s; }
    bizT += dt * speedX; if (bizT > 0.2f) { stepBiz(bizT); bizT = 0; }
    if (now - lastSave > 60000) saveGame();
    drawMap(); if (sel >= 0) drawPanel(); drawHud(); drawFoot();
  } else if (state == S_BUILD) drawBuild();
  else if (state == S_PAUSE) drawPause();
  else if (state == S_SCORES) drawScores();
  else drawIntro();
  cv->flush();
}
