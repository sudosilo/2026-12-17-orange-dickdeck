// FAIRING Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// A pocket variant of the browser game sudosilo/2026-12-06-orange-fairing.
// Landscape pseudo 3D road in FAIRING's light wireframe look. A pack of riders is spread down the road ahead.
// Hold the deck sideways, tilt it like a steering wheel to lean, hold a finger anywhere on the screen for throttle.
// Checkpoints add time. Score is distance plus a bonus for every rider passed. Top five scores save on the deck.
// Back to the Dick Deck menu: MENU on the title or results screen, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "game_types.h"
#include "deck_scores.h"

// the panel is 172 by 320; the game runs on its side at 320 by 172
#define PW 172
#define PH 320
#define W 320
#define H 172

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

// FAIRING light palette
#define C_INK hex(0x2E3338)
#define C_SOFT hex(0x6B6F75)
#define C_EDGE hex(0x9D9A8F)
#define C_PANEL hex(0xFBFAF6)
#define C_ORANGE hex(0xD2601A)
#define C_RED hex(0xC8362B)
#define C_YELLOW hex(0xF2C230)
#define C_SKY1 hex(0xD3E4EF)
#define C_SKY2 hex(0xF3F2ED)
#define C_GROUND1 hex(0xEFF0E3)
#define C_GROUND2 hex(0xE5E8D6)
#define C_ROAD1 hex(0xE7E6E1)
#define C_ROAD2 hex(0xE0DFD9)
#define C_SHOULDER hex(0xE9E6D3)
const uint32_t RIVAL_COLORS[10] = { 0x2A62B0, 0x3F8A3F, 0x7A4FB0, 0xC9930E, 0xB0407A, 0x2A8FB0, 0x6B7A2A, 0xC8362B, 0x4A5BB0, 0x2A9A8A };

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

// ---------- touch (portrait from the chip, turned to landscape here) ----------
volatile bool touchIrq = false;
bool touchDown = false;
int touchX = 0, touchY = 0;   // landscape coordinates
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
        int px = constrain(PW - 1 - rx, 0, PW - 1);   // portrait x
        int py = constrain(ry, 0, PH - 1);           // portrait y
        // canvas rotation 1: landscape x runs down the portrait y, landscape y runs back along portrait x
        touchX = py;
        touchY = PW - 1 - px;
        touchDown = true;
        lastTouchMs = now;
      } else if (n == 0) {
        touchDown = false;
      }
    }
  }
  if (touchDown && now - lastTouchMs > 120) touchDown = false;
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
uint8_t tiltAxis = 1;   // held sideways, steering moves gravity along the long side (Y)
uint8_t tiltFlip = 0;
float tiltZero = 0;
float tiltRaw() { return tiltAxis == 0 ? accX : accY; }
float tiltValue() { float t = tiltRaw() - tiltZero; return tiltFlip ? -t : t; }

// ---------- road ----------
#define NSEG 1600
#define SEG_LEN 200.0f
#define ROAD_W 1000.0f
#define CAM_H 900.0f
#define DRAW_DIST 90
#define TRACK_LEN (NSEG * SEG_LEN)
const float CAM_DEPTH = 0.84f;   // 1 / tan(50 degrees), same as the browser game
const float PLAYER_Z = CAM_H * CAM_DEPTH;
#define MAX_SPEED (SEG_LEN * 60.0f * 1.2f)   // world units per second
#define NRIDER 26
#define CHECK_EVERY 2500

Seg *segs = nullptr;
Rider riders[NRIDER];

float frand(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFF) / 65535.0f; }
float ease(float a, float b, float t) { return a + (b - a) * ((-cosf(t * PI) / 2) + 0.5f); }

void addRoad(int &n, int enter, int hold, int leave, float curve, float hillTo) {
  float startY = n > 0 ? segs[n - 1].y : 0;
  int total = enter + hold + leave;
  for (int i = 0; i < total && n < NSEG; i++) {
    float c = i < enter ? ease(0, curve, (float)i / enter) : i < enter + hold ? curve : ease(curve, 0, (float)(i - enter - hold) / leave);
    segs[n].curve = c;
    segs[n].y = ease(startY, hillTo, (float)i / total);
    n++;
  }
}

void buildTrack() {
  int n = 0;
  addRoad(n, 10, 40, 10, 0, 0);
  while (n < NSEG - 120) {
    float r = frand(0, 1);
    int len = (int)frand(20, 60);
    float hill = frand(0, 1) < 0.4f ? frand(-1800, 1800) : 0;
    if (r < 0.3f) addRoad(n, 10, len, 10, 0, hill);
    else addRoad(n, (int)frand(10, 25), len, (int)frand(10, 25), frand(2, 6) * (frand(0, 1) < 0.5f ? -1 : 1), hill);
  }
  addRoad(n, 20, NSEG - n - 40, 20, 0, 0);   // last stretch eases back to the start height
  while (n < NSEG) { segs[n] = { 0, 0 }; n++; }
}

int segIndex(float z) { int i = (int)floorf(z / SEG_LEN) % NSEG; return i < 0 ? i + NSEG : i; }

// ---------- game state ----------
float pos, speed, playerX, timeLeft, lean;
uint32_t distM, passes, score, frameN;
int checkpointSeg, crashT, bumpT, bannerT;
// PURPLE EDIT: line sitting. Hold one line too long and the next rider ahead closes it.
float distF, lineX, lineT, blockCd, blockX, blockLeft;
int blocker = -1;
char banner[24];
int newRank = -1;
uint8_t state = 0;   // 0 title, 1 riding, 2 results
int overT = 0;
bool onDeck = false;

void setBanner(const char *t) { strncpy(banner, t, sizeof(banner) - 1); banner[sizeof(banner) - 1] = 0; bannerT = 90; }

void newRace() {
  pos = 0; speed = 0; playerX = 0; lean = 0; timeLeft = 45; distM = 0; passes = 0; score = 0; frameN = 0;
  crashT = 0; bumpT = 0; bannerT = 0; newRank = -1;
  checkpointSeg = CHECK_EVERY;
  distF = 0; lineX = 0; lineT = 0; blockCd = 0; blockX = 0; blockLeft = 0; blocker = -1;
  for (int i = 0; i < NRIDER; i++) {
    riders[i].z = 1500 + i * 2600 + frand(0, 1200);
    riders[i].x = frand(-0.7f, 0.7f);
    riders[i].speed = MAX_SPEED * frand(0.45f, 0.75f);
    riders[i].color = hex(RIVAL_COLORS[i % 10]);
    riders[i].passed = false;
  }
  setBanner("GO");
}

void endRace() {
  state = 2;
  overT = 0;
  score = distM + passes * 50;
  newRank = scores.add(score);
}

void update(float dt) {
  frameN++;
  // input
  bool gas = touchDown;
  float steer = 0;
  if (ctrlMode == 0 && hasImu) {
    float t = tiltValue();
    if (fabsf(t) > 0.04f) steer = constrain(t * 3.2f, -1.0f, 1.0f);
  } else if (touchDown) {
    steer = constrain((touchX - W / 2) / (W / 2.0f) * 1.6f, -1.0f, 1.0f);
  }
  lean += (steer - lean) * 0.2f;

  Seg &s = segs[segIndex(pos + PLAYER_Z)];
  float ratio = speed / MAX_SPEED;
  if (crashT > 0) {
    crashT--;
    speed *= 0.9f;
    if (crashT == 0) playerX = constrain(playerX, -0.9f, 0.9f);
  } else {
    playerX += lean * ratio * dt * 2.0f;
    playerX -= ratio * ratio * s.curve * dt * 2.0f * 0.3f;   // the curve pushes you outward
    float accel = MAX_SPEED / 4.5f, decel = MAX_SPEED / 6.0f;
    if (gas) speed += accel * dt; else speed -= decel * dt;
    if (fabsf(playerX) > 1.0f) {   // on the shoulder or in the dirt
      if (speed > MAX_SPEED * 0.3f) speed -= MAX_SPEED * 0.9f * dt;
      if (fabsf(playerX) > 2.2f) { crashT = 50; setBanner("CRASH"); }
    }
    speed = constrain(speed, 0.0f, MAX_SPEED);
  }
  playerX = constrain(playerX, -2.4f, 2.4f);
  if (bumpT > 0) bumpT--;

  pos += speed * dt;
  distF += speed * dt / 185.0f;   // PURPLE EDIT: keep the fraction, rounding every frame was losing about half the distance
  distM = (uint32_t)distF;

  if (crashT > 0 || ratio < 0.4f) lineT = 0;
  else if (fabsf(playerX - lineX) < 0.18f) lineT += dt;
  else { lineX = playerX; lineT = max(0.0f, lineT - 1.0f); }
  blockCd -= dt;
  if (blocker >= 0) {
    blockLeft -= dt;
    if (blockLeft <= 0 || riders[blocker].z - pos < PLAYER_Z) blocker = -1;
  } else if (lineT > 3.0f && blockCd <= 0) {
    float best = 9000;
    for (int i = 0; i < NRIDER; i++) {
      float ahead = riders[i].z - pos - PLAYER_Z;
      if (ahead > 1800 && ahead < best && riders[i].speed < speed * 0.92f) { best = ahead; blocker = i; }
    }
    if (blocker >= 0) { blockX = constrain(playerX, -1.0f, 1.0f); blockLeft = 4; blockCd = 5; setBanner("MOVE OVER"); }
  }

  // riders: keep their line, ease around each other, get passed
  for (int i = 0; i < NRIDER; i++) {
    Rider &r = riders[i];
    r.z += r.speed * dt;
    if (i == blocker) r.x += constrain(blockX - r.x, -0.7f * dt, 0.7f * dt);
    float dz = r.z - pos;
    if (!r.passed && dz < PLAYER_Z - 50) { r.passed = true; passes++; }
    // contact: same stretch of road, side by side
    // a faster rider coming up from behind goes around you, only the one you run into counts
    if (crashT == 0 && speed > r.speed && fabsf(dz - PLAYER_Z) < SEG_LEN * 0.6f && fabsf(r.x - playerX) < 0.32f) {
      if (bumpT == 0) setBanner("BUMP");
      bumpT = 20;
      if (i == blocker) blocker = -1;
      speed = min(speed, r.speed * 0.8f);
      pos = r.z - PLAYER_Z - SEG_LEN * 0.7f;
    }
    // riders far behind get moved up the road so the pack never runs out
    if (dz < -SEG_LEN * 20) {
      r.z = pos + SEG_LEN * frand(DRAW_DIST + 10, DRAW_DIST + 60);
      r.x = frand(-0.7f, 0.7f);
      r.speed = MAX_SPEED * frand(0.45f, 0.8f);
      r.passed = false;
    }
  }

  // checkpoints add time
  int seg = (int)floorf((pos + PLAYER_Z) / SEG_LEN);
  if (seg >= checkpointSeg) {
    checkpointSeg += CHECK_EVERY;
    timeLeft += 25;
    setBanner("CHECKPOINT +25");
  }
  timeLeft -= dt;
  if (bannerT > 0) bannerT--;
  if (timeLeft <= 0) { timeLeft = 0; endRace(); }
}

// ---------- drawing ----------
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((W - w) / 2, y);
  cv->print(s);
}

void quad(float x1, float y1, float w1, float x2, float y2, float w2, uint16_t c) {
  cv->fillTriangle((int)(x1 - w1), (int)y1, (int)(x1 + w1), (int)y1, (int)(x2 + w2), (int)y2, c);
  cv->fillTriangle((int)(x1 - w1), (int)y1, (int)(x2 + w2), (int)y2, (int)(x2 - w2), (int)y2, c);
}

void project(float wx, float wy, float wz, float camX, float camY, float camZ, Proj &p) {
  float cz = wz - camZ;
  if (cz < 1) cz = 1;
  p.scale = CAM_DEPTH / cz;
  p.sx = W / 2.0f + p.scale * (wx - camX) * W / 2.0f;
  p.sy = H / 2.0f - p.scale * (wy - camY) * H / 2.0f;
  p.sw = p.scale * ROAD_W * W / 2.0f;
}

// a rider seen from behind: two wheels, a fairing in the rider's color, a helmet
void drawBike(float cx, float by, float sc, float leanA, uint16_t col, bool player) {
  float h = 46 * sc, w = 16 * sc;
  if (h < 3) { cv->fillRect((int)cx - 1, (int)by - 2, 2, 2, col); return; }
  float lx = leanA * w * 0.9f;
  int wr = max(1, (int)(w * 0.35f));
  cv->fillCircle((int)(cx), (int)(by - wr), wr, C_INK);
  cv->fillRect((int)(cx - w / 2 + lx * 0.5f), (int)(by - h * 0.62f), (int)w, (int)(h * 0.42f), col);
  cv->drawRect((int)(cx - w / 2 + lx * 0.5f), (int)(by - h * 0.62f), (int)w, (int)(h * 0.42f), C_INK);
  int hr = max(1, (int)(w * 0.3f));
  cv->fillCircle((int)(cx + lx), (int)(by - h * 0.72f), hr, C_PANEL);
  cv->drawCircle((int)(cx + lx), (int)(by - h * 0.72f), hr, C_INK);
  if (player && speed > MAX_SPEED * 0.2f && (frameN / 3) % 2) cv->drawFastHLine((int)(cx - w * 0.6f), (int)by + 1, (int)(w * 1.2f), C_EDGE);
}

void drawRoad() {
  // sky and ground
  for (int y = 0; y < H / 2; y += 4) {
    uint16_t c = y < H / 4 ? C_SKY1 : C_SKY2;
    cv->fillRect(0, y, W, 4, c);
  }
  cv->fillRect(0, H / 2, W, H / 2, C_GROUND1);
  // far hills drift with the curves
  int base = segIndex(pos);
  static float hillOffset = 0;
  hillOffset += segs[base].curve * speed / MAX_SPEED * 0.8f;
  for (int i = 0; i < 6; i++) {
    int hx = (int)fmodf(i * 70 - hillOffset + 4000, W + 80) - 40;
    cv->drawLine(hx, H / 2, hx + 30, H / 2 - 14 - (i % 3) * 5, C_EDGE);
    cv->drawLine(hx + 30, H / 2 - 14 - (i % 3) * 5, hx + 60, H / 2, C_EDGE);
  }

  long absSeg = (long)floorf(pos / SEG_LEN);
  float basePercent = (pos - absSeg * SEG_LEN) / SEG_LEN;
  Seg &pSeg = segs[segIndex(pos + PLAYER_Z)];
  // PURPLE EDIT: slide between road heights, stepping a whole segment at a time made the camera hop on hills
  float pPct = (pos + PLAYER_Z) / SEG_LEN; pPct -= floorf(pPct);
  float camY = pSeg.y + (segs[segIndex(pos + PLAYER_Z + SEG_LEN)].y - pSeg.y) * pPct + CAM_H;
  float camX = playerX * ROAD_W;
  float maxY = H;
  float x = 0, dx = -(segs[base].curve * basePercent);
  static Proj p1[DRAW_DIST + 1];
  static float clip[DRAW_DIST + 1];
  for (int n = 0; n <= DRAW_DIST; n++) {
    Seg &sa = segs[(absSeg + n) % NSEG];
    Seg &sb = segs[(absSeg + n + 1) % NSEG];
    float z1 = (absSeg + n) * SEG_LEN, z2 = z1 + SEG_LEN;
    Proj a, b;
    project(x, sa.y, z1, camX, camY, pos, a);
    project(x + dx, sb.y, z2, camX, camY, pos, b);
    x += dx;
    dx += sa.curve;
    clip[n] = maxY;
    p1[n] = a;
    if (z1 - pos <= CAM_DEPTH) { p1[n].scale = 0; continue; }
    if (b.sy >= maxY || b.sy >= a.sy) continue;
    bool alt = ((absSeg + n) / 3) % 2;
    cv->fillRect(0, (int)b.sy, W, (int)(a.sy - b.sy) + 1, alt ? C_GROUND1 : C_GROUND2);
    quad(a.sx, a.sy, a.sw * 1.16f, b.sx, b.sy, b.sw * 1.16f, C_SHOULDER);
    quad(a.sx, a.sy, a.sw, b.sx, b.sy, b.sw, alt ? C_ROAD1 : C_ROAD2);
    // edge lines in ink, dashed yellow center line
    float ew = max(1.0f, a.sw * 0.02f), ewb = max(0.5f, b.sw * 0.02f);
    quad(a.sx - a.sw, a.sy, ew, b.sx - b.sw, b.sy, ewb, C_INK);
    quad(a.sx + a.sw, a.sy, ew, b.sx + b.sw, b.sy, ewb, C_INK);
    if (((absSeg + n) / 2) % 2) quad(a.sx, a.sy, max(0.6f, a.sw * 0.015f), b.sx, b.sy, max(0.4f, b.sw * 0.015f), C_YELLOW);
    if (((absSeg + n) % CHECK_EVERY) == CHECK_EVERY - 1) quad(a.sx, a.sy, a.sw, b.sx, b.sy, b.sw, C_ORANGE);   // checkpoint stripe
    maxY = b.sy;
  }

  // riders, far to near; size them against the road width at the player's spot
  const float swPlayer = ROAD_W / CAM_H * W / 2.0f;
  for (int n = DRAW_DIST; n > 0; n--) {
    Proj &pp = p1[n];
    if (pp.scale <= 0) continue;
    for (int k = 0; k < NRIDER; k++) {
      Rider &r = riders[k];
      long rn = (long)floorf(r.z / SEG_LEN) - absSeg;
      if (rn != n) continue;
      if (pp.sy > clip[n] + 2) continue;
      drawBike(pp.sx + pp.sw * r.x, pp.sy, pp.sw / swPlayer * 1.05f, 0, r.color, false);
    }
  }

  // the player
  float sc = 1.05f;
  float pyb = H - 8 + (bumpT > 0 ? (frameN % 2) : 0);
  if (crashT > 0) {
    float t = (50 - crashT) / 50.0f;
    drawBike(W / 2 + t * 40 * (playerX > 0 ? 1 : -1), pyb, sc, (playerX > 0 ? 1 : -1) * 1.4f, C_ORANGE, true);
  } else {
    drawBike(W / 2, pyb, sc, lean, C_ORANGE, true);
  }
}

void drawHud() {
  char b[24];
  snprintf(b, sizeof(b), "%d", (int)ceilf(timeLeft));
  cv->setTextSize(3);
  cv->setTextColor(timeLeft < 10 && (frameN / 8) % 2 ? C_RED : C_INK);
  cv->setCursor((W - strlen(b) * 18) / 2, 4);
  cv->print(b);
  snprintf(b, sizeof(b), "%d KMH", (int)(speed / MAX_SPEED * 280));
  cv->setTextSize(1);
  cv->setTextColor(C_INK);
  cv->setCursor(4, 4);
  cv->print(b);
  snprintf(b, sizeof(b), "%lu M", (unsigned long)distM);
  cv->setCursor(4, 14);
  cv->print(b);
  snprintf(b, sizeof(b), "PASSED %lu", (unsigned long)passes);
  cv->setCursor(W - strlen(b) * 6 - 4, 4);
  cv->print(b);
  int bar = (int)(speed / MAX_SPEED * 60);
  cv->drawRect(4, 24, 62, 5, C_EDGE);
  cv->fillRect(5, 25, bar, 3, C_ORANGE);
  if (bannerT > 0) textC(banner, 40, 2, strcmp(banner, "CRASH") == 0 || strcmp(banner, "BUMP") == 0 || strcmp(banner, "MOVE OVER") == 0 ? C_RED : C_ORANGE);
}

struct Btn;
Btn bMenu = { 258, 4, 58, 22 };
Btn bCtrl = { 8, 132, 96, 26 };
Btn bAxis = { 112, 132, 96, 26 };
Btn bFlip = { 216, 132, 96, 26 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 5, C_PANEL);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 5, C_INK);
  int w = strlen(s) * 6;
  cv->setTextSize(1);
  cv->setTextColor(C_INK);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}

void drawTitle() {
  frameN++;
  cv->fillScreen(hex(0xEEF0EC));
  cv->drawFastHLine(0, 118, W, C_EDGE);
  for (int i = 0; i < 8; i++) {
    int x = (int)fmodf(i * 48 - frameN * 2.0f + 4000, W + 40) - 20;
    cv->drawFastHLine(x, 124, 18, C_YELLOW);
  }
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("FAIRING", 14, 5, C_ORANGE);
  textC("MINI", 58, 2, C_INK);
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 80, 1, C_INK);
  if ((millis() / 500) % 2) textC("HOLD THE DECK SIDEWAYS, TAP TO RIDE", 96, 1, C_SOFT);
  if (hasImu) {
    cv->drawRoundRect(60, 108, W - 120, 12, 6, C_EDGE);
    float t = constrain(tiltValue() * 3.2f, -1.0f, 1.0f);
    cv->fillCircle(W / 2 + (int)(t * (W / 2 - 72)), 114, 4, ctrlMode == 0 ? C_ORANGE : C_EDGE);
    drawBtn(bCtrl, ctrlMode == 0 ? "TILT STEER" : "TOUCH STEER");
    drawBtn(bAxis, tiltAxis == 0 ? "AXIS X" : "AXIS Y");
    drawBtn(bFlip, tiltFlip ? "TILT FLIPPED" : "TILT NORMAL");
  }
  textC(ctrlMode == 0 && hasImu ? "TILT TO LEAN, HOLD A FINGER DOWN FOR THROTTLE" : "HOLD LEFT OR RIGHT OF CENTER TO STEER AND GO", H - 10, 1, C_SOFT);
}

void drawResults() {
  drawRoad();
  cv->fillRoundRect(40, 6, W - 80, H - 12, 10, C_PANEL);
  cv->drawRoundRect(40, 6, W - 80, H - 12, 10, C_INK);
  textC("TIME UP", 14, 2, C_ORANGE);
  char b[32];
  snprintf(b, sizeof(b), "%lu M  PASSED %lu", (unsigned long)distM, (unsigned long)passes);
  textC(b, 36, 1, C_SOFT);
  snprintf(b, sizeof(b), "SCORE %lu", (unsigned long)score);
  textC(b, 48, 2, C_INK);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 68, 1, C_ORANGE);
  for (int i = 0; i < scores.count; i++) {
    cv->setTextSize(1);
    cv->setTextColor(i == newRank ? C_ORANGE : C_INK);
    cv->setCursor(70, 82 + i * 12);
    cv->print(scores.list[i].tag);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    cv->setCursor(W - 70 - strlen(b) * 6, 82 + i * 12);
    cv->print(b);
  }
  if (overT > 40 && (millis() / 500) % 2) textC("TAP TO RIDE AGAIN", H - 22, 1, C_INK);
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
  panel = new Arduino_ST7789(bus, PIN_RST, 0, false, PW, PH, 34, 0, 34, 0);
  panel->begin(40000000);
  jd9853Init();
  panel->setRotation(0);
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);
  cv = new Arduino_Canvas(PW, PH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  cv->setRotation(1);
  segs = (Seg *)malloc(sizeof(Seg) * NSEG);
  buildTrack();
  deckInit();
  touchInit();
  imuInit();
  prefs.begin("fairing", false);
  scores.begin(prefs);
  ctrlMode = hasImu ? prefs.getUChar("ctrl", 0) : 1;
  tiltAxis = prefs.getUChar("axis", 1);
  tiltFlip = prefs.getUChar("flip", 0);
  for (int i = 0; i < 10; i++) { imuRead(); delay(5); }
  tiltZero = tiltRaw();
  newRace();
}

bool wasDown = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 25) { delay(1); return; }
  float dt = min(0.05f, (now - lastFrame) / 1000.0f);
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
      else { newRace(); tiltZero = tiltRaw(); state = 1; }
    }
    drawTitle();
  } else if (state == 1) {
    update(dt);
    drawRoad();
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
