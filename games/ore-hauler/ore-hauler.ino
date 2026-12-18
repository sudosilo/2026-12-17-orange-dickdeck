// Ore Hauler Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// A pocket version of the browser game sudosilo/2026-12-11-orange-orehauler, in its dark neon look.
// Fly the ship over open sky and floating rock, hook ore pods on the tow line and drop them into the home beam.
// The ship holds its heading. Tilt the deck to rotate, hold a finger anywhere to thrust.
// Touch mode: left third rotates left, right third rotates right, middle thrusts (two fingers work together).
// Fuel refills while landed on the home pad. Land gently and level, or the rig breaks. Three ships per run.
// Score is ore delivered. Top five scores save on the deck.
// Back to the Dick Deck menu: MENU on the title or results screen, RESET, or hold BOOT for three seconds.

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

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static inline uint16_t hex(uint32_t c) { return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF); }

// dark neon, the one game he wants dark
#define C_BG hex(0x05070D)
#define C_GRID hex(0x0B1424)
#define C_CYAN hex(0x00E5FF)
#define C_PINK hex(0xFF3CAC)
#define C_ORE hex(0xFFD400)
#define C_GREEN hex(0x2BFF9A)
#define C_ORANGE hex(0xFF5A2B)
#define C_WHITE 0xFFFF
#define C_DIM hex(0x5A6B85)
#define C_ROCK hex(0x7A5CFF)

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

// ---------- touch, up to two fingers ----------
volatile bool touchIrq = false;
int nTouch = 0;
int tX[2], tY[2];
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
        nTouch = min((int)n, 2);
        for (int i = 0; i < nTouch; i++) {
          int rx = ((d[2 + i * 6] & 0x0F) << 8) | d[3 + i * 6];
          int ry = ((d[4 + i * 6] & 0x0F) << 8) | d[5 + i * 6];
          tX[i] = constrain(SW - 1 - rx, 0, SW - 1);
          tY[i] = constrain(ry, 0, SH - 1);
        }
        touchX = tX[0]; touchY = tY[0];
        touchDown = true;
        lastTouchMs = now;
      } else if (n == 0) {
        touchDown = false;
        nTouch = 0;
      }
    }
  }
  if (touchDown && now - lastTouchMs > 120) { touchDown = false; nTouch = 0; }
}

// ---------- IMU ----------
bool hasImu = false;
uint8_t imuAddr = 0x6B;
void imuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(imuAddr);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}
uint8_t imuReadReg(uint8_t addr, uint8_t reg, bool &ok) {
  ok = false;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom((uint16_t)addr, (size_t)1, true) != 1) return 0;
  ok = true;
  return Wire.read();
}
void imuInit() {
  bool ok;
  for (uint8_t a : { (uint8_t)0x6B, (uint8_t)0x6A }) {
    if (imuReadReg(a, 0x00, ok) == 0x05 && ok) { hasImu = true; imuAddr = a; break; }
  }
  if (!hasImu) return;
  imuWrite(0x60, 0xB0);
  delay(30);
  imuWrite(0x02, 0x40);
  imuWrite(0x03, 0x05);
  imuWrite(0x08, 0x01);
  delay(20);
}
float accX = 0, accY = 0;
void imuRead() {
  if (!hasImu) return;
  Wire.beginTransmission(imuAddr);
  Wire.write(0x35);
  if (Wire.endTransmission(false) != 0) return;
  if (Wire.requestFrom((uint16_t)imuAddr, (size_t)4, true) != 4) return;
  uint8_t b[4];
  for (int i = 0; i < 4; i++) b[i] = Wire.read();
  float fx = (int16_t)(b[0] | (b[1] << 8)) / 16384.0f;
  float fy = (int16_t)(b[2] | (b[3] << 8)) / 16384.0f;
  accX += (fx - accX) * 0.35f;
  accY += (fy - accY) * 0.35f;
}

uint8_t ctrlMode = 0;   // 0 tilt steer, 1 touch steer
uint8_t tiltAxis = 0;
uint8_t tiltFlip = 0;
float tiltZero = 0;
float tiltRaw() { return tiltAxis == 0 ? accX : accY; }
float tiltValue() { float t = tiltRaw() - tiltZero; return tiltFlip ? -t : t; }

// ---------- world ----------
#define WW 344
#define WH 640
#define NCOL (WW / 4 + 1)
#define GRAVITY 38.0f
#define THRUST 92.0f
#define SPIN 3.0f
#define ROPE 30.0f
#define GRAB 16.0f
#define FOOT 7.0f
#define FUEL_MAX 100.0f
#define BURN 9.0f
#define PAD_X 60
#define PAD_W 36
#define NPOD 4
#define NROCK 6
#define NSPARK 70

int ground[NCOL];
Rock rocks[NROCK];
Pod pods[NPOD];
Spark sparks[NSPARK];

float sx, sy, svx, svy, ang;   // ship, ang 0 points up
float fuel;
bool landed, onPad;
int lives, delivered, deadT, flash, frameN;
int towIdx = -1;
float camX, camY;
uint8_t state = 0;   // 0 title, 1 flying, 2 results
int overT = 0;
int newRank = -1;
bool onDeck = false;
char banner[24];
int bannerT = 0;

float frand(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFF) / 65535.0f; }
int groundAt(float x) {
  int i = constrain((int)(x / 4), 0, NCOL - 2);
  float t = (x - i * 4) / 4.0f;
  return (int)(ground[i] + (ground[i + 1] - ground[i]) * t);
}
void setBanner(const char *t) { strncpy(banner, t, sizeof(banner) - 1); banner[sizeof(banner) - 1] = 0; bannerT = 80; }

void spark(float x, float y, int n, float sp, uint16_t c) {
  for (int k = 0; k < n; k++)
    for (int i = 0; i < NSPARK; i++)
      if (sparks[i].life <= 0) {
        float a = frand(0, 6.283f), v = frand(10, sp);
        sparks[i] = { x, y, cosf(a) * v, sinf(a) * v, (int16_t)frand(15, 35), c };
        break;
      }
}

bool inRock(float x, float y) {
  for (int i = 0; i < NROCK; i++) {
    Rock &r = rocks[i];
    if (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h) return true;
  }
  return false;
}

void placePod(Pod &p) {
  for (int tries = 0; tries < 40; tries++) {
    float x = frand(20, WW - 20);
    if (fabsf(x - (PAD_X + PAD_W / 2)) < 50) continue;
    float y = groundAt(x) - 4;
    if (inRock(x, y - 10)) continue;
    p = { x, y, 0, 0, true, false };
    return;
  }
  p = { (float)WW - 40, (float)groundAt(WW - 40) - 4, 0, 0, true, false };
}

void buildWorld() {
  float h = WH - 60;
  for (int i = 0; i < NCOL; i++) {
    int x = i * 4;
    if (x >= PAD_X - 4 && x <= PAD_X + PAD_W + 4) { ground[i] = WH - 60; continue; }
    h += frand(-6, 6);
    h = constrain(h, (float)WH - 140, (float)WH - 30);
    ground[i] = (int)h;
  }
  for (int i = 0; i < NROCK; i++) {
    int w = (int)frand(30, 70), hh = (int)frand(14, 30);
    rocks[i] = { (int)frand(10, WW - w - 10), (int)frand(80, WH - 220), w, hh };
    if (rocks[i].x < PAD_X + PAD_W + 20 && rocks[i].x + w > PAD_X - 20 && rocks[i].y > WH - 260) rocks[i].y -= 120;
  }
}

void resetShip() {
  sx = PAD_X + PAD_W / 2.0f; sy = WH - 60 - FOOT; svx = 0; svy = 0; ang = 0;
  fuel = FUEL_MAX; landed = true; onPad = true; towIdx = -1;
  for (int i = 0; i < NPOD; i++) pods[i].towed = false;
}

void newRun() {
  buildWorld();
  for (int i = 0; i < NPOD; i++) placePod(pods[i]);
  for (int i = 0; i < NSPARK; i++) sparks[i].life = 0;
  lives = 3; delivered = 0; deadT = 0; flash = 0; frameN = 0; newRank = -1;
  resetShip();
  setBanner("HAUL THE ORE HOME");
}

void crash() {
  spark(sx, sy, 30, 60, C_ORANGE);
  spark(sx, sy, 15, 40, C_CYAN);
  flash = 6;
  lives--;
  if (towIdx >= 0) { pods[towIdx].towed = false; towIdx = -1; }
  deadT = 60;
  setBanner(lives > 0 ? "RIG LOST" : "OUT OF SHIPS");
}

void endRun() {
  state = 2;
  overT = 0;
  newRank = scores.add(delivered);
}

void update(float dt) {
  frameN++;
  if (bannerT > 0) bannerT--;
  if (flash > 0) flash--;
  for (int i = 0; i < NSPARK; i++) if (sparks[i].life > 0) { Spark &p = sparks[i]; p.x += p.vx * dt; p.y += p.vy * dt; p.vy += 20 * dt; p.life--; }
  if (deadT > 0) {
    if (--deadT == 0) { if (lives <= 0) { endRun(); return; } resetShip(); }
    return;
  }

  // input
  float turn = 0;
  bool thrust = false;
  if (ctrlMode == 0 && hasImu) {
    float t = tiltValue();
    if (fabsf(t) > 0.05f) turn = constrain(t * 3.0f, -1.0f, 1.0f);
    thrust = touchDown;
  } else {
    for (int i = 0; i < nTouch; i++) {
      if (tX[i] < SW / 3) turn = -1;
      else if (tX[i] > SW * 2 / 3) turn = 1;
      else thrust = true;
    }
  }
  if (!landed) ang += turn * SPIN * dt;
  bool burning = thrust && fuel > 0;
  if (burning) {
    svx += sinf(ang) * THRUST * dt;
    svy -= cosf(ang) * THRUST * dt;
    fuel = max(0.0f, fuel - BURN * dt);
    if (frameN % 2 == 0) {
      float fx = sx - sinf(ang) * 7, fy = sy + cosf(ang) * 7;
      for (int i = 0; i < NSPARK; i++) if (sparks[i].life <= 0) {
        sparks[i] = { fx, fy, -sinf(ang) * 40 + frand(-10, 10), cosf(ang) * 40 + frand(-10, 10), 10, frameN % 4 ? C_ORANGE : C_ORE };
        break;
      }
    }
    if (landed) { landed = false; onPad = false; }
  }
  if (!landed) {
    svy += GRAVITY * dt;
    sx += svx * dt;
    sy += svy * dt;
  }
  if (sx < 6) { sx = 6; svx = fabsf(svx) * 0.4f; }
  if (sx > WW - 6) { sx = WW - 6; svx = -fabsf(svx) * 0.4f; }
  if (sy < 6) { sy = 6; svy = fabsf(svy) * 0.3f; }

  // ground: land gently and level, or crash
  float gy = groundAt(sx);
  if (!landed && sy + FOOT >= gy) {
    float tiltDeg = fabsf(fmodf(ang + 3 * PI, 2 * PI) - PI) * 180 / PI;
    if (svy < 32 && fabsf(svx) < 22 && tiltDeg < 22) {
      landed = true;
      sy = gy - FOOT; svx = 0; svy = 0; ang = 0;
      onPad = sx > PAD_X && sx < PAD_X + PAD_W;
      if (onPad) setBanner("HOME PAD");
    } else { crash(); return; }
  }
  if (inRock(sx, sy) || inRock(sx - 5, sy + FOOT) || inRock(sx + 5, sy + FOOT)) { crash(); return; }
  if (landed && onPad) fuel = min(FUEL_MAX, fuel + 30 * dt);

  // pods: hook the nearest free one when close, swing it on the line
  for (int i = 0; i < NPOD; i++) {
    Pod &p = pods[i];
    if (!p.live) continue;
    if (towIdx < 0 && !p.towed && hypotf(p.x - sx, p.y - sy) < GRAB && p.y > sy) {
      p.towed = true; towIdx = i;
      setBanner("HOOKED");
    }
    if (p.towed) {
      p.vy += GRAVITY * dt;
      p.vx *= 0.995f;
      p.x += p.vx * dt; p.y += p.vy * dt;
      float dx = p.x - sx, dy = p.y - sy, d = hypotf(dx, dy);
      if (d > ROPE) {
        float nx = dx / d, ny = dy / d, over = d - ROPE;
        p.x -= nx * over * 0.8f; p.y -= ny * over * 0.8f;
        if (!landed) { sx += nx * over * 0.2f; sy += ny * over * 0.2f; svx += nx * over * 2.0f; svy += ny * over * 2.0f; }
        float rv = p.vx * nx + p.vy * ny;
        if (rv > 0) { p.vx -= rv * nx; p.vy -= rv * ny; }
        p.vx += (svx - p.vx) * 0.02f;
        p.vy += (svy - p.vy) * 0.02f;
      }
      int g = groundAt(p.x);
      if (p.y + 4 > g) { p.y = g - 4; p.vy = -fabsf(p.vy) * 0.2f; p.vx *= 0.8f; }
      if (inRock(p.x, p.y)) { p.vx = -p.vx * 0.5f; p.vy = -p.vy * 0.5f; p.x += p.vx * dt * 2; p.y += p.vy * dt * 2; }
      // the home beam takes the pod
      if (p.x > PAD_X && p.x < PAD_X + PAD_W && p.y > WH - 60 - 70) {
        delivered++;
        spark(p.x, p.y, 20, 50, C_GREEN);
        char t[24]; snprintf(t, sizeof(t), "ORE IN %d", delivered); setBanner(t);
        towIdx = -1;
        placePod(p);
      }
    }
  }

  // camera follows the ship
  camX += (constrain(sx - SW / 2.0f, 0.0f, (float)(WW - SW)) - camX) * 0.15f;
  camY += (constrain(sy - SH * 0.45f, 0.0f, (float)(WH - SH)) - camY) * 0.15f;
}

// ---------- drawing ----------
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}

void drawShip(int x, int y, float a, bool burning) {
  float c = cosf(a), s = sinf(a);
  auto P = [&](float px, float py, int &ox, int &oy) { ox = x + (int)(px * c - py * s); oy = y + (int)(px * s + py * c); };
  int ax, ay, bx, by, cx2, cy2, dx, dy, ex, ey;
  P(0, -9, ax, ay); P(-6, 5, bx, by); P(6, 5, cx2, cy2);
  cv->fillTriangle(ax, ay, bx, by, cx2, cy2, hex(0x0A2A3A));
  cv->drawTriangle(ax, ay, bx, by, cx2, cy2, C_CYAN);
  P(-5, 5, bx, by); P(-8, 9, dx, dy); cv->drawLine(bx, by, dx, dy, C_PINK);
  P(5, 5, cx2, cy2); P(8, 9, ex, ey); cv->drawLine(cx2, cy2, ex, ey, C_PINK);
  P(0, -3, ax, ay); cv->fillCircle(ax, ay, 1, C_ORE);
  if (burning) { P(0, 7, ax, ay); P(0, 12 + (frameN % 3), bx, by); cv->drawLine(ax, ay, bx, by, C_ORANGE); }
}

void drawWorld(bool burning) {
  cv->fillScreen(flash > 0 ? hex(0x301010) : C_BG);
  int ox = (int)camX, oy = (int)camY;
  // laser grid that drifts with the camera
  for (int gx = -(ox % 32); gx < SW; gx += 32) cv->drawFastVLine(gx, 0, SH, C_GRID);
  for (int gy = -(oy % 32); gy < SH; gy += 32) cv->drawFastHLine(0, gy, SW, C_GRID);
  // rocks
  for (int i = 0; i < NROCK; i++) {
    Rock &r = rocks[i];
    cv->fillRect(r.x - ox, r.y - oy, r.w, r.h, hex(0x120C2A));
    cv->drawRect(r.x - ox, r.y - oy, r.w, r.h, C_ROCK);
    int run = (frameN / 2) % (2 * (r.w + r.h));
    int lx = r.x - ox + min(run, r.w);
    cv->fillRect(lx - 1, r.y - oy - 1, 3, 3, C_PINK);
  }
  // ground
  for (int i = 0; i < NCOL - 1; i++) {
    int x1 = i * 4 - ox, x2 = x1 + 4;
    if (x2 < 0 || x1 > SW) continue;
    int y1 = ground[i] - oy, y2 = ground[i + 1] - oy;
    cv->fillRect(x1, min(y1, y2), 4, SH - min(y1, y2), hex(0x0A1020));
    cv->drawLine(x1, y1, x2, y2, C_CYAN);
  }
  // home pad and beam
  int px = PAD_X - ox, py = WH - 60 - oy;
  cv->fillRect(px, py, PAD_W, 3, C_GREEN);
  for (int k = 0; k < 4; k++) {
    int by = py - 12 - ((frameN + k * 9) % 36) * 2;
    cv->drawFastHLine(px + 4, by, PAD_W - 8, hex(0x0F5A3A));
  }
  cv->drawFastVLine(px, py - 70, 70, hex(0x0F5A3A));
  cv->drawFastVLine(px + PAD_W, py - 70, 70, hex(0x0F5A3A));
  // pods and tow line
  for (int i = 0; i < NPOD; i++) {
    Pod &p = pods[i];
    if (!p.live) continue;
    if (p.towed) cv->drawLine((int)sx - ox, (int)sy - oy, (int)p.x - ox, (int)p.y - oy, C_DIM);
    cv->fillRect((int)p.x - ox - 3, (int)p.y - oy - 3, 7, 7, hex(0x3A2E00));
    cv->drawRect((int)p.x - ox - 3, (int)p.y - oy - 3, 7, 7, C_ORE);
  }
  for (int i = 0; i < NSPARK; i++) if (sparks[i].life > 0) cv->drawPixel((int)sparks[i].x - ox, (int)sparks[i].y - oy, sparks[i].c);
  if (deadT == 0) drawShip((int)sx - ox, (int)sy - oy, ang, burning);
}

void drawHud() {
  char b[24];
  snprintf(b, sizeof(b), "ORE %d", delivered);
  cv->setTextSize(2);
  cv->setTextColor(C_ORE);
  cv->setCursor(4, 4);
  cv->print(b);
  cv->setTextSize(1);
  cv->setTextColor(C_DIM);
  cv->setCursor(4, 24);
  cv->print("FUEL");
  cv->drawRect(30, 24, 60, 7, C_DIM);
  cv->fillRect(31, 25, (int)(58 * fuel / FUEL_MAX), 5, fuel < 25 && (frameN / 8) % 2 ? C_ORANGE : C_GREEN);
  for (int i = 0; i < lives; i++) cv->drawTriangle(SW - 12 - i * 12, 16, SW - 16 - i * 12, 24, SW - 8 - i * 12, 24, C_CYAN);
  if (bannerT > 0) textC(banner, 60, 1, C_WHITE);
}

Btn bMenu = { 112, 4, 56, 22 };
Btn bCtrl = { 6, 226, 76, 26 };
Btn bAxis = { 90, 226, 76, 26 };
Btn bFlip = { 6, 258, 160, 26 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 5, hex(0x0A1424));
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 5, C_CYAN);
  int w = strlen(s) * 6;
  cv->setTextSize(1);
  cv->setTextColor(C_WHITE);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}

void drawTitle() {
  frameN++;
  cv->fillScreen(C_BG);
  for (int gx = 0; gx < SW; gx += 32) cv->drawFastVLine(gx, 0, SH, C_GRID);
  for (int gy = (frameN / 2) % 32; gy < SH; gy += 32) cv->drawFastHLine(0, gy, SW, C_GRID);
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("ORE", 46, 5, C_ORE);
  textC("HAULER", 88, 3, C_CYAN);
  drawShip(SW / 2, 136, sinf(frameN * 0.03f) * 0.4f, (frameN / 10) % 2);
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu ORE", (unsigned long)scores.best());
  textC(b, 160, 1, C_WHITE);
  if ((millis() / 500) % 2) textC("TAP TO FLY", 176, 1, C_WHITE);
  if (hasImu) {
    cv->drawRoundRect(16, 202, SW - 32, 14, 7, C_DIM);
    float t = constrain(tiltValue() * 3.0f, -1.0f, 1.0f);
    cv->fillCircle(SW / 2 + (int)(t * (SW / 2 - 24)), 209, 5, ctrlMode == 0 ? C_PINK : C_DIM);
    drawBtn(bCtrl, ctrlMode == 0 ? "TILT" : "TOUCH");
    drawBtn(bAxis, tiltAxis == 0 ? "AXIS X" : "AXIS Y");
    drawBtn(bFlip, tiltFlip ? "TILT FLIPPED" : "TILT NORMAL");
  }
  textC(ctrlMode == 0 && hasImu ? "TILT TURNS, HOLD TO THRUST" : "SIDES TURN, MIDDLE THRUSTS", SH - 16, 1, C_DIM);
}

void drawResults() {
  drawWorld(false);
  cv->fillRoundRect(10, 40, SW - 20, 236, 10, hex(0x0A1424));
  cv->drawRoundRect(10, 40, SW - 20, 236, 10, C_CYAN);
  textC("RUN OVER", 52, 2, C_PINK);
  char b[32];
  snprintf(b, sizeof(b), "%d ORE", delivered);
  textC(b, 80, 2, C_ORE);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 104, 1, C_GREEN);
  textC("HIGH SCORES", 124, 1, C_DIM);
  cv->drawFastHLine(24, 135, SW - 48, C_DIM);
  for (int i = 0; i < scores.count; i++) {
    cv->setTextSize(1);
    cv->setTextColor(i == newRank ? C_GREEN : C_WHITE);
    cv->setCursor(22, 142 + i * 16);
    cv->print(scores.list[i].tag);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    cv->setCursor(SW - 22 - strlen(b) * 6, 142 + i * 16);
    cv->print(b);
  }
  if (scores.count == 0) textC("NONE YET", 146, 1, C_DIM);
  if (overT > 40 && (millis() / 500) % 2) textC("TAP TO FLY AGAIN", 250, 1, C_WHITE);
  if (onDeck) drawBtn(bMenu, "MENU");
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
  imuInit();
  prefs.begin("orehauler", false);
  scores.begin(prefs);
  ctrlMode = hasImu ? prefs.getUChar("ctrl", 0) : 1;
  tiltAxis = prefs.getUChar("axis", 0);
  tiltFlip = prefs.getUChar("flip", 0);
  for (int i = 0; i < 10; i++) { imuRead(); delay(5); }
  tiltZero = tiltRaw();
  newRun();
}

bool wasDown = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(1); return; }
  float dt = min(0.04f, (now - lastFrame) / 1000.0f);
  lastFrame = now;
  touchRead();
  imuRead();
  deckPoll();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;

  if (state == 0) {
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      if (hasImu && inBtn(bCtrl, touchX, touchY)) { ctrlMode = 1 - ctrlMode; prefs.putUChar("ctrl", ctrlMode); }
      else if (hasImu && inBtn(bAxis, touchX, touchY)) { tiltAxis = 1 - tiltAxis; prefs.putUChar("axis", tiltAxis); tiltZero = tiltRaw(); }
      else if (hasImu && inBtn(bFlip, touchX, touchY)) { tiltFlip = 1 - tiltFlip; prefs.putUChar("flip", tiltFlip); }
      else { newRun(); tiltZero = tiltRaw(); camX = 0; camY = WH - SH; state = 1; wasDown = true; }
    }
    drawTitle();
  } else if (state == 1) {
    // the tap that started the run does not thrust
    update(dt);
    bool burning = deadT == 0 && fuel > 0 && (ctrlMode == 0 && hasImu ? touchDown : (nTouch > 0 && touchX >= SW / 3 && touchX <= SW * 2 / 3));
    drawWorld(burning);
    drawHud();
  } else {
    overT++;
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      if (overT > 40) state = 0;
    }
    drawResults();
  }
  cv->flush();
}
