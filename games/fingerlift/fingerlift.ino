// Finger Lifting Champion Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Port of the browser game sudosilo/2026-12-11-orange-fingerlift.
// Hold PUMP to curl the weight up, let go at full extension for the most tokens.
// Holding at the top drains stamina faster, and an empty finger sags and gets hurt.
// Tokens buy weights, strings and hand levels in the SHOP. Fingers unlock by growth milestones.
// ZONE is the Green Zone challenge: hold PUMP to keep the marker inside a moving green band.
// Green Zone time is the high score. The hand is saved in the deck's flash.
// Back to the Dick Deck menu: MENU at the top, RESET, or hold BOOT for three seconds.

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

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static inline uint16_t hex(uint32_t c) { return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF); }
static uint32_t mixc(uint32_t a, uint32_t b, float t) {
  t = constrain(t, 0.0f, 1.0f);
  int r = ((a >> 16) & 255) + (((int)((b >> 16) & 255) - (int)((a >> 16) & 255)) * t);
  int g = ((a >> 8) & 255) + (((int)((b >> 8) & 255) - (int)((a >> 8) & 255)) * t);
  int l = (a & 255) + (((int)(b & 255) - (int)(a & 255)) * t);
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)l;
}

// anatomy textbook look: parchment, ink, red and green
#define C_BG hex(0xFBF7EC)
#define C_INK hex(0x1D1A16)
#define C_SOFT hex(0x8A7F6A)
#define C_RED hex(0xA3271C)
#define C_GREEN hex(0x3F6B2A)
#define C_ZONE hex(0xCFE3BF)
#define SKIN 0xF6E7D0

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


// ---------- the game, numbers from the browser version ----------
const char *FNAME[5] = { "PINKY", "RING", "MIDDLE", "INDEX", "THUMB" };
const int FX[5] = { 48, 72, 96, 120, 0 };
const int FLEN[5] = { 58, 74, 80, 72, 56 };
const int FW[5] = { 18, 20, 21, 20, 22 };
const int UNLOCK_ORDER[5] = { 3, 2, 1, 0, 4 };

struct WeightDef { const char *name; float lb; uint32_t cost; };
const WeightDef WEIGHTS[] = {
  { "PAPERCLIP", 0.01f, 0 }, { "5 LB DUMBBELL", 5, 0 }, { "10 LB DUMBBELL", 10, 25 }, { "25 LB PLATE", 25, 100 },
  { "35 LB STEEL BLOCK", 35, 250 }, { "CAR BATTERY", 45, 500 }, { "ANVIL", 100, 1500 }, { "ENGINE BLOCK", 200, 5000 },
  { "FULL BODY HANG", 210, 10000 }
};
#define NWEIGHTS 9
struct StringDef { const char *name; float cap; uint32_t cost; };
const StringDef STRINGS[] = {
  { "SEWING THREAD", 5, 0 }, { "DENTAL FLOSS", 15, 30 }, { "SHOELACE", 40, 120 }, { "FISHING LINE", 80, 400 },
  { "BUNGEE CORD", 150, 1200 }, { "STEEL CABLE", 400, 4000 }
};
#define NSTRINGS 6

#define SAVE_MAGIC 0x464C4931
LiftSave S;

int stage(float inj) { return inj >= 100 ? 4 : inj >= 75 ? 3 : inj >= 50 ? 2 : inj >= 25 ? 1 : 0; }
const char *STAGES[5] = { "HEALTHY", "TENDON STRAIN", "PULLEY STRAIN", "SPRAIN", "JERSEY FINGER" };
float strength(int k) { return 4 + sqrtf(S.f[k].mp) * 1.2f; }
float mpCap() { return roundf(40 * powf(2, S.lvl - 1)); }
uint32_t lvlCost() { return (uint32_t)roundf(30 * powf(1.6f, S.lvl - 1)); }
float fingerMax(int k) { float m = 40 + sqrtf(S.f[k].mp) * 2; if (stage(S.f[k].injury) >= 1) m *= 0.85f; return roundf(m); }
float capLb() { return STRINGS[S.strings].cap; }
bool unlocked(int k) {
  if (k == 3) return true;
  if (k == 2) return S.lifted25;
  if (k == 1) return unlocked(2) && S.f[2].mp >= 80;
  if (k == 0) return unlocked(1) && S.f[1].mp >= 120;
  return unlocked(0) && S.f[0].mp >= 120 && S.f[3].mp >= 160;
}
const char *unlockText(int k) {
  static char b[40];
  if (k == 2) snprintf(b, sizeof(b), "LIFT 25 LB WITH INDEX");
  else if (k == 1) snprintf(b, sizeof(b), "MIDDLE GROWTH %d/80", (int)S.f[2].mp);
  else if (k == 0) snprintf(b, sizeof(b), "RING GROWTH %d/120", (int)S.f[1].mp);
  else snprintf(b, sizeof(b), "PINKY 120, INDEX 160");
  return b;
}
float pumpCost(int k, float lb) {
  float r = lb / strength(k), c = 2.5f * powf(r, 1.3f);
  if (c < 0.3f) c = 0.3f;
  if (stage(S.f[k].injury) >= 2) c *= 1.5f;
  return c;
}

void newHand() {
  memset(&S, 0, sizeof(S));
  S.magic = SAVE_MAGIC;
  S.lvl = 1;
  S.weights = 0x03;   // paperclip and 5 lb
  S.sel = 3;
  S.selW = 1;
  for (int k = 0; k < 5; k++) S.f[k].stam = fingerMax(k);
}
uint32_t lastSave = 0;
void saveHand() { prefs.putBytes("hand", &S, sizeof(S)); lastSave = millis(); }
void loadHand() {
  if (prefs.getBytesLength("hand") == sizeof(S)) prefs.getBytes("hand", &S, sizeof(S));
  if (S.magic != SAVE_MAGIC) newHand();
}

char msgBuf[48]; uint32_t msgUntil = 0; bool msgBad = false;
void say(const char *m, bool bad = false) { strncpy(msgBuf, m, sizeof(msgBuf) - 1); msgBuf[sizeof(msgBuf) - 1] = 0; msgUntil = millis() + 2600; msgBad = bad; }

float flex[5] = { 1, 1, 1, 1, 1 };

// pump state
bool holding = false;
float depth = 0, fullMs = 0, sag = 0, costNow = 0, rNow = 0;
uint32_t holdT0 = 0, fullAt = 0, lastStep = 0;
bool spentF = false;

bool canStart() {
  int k = S.sel; const WeightDef &w = WEIGHTS[S.selW];
  if (S.f[k].splint) { say("SPLINTED. LET IT HEAL", true); return false; }
  if (w.lb > capLb()) { say("THE STRING WOULD SNAP", true); return false; }
  return true;
}
void pressStart() {
  if (!canStart()) return;
  int k = S.sel; float lb = WEIGHTS[S.selW].lb;
  rNow = lb / strength(k);
  costNow = pumpCost(k, lb);
  fullMs = 650 + 350 * min(rNow, 2.0f);
  holdT0 = lastStep = millis(); fullAt = 0; sag = 0; depth = 0; spentF = false;
  holding = true;
}
void holdStep() {
  int k = S.sel; Finger &F = S.f[k];
  uint32_t t = millis();
  float dt = min(0.05f, (t - lastStep) / 1000.0f); lastStep = t;
  float raw = min(1.0f, (t - holdT0) / fullMs);
  if (raw >= 1 && !fullAt) fullAt = t;
  float d = max(0.0f, raw - sag);
  float held = fullAt ? (t - fullAt) / 1000.0f : 0, esc = 1 + held * 0.6f;
  bool spent = false;
  if (d > 0.2f) {
    F.stam -= costNow * 0.7f * (0.4f + 0.6f * d) * esc * dt;
    if (F.stam <= 0) { F.stam = 0; spent = true; F.injury += 3 * max(0.5f, rNow) * dt; }
  }
  if (spent) spentF = true;
  if (spentF) sag = min(raw, sag + dt * 0.7f);
  depth = d;
  flex[k] = 1 - 0.45f * d;
}
void resolvePump(float d) {
  int k = S.sel; Finger &F = S.f[k]; const WeightDef &w = WEIGHTS[S.selW];
  bool full = d >= 0.98f;
  float cost = costNow * (0.3f + 0.7f * d);
  float mpGain = (w.lb / 5.0f) * d; if (full) mpGain *= 1.2f;
  bool injured = false;
  if (F.stam < cost) { F.injury += (6 * max(0.5f, rNow) + 3) * d; injured = true; F.stam = 0; } else F.stam -= cost;
  if (rNow > 2) { F.injury += 2 * (rNow - 2) * d; injured = true; }
  bool plateau = F.mp >= mpCap();
  F.mp = min(mpCap(), F.mp + mpGain);
  if (full) { S.fullReps++; if (k == 3 && w.lb >= 25 && !S.lifted25) { S.lifted25 = 1; } }
  if (F.injury >= 100 && !F.splint) { F.splint = 300; F.injury = 100; say("POP. JERSEY FINGER. SPLINT", true); saveHand(); return; }
  float tok = 0;
  if (w.lb < strength(k) * 0.15f && w.lb < 1) { say("TOO LIGHT. NO TOKEN", true); saveHand(); return; }
  tok = 1 + floorf(w.lb / 10);
  if (!full) tok *= d * 0.7f;
  S.tokens += tok;
  char b[48];
  if (injured) snprintf(b, sizeof(b), "+%.1f  OUCH, THAT HURT", tok);
  else if (plateau) snprintf(b, sizeof(b), "+%.1f  PLATEAU, LEVEL UP", tok);
  else if (full) snprintf(b, sizeof(b), "+%.1f  FULL REP", tok);
  else snprintf(b, sizeof(b), "+%.1f  PARTIAL %d%%", tok, (int)(d * 100));
  say(b, injured);
  saveHand();
}
void pressEnd() {
  if (!holding) return;
  holding = false;
  float d = depth;
  if (d < 0.15f) { say("BARELY MOVED IT. NO REP", true); return; }
  resolvePump(d);
}

// ---------- Green Zone ----------
struct Chal { bool on; float h, v, t, inT, outT, zc, zw, r, cost; bool started, inside; uint32_t last; } C;
uint8_t state = 0;   // 0 gym, 1 shop, 2 zone, 3 zone results
int newRank = -1; float lastSecs = 0; float lastTok = 0;

void startZone() {
  int k = S.sel; const WeightDef &w = WEIGHTS[S.selW];
  if (w.lb > capLb()) { say("THE STRING WOULD SNAP", true); return; }
  if (S.f[k].splint) { say("SPLINTED. LET IT HEAL", true); return; }
  if (S.f[k].stam < fingerMax(k) * 0.3f) { say("REST IT. NEEDS 30% STAMINA", true); return; }
  memset(&C, 0, sizeof(C));
  C.on = true; C.zc = 0.6f; C.zw = 0.15f;
  C.r = w.lb / strength(k); C.cost = pumpCost(k, w.lb); C.last = millis();
  state = 2;
  say("GET INTO THE BAND");
}
void endZone() {
  int k = S.sel; const WeightDef &w = WEIGHTS[S.selW];
  C.on = false; flex[k] = 1;
  float secs = roundf(C.inT * 10) / 10;
  float per = 1 + floorf(w.lb / 10);
  float tok = roundf(secs * per * 0.8f);
  float gain = secs * (w.lb / 5) * 0.5f;
  S.f[k].mp = min(mpCap(), S.f[k].mp + gain);
  if (S.f[k].injury >= 100 && !S.f[k].splint) { S.f[k].splint = 300; S.f[k].injury = 100; }
  bool rec = (uint32_t)(secs * 10) > scores.best() && secs > 0;
  if (rec) tok += roundf(secs * per * 2);
  S.tokens += tok;
  lastSecs = secs; lastTok = tok;
  newRank = secs > 0 ? scores.add((uint32_t)(secs * 10)) : -1;
  saveHand();
  state = 3;
}
void zoneStep(bool press) {
  int k = S.sel; Finger &F = S.f[k];
  uint32_t t = millis();
  float dt = min(0.05f, (t - C.last) / 1000.0f); C.last = t; C.t += dt;
  float frac = F.stam / fingerMax(k);
  float G = 1.5f, A = 4.2f * (0.3f + 0.7f * max(0.0f, frac)) / max(0.7f, C.r);
  float acc = press ? A - G : -G;
  C.v += acc * dt; C.v -= C.v * 1.8f * dt; C.h += C.v * dt;
  if (C.h <= 0) { C.h = 0; if (C.v < 0) C.v = 0; }
  if (C.h >= 1) { C.h = 1; if (C.v > 0) C.v = 0; }
  if (press) {
    if (F.stam > 0) F.stam = max(0.0f, F.stam - C.cost * 1.3f * 0.7f * dt);
    else F.injury += 4 * max(0.5f, C.r) * dt;
  }
  float p = min(1.0f, C.inT / 60);
  C.zc = 0.58f + 0.22f * sinf(C.t * 0.6f) + 0.08f * sinf(C.t * 1.7f);
  C.zw = 0.15f - 0.08f * p;
  C.inside = fabsf(C.h - C.zc) <= C.zw;
  if (C.inside) { C.started = true; C.inT += dt; C.outT = 0; } else if (C.started) C.outT += dt;
  flex[k] = 1 - 0.45f * C.h;
  if (C.started && C.outT > 3) { endZone(); return; }
  if (!C.started && C.t > 8) { endZone(); return; }
  if (F.injury >= 100) endZone();
}

// stamina comes back, injuries fade, splints count down
void restTick(float dt) {
  for (int k = 0; k < 5; k++) {
    Finger &F = S.f[k];
    if (F.splint) continue;
    bool working = (holding && k == S.sel && depth > 0.2f) || (state == 2 && k == S.sel);
    float m = fingerMax(k);
    if (!working && F.stam < m) F.stam = min(m, F.stam + 1.5f * dt);
    if (F.stam > m) F.stam = m;
    if (F.injury > 0 && F.injury < 100) F.injury = max(0.0f, F.injury - 0.05f * dt);
  }
}
uint32_t lastSec = 0;
void secondTick() {
  for (int k = 0; k < 5; k++) {
    Finger &F = S.f[k];
    if (F.splint) { F.splint--; if (!F.splint) { F.injury = 40; F.stam = fingerMax(k) * 0.5f; say("SPLINT OFF"); } }
  }
}

// ---------- drawing ----------
Btn bMenu = { 112, 4, 56, 20 };
Btn bFing = { 4, 256, 39, 24 }, bLb = { 47, 256, 39, 24 }, bShop = { 90, 256, 39, 24 }, bZone = { 133, 256, 35, 24 };
Btn bPump = { 4, 284, 164, 32 };

bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s, uint16_t fill = 0xFFFF) {
  cv->fillRect(b.x, b.y, b.w, b.h, fill);
  cv->drawRect(b.x, b.y, b.w, b.h, C_INK);
  int w = strlen(s) * 6;
  cv->setTextSize(1);
  cv->setTextColor(C_INK);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}
void textAt(const char *s, int x, int y, uint16_t col) { cv->setTextSize(1); cv->setTextColor(col); cv->setCursor(x, y); cv->print(s); }

#define PALM_Y 196
void fingerTip(int k, int &tx, int &ty) {
  float L = FLEN[k] * flex[k];
  if (k == 4) { tx = 146 + (int)(L * 0.5f); ty = 222 - (int)(L * 0.86f); return; }
  tx = FX[k]; ty = PALM_Y - (int)L;
}

void drawFinger(int k, bool sel) {
  Finger &F = S.f[k];
  float m = fingerMax(k), heat = 1 - F.stam / max(1.0f, m);
  uint32_t skin = mixc(SKIN, 0xE8A090, heat * 0.9f);
  if (stage(F.injury) >= 1) skin = mixc(skin, 0xD9776B, stage(F.injury) * 0.15f);
  uint16_t fill = unlocked(k) ? hex(skin) : hex(0xE6E0D2);
  float L = FLEN[k] * flex[k];
  int w = FW[k];
  if (k == 4) {
    // thumb leans out to the right from the side of the palm
    float ang = -60 * DEG_TO_RAD;
    float bx = 140, by = 228, ex = bx + cosf(ang) * L, ey = by + sinf(ang) * L;
    for (int i = -w / 2; i <= w / 2; i++) cv->drawLine(bx + i * 0.86f, by + i * 0.5f, ex + i * 0.86f, ey + i * 0.5f, fill);
    cv->fillCircle(ex, ey, w / 2, fill);
    cv->drawLine(bx - w / 2 * 0.86f, by - w / 2 * 0.5f, ex - w / 2 * 0.86f, ey - w / 2 * 0.5f, C_INK);
    cv->drawLine(bx + w / 2 * 0.86f, by + w / 2 * 0.5f, ex + w / 2 * 0.86f, ey + w / 2 * 0.5f, C_INK);
    cv->drawCircle(ex, ey, w / 2, C_INK);
    float mx = bx + cosf(ang) * L * 0.55f, my = by + sinf(ang) * L * 0.55f;
    cv->drawLine(mx - 6, my - 3, mx + 5, my + 3, C_SOFT);
    if (F.splint) cv->fillRect(mx - 5, my - 5, 10, 10, 0xFFFF), cv->drawRect(mx - 5, my - 5, 10, 10, C_RED);
    if (sel) cv->drawCircle(ex, ey, w / 2 + 3, C_RED);
    return;
  }
  int x = FX[k] - w / 2, top = PALM_Y - (int)L;
  cv->fillRoundRect(x, top, w, (int)L + 12, w / 2, fill);
  cv->drawRoundRect(x, top, w, (int)L + 12, w / 2, C_INK);
  // knuckle creases and a nail, like the textbook drawing
  int j1 = top + (int)(L * 0.32f), j2 = top + (int)(L * 0.6f);
  cv->drawFastHLine(x + 4, j1, w - 8, C_SOFT);
  cv->drawFastHLine(x + 4, j2, w - 8, C_SOFT);
  cv->drawFastHLine(x + 4, j2 + 2, w - 8, C_SOFT);
  cv->drawRoundRect(x + 4, top + 3, w - 8, max(4, (int)(L * 0.18f)), 3, C_SOFT);
  if (F.splint) { cv->fillRect(x - 1, j1 - 4, w + 2, j2 - j1 + 8, 0xFFFF); cv->drawRect(x - 1, j1 - 4, w + 2, j2 - j1 + 8, C_RED); }
  if (!unlocked(k)) { textAt("?", FX[k] - 2, top + (int)L / 2, C_SOFT); }
  if (sel) cv->drawRoundRect(x - 3, top - 3, w + 6, (int)L + 16, w / 2 + 3, C_RED);
  // stamina bar under each finger on the palm
  int bw = w - 2, sx = FX[k] - bw / 2;
  cv->drawRect(sx, PALM_Y + 14, bw, 4, C_INK);
  int f = (int)((bw - 2) * F.stam / max(1.0f, m));
  if (f > 0) cv->fillRect(sx + 1, PALM_Y + 15, f, 2, F.stam < m * 0.3f ? C_RED : C_GREEN);
}

void drawWeight(int cx, int top, float lb) {
  if (lb < 1) {   // paperclip
    cv->drawRoundRect(cx - 4, top, 8, 16, 4, C_INK);
    cv->drawRoundRect(cx - 2, top + 3, 4, 10, 2, C_INK);
    return;
  }
  int w = lb < 20 ? 22 : lb < 60 ? 28 : 34, h = lb < 20 ? 14 : lb < 60 ? 20 : 26;
  cv->fillRect(cx - w / 2, top, w, h, 0xFFFF);
  for (int yy = top + 3; yy < top + h; yy += 4) cv->drawFastHLine(cx - w / 2 + 1, yy, w - 2, hex(0xC9BFA8));
  cv->drawRect(cx - w / 2, top, w, h, C_INK);
  char b[10]; snprintf(b, sizeof(b), "%d", (int)lb);
  cv->fillRect(cx - strlen(b) * 3 - 1, top + h / 2 - 4, strlen(b) * 6 + 2, 9, 0xFFFF);
  textAt(b, cx - strlen(b) * 3, top + h / 2 - 3, C_INK);
}

void drawHand() {
  int k = S.sel;
  // palm
  cv->fillRoundRect(34, PALM_Y - 6, 102, 66, 18, hex(SKIN));
  cv->drawRoundRect(34, PALM_Y - 6, 102, 66, 18, C_INK);
  cv->drawLine(46, PALM_Y + 30, 96, PALM_Y + 24, C_SOFT);
  cv->drawLine(52, PALM_Y + 42, 110, PALM_Y + 34, C_SOFT);
  for (int i = 0; i < 5; i++) drawFinger(i, i == k);
  // the string runs from the fingertip over a pulley and down to the weight
  int tx, ty; fingerTip(k, tx, ty);
  int py = 40, wx = 150;
  float d = state == 2 ? C.h : depth;
  int wTop = 150 - (int)(d * 70);
  cv->drawLine(tx, ty, tx, py, C_INK);
  cv->drawLine(tx, py - 5, wx, py - 5, C_INK);
  cv->drawCircle(tx, py, 5, C_INK);
  cv->drawCircle(wx, py, 5, C_INK);
  cv->drawLine(wx + 5, py, wx + 5, wTop, C_INK);
  drawWeight(wx + 5, wTop, WEIGHTS[S.selW].lb);
}

void drawTop() {
  char b[48];
  snprintf(b, sizeof(b), "%lu TOKENS", (unsigned long)S.tokens);
  cv->setTextSize(1);
  cv->setTextColor(C_INK);
  cv->setCursor(6, 6);
  cv->print(b);
  if (onDeck) drawBtn(bMenu, "MENU");
  int k = S.sel;
  snprintf(b, sizeof(b), "%s  STR %.1f  GROWTH %d/%d", FNAME[k], strength(k), (int)S.f[k].mp, (int)mpCap());
  textAt(b, 6, 18, C_SOFT);
  if (millis() < msgUntil) textAt(msgBuf, 6, 54, msgBad ? C_RED : C_GREEN);
  else if (stage(S.f[k].injury) > 0) textAt(STAGES[stage(S.f[k].injury)], 6, 54, C_RED);
}

void drawGym() {
  cv->fillScreen(C_BG);
  drawTop();
  drawHand();
  char b[48];
  const WeightDef &w = WEIGHTS[S.selW];
  snprintf(b, sizeof(b), "%s  ON %s", w.name, STRINGS[S.strings].name);
  if (strlen(b) > 28) snprintf(b, sizeof(b), "%s", w.name);
  textAt(b, 6, 244, w.lb > capLb() ? C_RED : C_INK);
  drawBtn(bFing, "FING");
  drawBtn(bLb, "LB");
  drawBtn(bShop, "SHOP");
  drawBtn(bZone, "ZONE");
  // the pump bar fills as the weight comes up
  cv->fillRect(bPump.x, bPump.y, bPump.w, bPump.h, 0xFFFF);
  if (holding) cv->fillRect(bPump.x, bPump.y, (int)(bPump.w * depth), bPump.h, spentF ? hex(0xF2D4CC) : hex(0xE3D6B8));
  cv->drawRect(bPump.x, bPump.y, bPump.w, bPump.h, C_INK);
  const char *t = "PUMP";
  if (holding) {
    float held = fullAt ? (millis() - fullAt) / 1000.0f : 0;
    if (spentF) t = "SAGGING";
    else if (held > 0.3f) { snprintf(b, sizeof(b), "HOLD %.1fS", held); t = b; }
    else if (depth >= 1) t = "FULL";
    else { snprintf(b, sizeof(b), "%d%%", (int)(depth * 100)); t = b; }
  }
  textC(t, bPump.y + 9, 2, C_INK);
}

void drawZone() {
  cv->fillScreen(C_BG);
  drawTop();
  drawHand();
  // the gauge on the left
  int x = 6, top = 70, bot = 186, H = bot - top;
  cv->fillRect(x, top, 16, H, 0xFFFF);
  int y1 = bot - (int)((C.zc + C.zw) * H), y2 = bot - (int)((C.zc - C.zw) * H);
  cv->fillRect(x, y1, 16, y2 - y1, C_ZONE);
  cv->drawRect(x, y1, 16, y2 - y1, C_GREEN);
  cv->drawRect(x, top, 16, H, C_INK);
  int my = bot - (int)(C.h * H);
  cv->fillTriangle(x + 16, my, x + 24, my - 5, x + 24, my + 5, C_INK);
  cv->drawFastHLine(x, my, 16, C_INK);
  char b[24];
  snprintf(b, sizeof(b), "%.1fS", C.inT);
  textAt(b, 4, 194, C_INK);
  if (C.started && !C.inside) { snprintf(b, sizeof(b), "%.1f", max(0.0f, 3 - C.outT)); textAt(b, 4, 206, C_RED); }
  else if (!C.started) { snprintf(b, sizeof(b), "%.0f", max(0.0f, 8 - C.t)); textAt(b, 4, 206, C_SOFT); }
  cv->fillRect(bPump.x, bPump.y, bPump.w, bPump.h, C.inside ? C_ZONE : 0xFFFF);
  cv->drawRect(bPump.x, bPump.y, bPump.w, bPump.h, C_INK);
  textC("HOLD", bPump.y + 9, 2, C_INK);
  textC("GREEN ZONE", 244, 1, C_GREEN);
}

void drawResults() {
  cv->fillScreen(C_BG);
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("GREEN ZONE", 40, 2, C_GREEN);
  char b[40];
  snprintf(b, sizeof(b), "%.1f SECONDS", lastSecs);
  textC(b, 70, 2, C_INK);
  snprintf(b, sizeof(b), "+%d TOKENS", (int)lastTok);
  textC(b, 94, 1, C_INK);
  textC(newRank == 0 ? "NEW RECORD" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 110, 1, C_RED);
  textC("HIGH SCORES", 132, 1, C_SOFT);
  cv->drawFastHLine(24, 143, SW - 48, C_SOFT);
  for (int i = 0; i < scores.count; i++) {
    textAt(scores.list[i].tag, 22, 150 + i * 16, i == newRank ? C_RED : C_INK);
    snprintf(b, sizeof(b), "%lu.%luS", (unsigned long)(scores.list[i].score / 10), (unsigned long)(scores.list[i].score % 10));
    textAt(b, SW - 22 - strlen(b) * 6, 150 + i * 16, i == newRank ? C_RED : C_INK);
  }
  if (scores.count == 0) textC("NONE YET", 154, 1, C_SOFT);
  if ((millis() / 500) % 2) textC("TAP TO GO BACK", 270, 1, C_INK);
}

// shop rows
Btn rowB[4] = { { 6, 64, 160, 40 }, { 6, 110, 160, 40 }, { 6, 156, 160, 40 }, { 6, 250, 160, 32 } };
void drawShop() {
  cv->fillScreen(C_BG);
  drawTop();
  textC("SHOP", 32, 2, C_INK);
  char a[40], b[40];
  int nw = -1;
  for (int i = 0; i < NWEIGHTS; i++) if (!(S.weights & (1 << i))) { nw = i; break; }
  for (int r = 0; r < 3; r++) {
    Btn &B = rowB[r];
    uint32_t cost = 0; bool can = true;
    if (r == 0) {
      if (nw < 0) { snprintf(a, sizeof(a), "ALL WEIGHTS OWNED"); b[0] = 0; can = false; }
      else { snprintf(a, sizeof(a), "%s", WEIGHTS[nw].name); cost = WEIGHTS[nw].cost; snprintf(b, sizeof(b), "WEIGHT  %lu TOKENS", (unsigned long)cost); }
    } else if (r == 1) {
      if (S.strings >= NSTRINGS - 1) { snprintf(a, sizeof(a), "STEEL CABLE OWNED"); b[0] = 0; can = false; }
      else { const StringDef &s = STRINGS[S.strings + 1]; snprintf(a, sizeof(a), "%s CAP %d LB", s.name, (int)s.cap); cost = s.cost; snprintf(b, sizeof(b), "STRING  %lu TOKENS", (unsigned long)cost); }
    } else {
      cost = lvlCost();
      snprintf(a, sizeof(a), "HAND LEVEL %d  CAP %d", S.lvl + 1, (int)roundf(40 * powf(2, S.lvl)));
      snprintf(b, sizeof(b), "GROWTH  %lu TOKENS", (unsigned long)cost);
    }
    bool afford = can && S.tokens >= cost;
    cv->fillRect(B.x, B.y, B.w, B.h, afford ? 0xFFFF : hex(0xEFE9DA));
    cv->drawRect(B.x, B.y, B.w, B.h, C_INK);
    textAt(a, B.x + 6, B.y + 8, C_INK);
    textAt(b, B.x + 6, B.y + 24, afford ? C_GREEN : C_SOFT);
  }
  // locked fingers and how to open them
  int y = 206;
  for (int i = 0; i < 5; i++) {
    int k = UNLOCK_ORDER[i];
    if (unlocked(k)) continue;
    snprintf(a, sizeof(a), "%s: %s", FNAME[k], unlockText(k));
    textAt(a, 6, y, C_SOFT);
    break;
  }
  snprintf(a, sizeof(a), "FULL REPS %lu", (unsigned long)S.fullReps);
  textAt(a, 6, 222, C_SOFT);
  drawBtn(rowB[3], "BACK TO THE GYM");
}
void shopTap(int x, int y) {
  if (inBtn(rowB[3], x, y)) { state = 0; return; }
  int nw = -1;
  for (int i = 0; i < NWEIGHTS; i++) if (!(S.weights & (1 << i))) { nw = i; break; }
  if (inBtn(rowB[0], x, y) && nw >= 0) {
    if (S.tokens < WEIGHTS[nw].cost) { say("NOT ENOUGH TOKENS", true); return; }
    S.tokens -= WEIGHTS[nw].cost; S.weights |= 1 << nw; S.selW = nw; say("BOUGHT"); saveHand();
  } else if (inBtn(rowB[1], x, y) && S.strings < NSTRINGS - 1) {
    const StringDef &s = STRINGS[S.strings + 1];
    if (S.tokens < s.cost) { say("NOT ENOUGH TOKENS", true); return; }
    S.tokens -= s.cost; S.strings++; say("NEW STRING"); saveHand();
  } else if (inBtn(rowB[2], x, y)) {
    uint32_t c = lvlCost();
    if (S.tokens < c) { say("NOT ENOUGH TOKENS", true); return; }
    S.tokens -= c; S.lvl++; say("HAND LEVELED UP"); saveHand();
  }
}

void cycleFinger() {
  for (int i = 1; i <= 5; i++) {
    int k = (S.sel + i) % 5;
    if (unlocked(k)) { S.sel = k; break; }
  }
  if (S.sel == 3 && !unlocked(2)) say("MIDDLE: LIFT 25 LB WITH INDEX");
}
void cycleWeight() {
  for (int i = 1; i <= NWEIGHTS; i++) {
    int k = (S.selW + i) % NWEIGHTS;
    if (S.weights & (1 << k)) { S.selW = k; break; }
  }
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
  prefs.begin("fingerlift", false);
  scores.begin(prefs);
  loadHand();
  say("HOLD PUMP, LET GO AT THE TOP");
  lastSec = millis();
}

bool wasDown = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(1); return; }
  float dt = (now - lastFrame) / 1000.0f;
  lastFrame = now;
  touchRead();
  deckPoll();
  bool tap = touchDown && !wasDown, rel = !touchDown && wasDown;
  wasDown = touchDown;
  while (now - lastSec >= 1000) { lastSec += 1000; secondTick(); }
  restTick(min(dt, 0.1f));
  if (now - lastSave > 30000 && !holding && state != 2) saveHand();
  if (tap && onDeck && state != 2 && inBtn(bMenu, touchX, touchY)) { saveHand(); toMenu(); }

  if (state == 0) {
    if (tap) {
      if (inBtn(bPump, touchX, touchY)) pressStart();
      else if (inBtn(bFing, touchX, touchY)) cycleFinger();
      else if (inBtn(bLb, touchX, touchY)) cycleWeight();
      else if (inBtn(bShop, touchX, touchY)) state = 1;
      else if (inBtn(bZone, touchX, touchY)) startZone();
    }
    if (holding) { if (touchDown) holdStep(); else pressEnd(); }
    if (!holding && rel) {}
    if (!holding) for (int k = 0; k < 5; k++) flex[k] += (1 - flex[k]) * 0.35f;
    if (state == 0) drawGym();
  } else if (state == 1) {
    if (tap) shopTap(touchX, touchY);
    if (state == 1) drawShop();
  } else if (state == 2) {
    zoneStep(touchDown);
    if (state == 2) drawZone();
  } else {
    if (tap) state = 0;
    drawResults();
  }
  cv->flush();
}
