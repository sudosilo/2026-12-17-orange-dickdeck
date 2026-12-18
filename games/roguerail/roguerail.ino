// Rogue Rail Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Port of the browser game sudosilo/rogue-rail, the corridor rail shooter, without its music.
// Seven lanes run to the horizon. The ship fires on its own, you switch lanes.
// Shapes, weavers, armored tanks and splitters cost hull if they reach you; shoot them for points.
// Red barriers cannot be shot until Boss 1 is beaten, so dodge them. Sit in one lane too long
// and a barrier comes for you. Fruit is worth big points, shot or caught. Green crosses repair hull.
// Bosses arrive at 66,000 and 150,000. The rail bends and climbs, and the zones change as you go.
// Move: hold the left or right side of the screen, or turn on tilt.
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
uint32_t hsl(float h, float s, float l) {
  h = fmodf(h, 360); if (h < 0) h += 360;
  float c = (1 - fabsf(2 * l - 1)) * s, x = c * (1 - fabsf(fmodf(h / 60, 2) - 1)), m = l - c / 2, r, g, b;
  if (h < 60) { r = c; g = x; b = 0; } else if (h < 120) { r = x; g = c; b = 0; } else if (h < 180) { r = 0; g = c; b = x; }
  else if (h < 240) { r = 0; g = x; b = c; } else if (h < 300) { r = x; g = 0; b = c; } else { r = c; g = 0; b = x; }
  return ((uint32_t)((r + m) * 255) << 16) | ((uint32_t)((g + m) * 255) << 8) | (uint32_t)((b + m) * 255);
}

#define C_INK hex(0x241640)
#define C_SHIP hex(0x00A88A)
#define C_SHIPFILL hex(0xE0FFF8)
#define C_HOT hex(0xFF2A6A)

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

// ---------- world, numbers from the browser version ----------
#define LANES 7
#define HORIZON_R 0.42f
#define SHIP_Y_R 0.80f
#define CX (SW / 2.0f)
#define CAMP_LIMIT 180
#define BARRIER_HP 11
#define BARRIER_HP_UP 6
#define SUPER_HP 33
#define SUPER_HP_UP 18
#define SUPER_SCORE 250000
#define BOSS1_SCORE 66000
#define BOSS2_SCORE 150000
#define BOSS_INTRO 180
#define COUNTDOWN 210
#define REPAIR_AMT 30
#define REPAIR_CHANCE 0.015f
#define ZONE_STEPS 2400
#define ZONE_BLEND 240
#define BULLET_SPD 0.055f

// the bright zones from forever mode
const Zone ZONES[] = {
  { "SUNSET STRIP", { 0x5B4FD9, 0xA978E8, 0xFFB3CF }, { 0xFF9CC4, 0xB07FE8, 0x6A5FE0 }, { 0xFFF2A0, 0xFF7AA8 }, 0xFFFFFF, 0xFF28C8, 0.45f, 0.30f, 0.35f },
  { "ICE CATHEDRAL", { 0x9FD8FF, 0xDFF3FF, 0xFFFFFF }, { 0xFFFFFF, 0xC2E6FF, 0x86BDF2 }, { 0xFFFFFF, 0xA8E0FF }, 0x3A78C8, 0x2A6FD8, 0.12f, 0.45f, 0.10f },
  { "ACID STORM", { 0x4F8A00, 0x9ACD20, 0xDCFF3A }, { 0xD4FF30, 0x8ABD30, 0x4A8A10 }, { 0xFFFFFF, 0xEAFF40 }, 0xF6FFB0, 0xFF3AA0, 1.0f, 0.85f, 1.0f },
  { "CANDY GRID", { 0xFF6FC2, 0xFFB6E4, 0xFFF2FB }, { 0xFFF2FB, 0xA6F2E4, 0x3EC6BE }, { 0xFFFFFF, 0xFFD84A }, 0xFF4FAE, 0x00A8A8, 0.30f, 1.0f, 0.25f }
};
#define NZONES 4

struct FruitDef { const char *name; uint32_t col; int pts; };
const FruitDef FRUITS[] = {
  { "CHERRY", 0xFF2A4A, 1000 }, { "APPLE", 0xFF3B30, 750 }, { "BANANA", 0xFFD81A, 1250 }, { "MELON", 0xFF5A7A, 1500 },
  { "GRAPES", 0x9B4DFF, 2000 }, { "ORANGE", 0xFF9A1A, 800 }, { "PINEAPPLE", 0xFFC21A, 3000 }
};
#define NFRUITS 7
enum { K_BASIC, K_WEAVER, K_TANK, K_SPLITTER, K_SHARD, K_FRUIT, K_BLOCK };
const int KIND_PTS[] = { 100, 150, 300, 200, 60, 0, 0 };

#define MAXOBS 40
#define MAXBUL 16
#define MAXPART 90
#define MAXPOP 6
Obs obs[MAXOBS];
Bullet bul[MAXBUL];
Part parts[MAXPART]; int partHead = 0;
Pop pops[MAXPOP]; int popHead = 0;
Pickup repair;
Boss boss;

uint32_t score = 0; int health = 100, level = 1, combo = 1, comboTimer = 0;
uint32_t frame = 0; int spawnTimer = 0, spawnInterval = 95;
int shipLane = 3, laneCD = 0, autoShoot = 0, warningTimer = 0, stationary = 0, lastLane = 3;
float shipX, shipTilt = 0;
bool dead = false; int deadT = 0;
bool bossDef1 = false, bossDef2 = false;
int bossIntro = 0, countdown = 0;
int zoneIdx = 0, zonePrev = 0, zoneTimer = ZONE_STEPS, zoneBanner = 0; float zoneBlend = 1;
float bendX = 0, bendY = 0, bendTX = 0, bendTY = 0; int bendTimer = 0;
const char *warnText = ""; uint16_t warnCol = 0;
uint8_t state = 0;   // 0 title, 1 run, 2 results
int newRank = -1, overT = 0;
bool moveLeft = false, moveRight = false;

float frand() { return (esp_random() & 0xFFFF) / 65536.0f; }
float laneWx(int lane) { return (lane / (float)(LANES - 1)) * 2 - 1; }
float laneToX(int lane) { return CX + laneWx(lane) * SW * 0.40f; }

Proj project(float wx, float wz) {
  float hy = SH * HORIZON_R, sy = SH * SHIP_Y_R, t = 1 - wz, halfW = SW * 0.40f, halfH = SW * 0.035f;
  float b = wz > 0 ? wz * wz : 0;
  Proj p;
  p.sx = CX + wx * (halfW * t + halfH * (1 - t)) + bendX * SW * 0.34f * b;
  p.sy = hy + (sy - hy) * t + bendY * SH * 0.11f * b;
  p.scale = t;
  return p;
}

float zoneMixf(float a, float b) { return a + (b - a) * zoneBlend; }
float zCurve() { return zoneMixf(ZONES[zonePrev].curve, ZONES[zoneIdx].curve); }
float zHill() { return zoneMixf(ZONES[zonePrev].hill, ZONES[zoneIdx].hill); }
float zChaos() { return zoneMixf(ZONES[zonePrev].chaos, ZONES[zoneIdx].chaos); }
uint32_t zcol(const uint32_t &prevC, const uint32_t &curC) { return mixc(prevC, curC, zoneBlend); }

void updateZone() {
  if (zoneBlend < 1) zoneBlend = min(1.0f, zoneBlend + 1.0f / ZONE_BLEND);
  if (zoneBanner > 0) zoneBanner--;
  if (countdown > 0 || dead) return;
  if (--zoneTimer <= 0) { zonePrev = zoneIdx; zoneIdx = (zoneIdx + 1) % NZONES; zoneBlend = 0; zoneTimer = ZONE_STEPS; zoneBanner = 150; }
}
void updateBend() {
  if (--bendTimer <= 0) { bendTX = (frand() * 2 - 1) * zCurve(); bendTY = (frand() * 2 - 1) * zHill(); bendTimer = 150 + (int)(frand() * 260); }
  float k = 0.006f + zChaos() * 0.01f;
  bendX += (bendTX - bendX) * k; bendY += (bendTY - bendY) * k;
}

void spawnExplosion(float x, float y, uint32_t col, int n) {
  uint16_t c = hex(col);
  for (int i = 0; i < n; i++) {
    float a = frand() * 6.283f, sp = 1 + frand() * 4;
    parts[partHead] = { x, y, cosf(a) * sp, sinf(a) * sp, 1, 0.03f + frand() * 0.03f, 1.5f + frand() * 2.5f, c };
    partHead = (partHead + 1) % MAXPART;
  }
}
void popup(float x, float y, const char *t, uint32_t col) {
  Pop &p = pops[popHead]; popHead = (popHead + 1) % MAXPOP;
  p.x = x; p.y = y; p.life = 1; p.col = hex(col);
  strncpy(p.text, t, sizeof(p.text) - 1); p.text[sizeof(p.text) - 1] = 0;
}
void addScore(int pts) { score += pts; combo = min(combo + 1, 8); comboTimer = 160; }

Obs *freeObs() { for (int i = 0; i < MAXOBS; i++) if (!obs[i].on) return &obs[i]; return nullptr; }
void makeEnemy(uint8_t kind, int lane, float wz, float speed) {
  Obs *o = freeObs(); if (!o) return;
  memset(o, 0, sizeof(Obs));
  o->on = true; o->kind = kind; o->lane = lane; o->wx = laneWx(lane); o->wz = wz; o->speed = speed;
  o->shape = esp_random() % 6; o->hue = frand() * 320; o->hp = o->maxHp = 1;
  o->rotSpd = (frand() - 0.5f) * 0.07f;
  if (kind == K_TANK) { o->hp = o->maxHp = 3; o->hue = 28; o->rotSpd = 0; }
  if (kind == K_SPLITTER) { o->hp = o->maxHp = 2; o->hue = 300; }
  if (kind == K_WEAVER) { o->hue = 180; o->rotSpd = 0; o->weaveT = 40 + frand() * 40; }
  if (kind == K_SHARD) { o->hue = 320; o->rotSpd = 0.15f; }
  if (kind == K_FRUIT) { o->fruit = esp_random() % NFRUITS; o->rotSpd = 0; }
}
void makeBlock(int lane, float speed, bool super, bool warned) {
  Obs *o = freeObs(); if (!o) return;
  memset(o, 0, sizeof(Obs));
  o->on = true; o->kind = K_BLOCK; o->block = true; o->super = super; o->lane = lane; o->wx = laneWx(lane); o->wz = 0.97f; o->speed = speed;
  o->hp = o->maxHp = super ? (bossDef2 ? SUPER_HP_UP : SUPER_HP) : (bossDef2 ? BARRIER_HP_UP : BARRIER_HP);
  o->warned = warned;
}
void spawnObstacle() {
  int lane = esp_random() % LANES;
  bool isBlock = frand() < 0.10f, isSuper = !isBlock && score >= SUPER_SCORE && frand() < 0.05f;
  float speed = 0.004f + level * 0.00028f + frand() * 0.001f;
  if (isBlock || isSuper) { makeBlock(lane, speed, isSuper, false); return; }
  float r = frand(); uint8_t kind = K_BASIC;
  if (r < 0.06f) kind = K_FRUIT;
  else if (level >= 3 && r < 0.18f) kind = K_WEAVER;
  else if (level >= 4 && r < 0.28f) kind = K_TANK;
  else if (level >= 5 && r < 0.36f) kind = K_SPLITTER;
  makeEnemy(kind, lane, 0.97f, kind == K_TANK ? speed * 0.8f : speed);
}

void killObstacle(Obs &o, float sx, float sy) {
  char b[24];
  if (o.block) {
    spawnExplosion(sx, sy, 0xFF4400, 20); spawnExplosion(sx, sy, 0xFFAA00, 12);
    int pts = 500 * combo; snprintf(b, sizeof(b), "+%d", pts); popup(sx, sy - 14, b, 0xC08000); addScore(pts); return;
  }
  if (o.kind == K_FRUIT) {
    const FruitDef &f = FRUITS[o.fruit];
    spawnExplosion(sx, sy, f.col, 18); spawnExplosion(sx, sy, 0xFFFFFF, 6);
    int pts = f.pts * combo; snprintf(b, sizeof(b), "+%d %s", pts, f.name); popup(sx, sy - 14, b, f.col); addScore(pts); return;
  }
  int pts = KIND_PTS[o.kind] * combo;
  spawnExplosion(sx, sy, hsl(o.hue, 1, 0.55f), o.kind == K_TANK ? 22 : 14);
  if (o.kind == K_TANK || o.kind == K_SPLITTER) { snprintf(b, sizeof(b), "+%d", pts); popup(sx, sy - 12, b, hsl(o.hue, 1, 0.4f)); }
  if (o.kind == K_SPLITTER) {
    for (int d = -1; d <= 1; d += 2) { int l = o.lane + d; if (l >= 0 && l < LANES) makeEnemy(K_SHARD, l, o.wz, o.speed * 1.15f); }
  }
  if (health < 100 && !repair.on && frand() < REPAIR_CHANCE) repair = { true, o.wx, o.wz, o.lane };
  addScore(pts);
}

void triggerDeath(float x, float y) {
  if (dead) return;
  dead = true; deadT = 0; health = 0;
  for (int i = 0; i < 4; i++) spawnExplosion(x, y, i % 2 ? 0xFF2A6A : 0xFFAA00, 20);
}
void takeDamage(int amt) {
  health = max(0, health - amt);
  if (health <= 0) triggerDeath(shipX, SH * SHIP_Y_R);
}

void triggerBoss(int n) {
  bossIntro = BOSS_INTRO;
  for (auto &o : obs) o.on = false;
  for (auto &b : bul) b.on = false;
  boss = {};
  boss.on = true; boss.arriving = true; boss.num = n; boss.wz = 0.99f; boss.targetWz = 0.55f; boss.lane = 3;
  boss.hp = boss.maxHp = n == 1 ? 60 : 100; boss.shootT = 90; boss.driftDir = 1;
  warnText = n == 1 ? "BOSS 1" : "BOSS 2"; warnCol = C_HOT; warningTimer = 120;
}
void updateBoss() {
  if (!boss.on || boss.dead) return;
  if (bossIntro > 0) bossIntro--;
  if (boss.arriving) { boss.wz -= 0.003f; if (boss.wz <= boss.targetWz) { boss.wz = boss.targetWz; boss.arriving = false; } }
  float r = boss.hp / (float)boss.maxHp;
  boss.phase = r > 0.66f ? 0 : r > 0.33f ? 1 : 2;
  boss.rot += 0.012f + boss.phase * 0.008f;
  if (!boss.arriving && boss.phase >= 1) {
    boss.drift += 0.018f * boss.driftDir;
    if (fabsf(boss.drift) > 0.55f) boss.driftDir *= -1;
    boss.wx = boss.drift;
    boss.lane = constrain((int)roundf(((boss.wx + 1) / 2) * (LANES - 1)), 0, LANES - 1);
  }
  if (!boss.arriving && --boss.shootT <= 0) {
    boss.shootT = boss.phase == 0 ? 80 : boss.phase == 1 ? 55 : 35;
    int lanes[3], n = 0;
    if (boss.phase == 0) lanes[n++] = boss.lane;
    else if (boss.phase == 1) { lanes[n++] = max(0, boss.lane - 1); lanes[n++] = min(LANES - 1, boss.lane + 1); }
    else { lanes[n++] = boss.lane; lanes[n++] = max(0, boss.lane - 2); lanes[n++] = min(LANES - 1, boss.lane + 2); }
    for (int i = 0; i < n; i++) {
      Obs *o = freeObs(); if (!o) break;
      memset(o, 0, sizeof(Obs));
      o->on = true; o->kind = K_BASIC; o->shape = 2; o->bossShot = true; o->lane = lanes[i]; o->wx = laneWx(lanes[i]);
      o->wz = boss.wz + 0.015f; o->speed = 0.006f + boss.phase * 0.002f; o->hue = boss.num == 1 ? 0 : 280; o->hp = o->maxHp = 1; o->rotSpd = 0.1f; o->warned = true;
    }
  }
  // bullets into the boss
  Proj bp = project(boss.wx, boss.wz);
  for (auto &b : bul) {
    if (!b.on || boss.arriving) continue;
    if (fabsf(b.wx - boss.wx) < 0.42f && b.wz >= boss.wz - 0.03f) {
      b.on = false; boss.hp--;
      spawnExplosion(bp.sx + (frand() - 0.5f) * 30, bp.sy, boss.num == 1 ? 0xFF2A4A : 0xA040FF, 4);
      if (boss.hp <= 0) {
        boss.dead = true; boss.on = false;
        for (int i = 0; i < 5; i++) spawnExplosion(bp.sx + (frand() - 0.5f) * 50, bp.sy + (frand() - 0.5f) * 20, i % 2 ? 0xFFFFFF : 0xFF2A6A, 14);
        if (boss.num == 1) { bossDef1 = true; warnText = "BARRIERS NOW BREAKABLE"; }
        else { bossDef2 = true; warnText = "GUN UPGRADED"; }
        warnCol = C_SHIP; warningTimer = 150;
        break;
      }
    }
  }
}

void newRun() {
  score = 0; health = 100; level = 1; combo = 1; comboTimer = 0; frame = 0; spawnTimer = 0; spawnInterval = 95;
  shipLane = 3; laneCD = 0; autoShoot = 0; warningTimer = 0; dead = false; stationary = 0; lastLane = 3;
  bossDef1 = bossDef2 = false; boss = {}; bossIntro = 0;
  for (auto &o : obs) o.on = false;
  for (auto &b : bul) b.on = false;
  for (auto &p : parts) p.life = 0;
  for (auto &p : pops) p.life = 0;
  repair.on = false;
  shipX = laneToX(shipLane); shipTilt = 0;
  zoneIdx = zonePrev = 0; zoneBlend = 1; zoneTimer = ZONE_STEPS; zoneBanner = 150;
  bendX = bendY = bendTX = bendTY = 0; bendTimer = 240;
  countdown = COUNTDOWN; newRank = -1;
}
void endRun() { state = 2; overT = 0; newRank = score > 0 ? scores.add(score) : -1; }

// one 60 Hz step of the game
void step() {
  frame++;
  if (!dead) {
    if (laneCD > 0) laneCD--;
    if (laneCD == 0) {
      if (moveLeft && !moveRight) { shipLane = max(0, shipLane - 1); laneCD = 9; }
      if (moveRight && !moveLeft) { shipLane = min(LANES - 1, shipLane + 1); laneCD = 9; }
    }
  }
  if (countdown > 0) countdown--;
  if (!dead && countdown == 0) {
    if (--autoShoot <= 0) {
      for (auto &b : bul) if (!b.on) { b = { true, laneWx(shipLane), 0.03f }; break; }
      autoShoot = 8;
    }
    if (shipLane == lastLane) {
      if (++stationary == CAMP_LIMIT && !boss.on) { makeBlock(shipLane, 0.006f, false, true); warnText = "!! MOVE !!"; warnCol = C_HOT; warningTimer = 60; }
    } else { stationary = 0; lastLane = shipLane; }
  }
  if (comboTimer > 0 && --comboTimer == 0) combo = 1;
  float target = laneToX(shipLane), diff = target - shipX;
  shipX += diff * 0.2f; shipTilt += (diff * 0.45f - shipTilt) * 0.14f;
  level = 1 + score / 2500;
  spawnInterval = max(32, 95 - level * 7);
  if (!dead && !boss.on) {
    if (!bossDef1 && score >= BOSS1_SCORE) triggerBoss(1);
    else if (bossDef1 && !bossDef2 && score >= BOSS2_SCORE) triggerBoss(2);
  }
  if (!dead && !boss.on && bossIntro == 0 && countdown == 0) {
    if (--spawnTimer <= 0) { spawnObstacle(); spawnTimer = spawnInterval; }
  }
  updateZone();
  updateBend();
  if (warningTimer > 0) warningTimer--;

  // barriers heal if you leave their lane before breaking them
  if (bossDef1) for (auto &o : obs) if (o.on && o.block && o.lane != shipLane && o.hp < o.maxHp) o.hp = o.maxHp;

  for (auto &o : obs) {
    if (!o.on) continue;
    o.wz -= o.speed; o.rot += o.rotSpd;
    if (o.flash) o.flash--;
    if (o.kind == K_WEAVER) {
      o.weaveT -= 1;
      if (o.weaveT <= 0 && o.wz > 0.15f) { int dir = o.lane == 0 ? 1 : o.lane == LANES - 1 ? -1 : (frand() < 0.5f ? -1 : 1); o.lane += dir; o.weaveT = 45 + frand() * 45; }
      o.wx += (laneWx(o.lane) - o.wx) * 0.09f;
    }
    if (!o.warned && o.wz < 0.45f && o.block) { o.warned = true; warnText = "!! BARRIER !!"; warnCol = C_HOT; warningTimer = 45; }
    if (o.wz <= 0.04f) {
      if (o.lane == shipLane && !dead) {
        Proj p = project(o.wx, 0.06f);
        if (o.block) triggerDeath(p.sx, p.sy);
        else if (o.kind == K_FRUIT) {
          const FruitDef &f = FRUITS[o.fruit]; int pts = f.pts * 2; char b[24];
          spawnExplosion(p.sx, p.sy, f.col, 16); snprintf(b, sizeof(b), "CAUGHT +%d", pts); popup(p.sx, p.sy - 24, b, f.col); addScore(pts);
        } else { spawnExplosion(p.sx, p.sy, hsl(o.hue, 1, 0.55f), 12); takeDamage(o.kind == K_TANK ? 22 : o.kind == K_SHARD ? 8 : 14); }
      }
      o.on = false;
    }
  }
  if (!dead) {
    for (auto &b : bul) {
      if (!b.on) continue;
      float prev = b.wz; b.wz += BULLET_SPD;
      if (b.wz > 0.97f) { b.on = false; continue; }
      for (auto &o : obs) {
        if (!o.on) continue;
        if (o.block && !bossDef1) continue;
        if (fabsf(o.wx - b.wx) > 0.18f) continue;
        if (o.wz < prev - 0.03f || o.wz > b.wz + 0.02f) continue;
        Proj p = project(o.wx, o.wz);
        o.hp--; o.flash = 5;
        if (o.hp <= 0) { o.on = false; killObstacle(o, p.sx, p.sy); }
        else spawnExplosion(p.sx, p.sy, 0xFFFFFF, 3);
        b.on = false; break;
      }
    }
  }
  if (boss.on) updateBoss();
  if (repair.on) {
    repair.wz -= 0.006f;
    if (repair.wz <= 0.05f) {
      if (repair.lane == shipLane && !dead) { health = min(100, health + REPAIR_AMT); Proj p = project(repair.wx, 0.06f); popup(p.sx, p.sy - 24, "HULL +30", 0x1A9A40); }
      repair.on = false;
    }
  }
  for (auto &p : parts) { if (p.life <= 0) continue; p.x += p.vx; p.y += p.vy; p.vx *= 0.92f; p.vy *= 0.92f; p.life -= p.decay; }
  for (auto &p : pops) { if (p.life <= 0) continue; p.y -= 0.6f; p.life -= 0.012f; }
  if (dead && ++deadT > 90) endRun();
}

// ---------- drawing ----------
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}
void textAt(const char *s, int x, int y, uint16_t col) { cv->setTextSize(1); cv->setTextColor(col); cv->setCursor(x, y); cv->print(s); }

void polyRot(float x, float y, float r, int n, float rot, uint16_t col, bool fill) {
  float px0 = 0, py0 = 0, fx0 = 0, fy0 = 0;
  for (int i = 0; i <= n; i++) {
    float a = rot + i * 6.2832f / n - 1.5708f, X = x + cosf(a) * r, Y = y + sinf(a) * r;
    if (i == 0) { fx0 = X; fy0 = Y; } else { if (fill) cv->fillTriangle(x, y, px0, py0, X, Y, col); cv->drawLine(px0, py0, X, Y, col); }
    px0 = X; py0 = Y;
  }
}

void drawBackdrop() {
  const Zone &a = ZONES[zonePrev], &b = ZONES[zoneIdx];
  int hy = (int)(SH * HORIZON_R + bendY * SH * 0.11f);
  hy = constrain(hy, 60, 200);
  uint32_t s0 = zcol(a.sky[0], b.sky[0]), s1 = zcol(a.sky[1], b.sky[1]), s2 = zcol(a.sky[2], b.sky[2]);
  for (int y = 0; y < hy; y++) {
    float t = y / (float)hy;
    cv->drawFastHLine(0, y, SW, hex(t < 0.5f ? mixc(s0, s1, t * 2) : mixc(s1, s2, (t - 0.5f) * 2)));
  }
  // sun with stripes, sitting on the horizon
  int sx = (int)(CX + bendX * SW * 0.34f), sr = 34;
  uint32_t u0 = zcol(a.sun[0], b.sun[0]), u1 = zcol(a.sun[1], b.sun[1]);
  for (int dy = -sr; dy <= 0; dy++) {
    int y = hy + dy - 4; if (y < 0) continue;
    if (dy > -sr / 2 && ((dy + sr) % 6) < 2) continue;
    int w = (int)sqrtf(sr * sr - dy * dy);
    cv->drawFastHLine(sx - w, y, 2 * w, hex(mixc(u0, u1, (dy + sr) / (float)sr)));
  }
  uint32_t f0 = zcol(a.floor[0], b.floor[0]), f1 = zcol(a.floor[1], b.floor[1]), f2 = zcol(a.floor[2], b.floor[2]);
  for (int y = hy; y < SH; y++) {
    float t = (y - hy) / (float)(SH - hy);
    cv->drawFastHLine(0, y, SW, hex(t < 0.5f ? mixc(f0, f1, t * 2) : mixc(f1, f2, (t - 0.5f) * 2)));
  }
  // grid lines sliding toward you
  uint16_t gc = hex(mixc(f1, zcol(a.grid, b.grid), 0.5f));
  float off = fmodf(frame * 0.012f, 0.1f);
  for (float z = 0.96f - off; z > 0.02f; z -= 0.1f) {
    Proj l = project(-1.15f, z), r = project(1.15f, z);
    cv->drawLine(l.sx, l.sy, r.sx, r.sy, gc);
  }
  // lane rails, bent with the track
  uint16_t lc = hex(zcol(a.lane, b.lane));
  for (int l = 0; l < LANES; l++) {
    bool edge = l == 0 || l == LANES - 1;
    float o = laneWx(l);
    Proj p0 = project(o, 0.96f);
    for (int k = 1; k <= 12; k++) {
      Proj p1 = project(o, 0.96f - 0.94f * k / 12);
      cv->drawLine(p0.sx, p0.sy, p1.sx, p1.sy, edge ? lc : gc);
      if (edge) cv->drawLine(p0.sx + 1, p0.sy, p1.sx + 1, p1.sy, lc);
      p0 = p1;
    }
  }
  // your lane glows a little
  float ao = laneWx(shipLane);
  Proj a0 = project(ao - 0.14f, 0.5f), a1 = project(ao + 0.14f, 0.5f), b0 = project(ao - 0.14f, 0.05f), b1 = project(ao + 0.14f, 0.05f);
  cv->drawLine(a0.sx, a0.sy, b0.sx, b0.sy, hex(0x00E0C0));
  cv->drawLine(a1.sx, a1.sy, b1.sx, b1.sy, hex(0x00E0C0));
}

void drawObstacle(Obs &o) {
  Proj p = project(o.wx, o.wz);
  float r = max(1.5f, 18 * p.scale);
  uint16_t col = o.flash ? 0xFFFF : hex(hsl(o.hue, 1, 0.5f));
  if (o.block) {
    float hw = r * 1.4f, hh = r * 0.72f;
    uint16_t c = o.super ? hex(hsl(frame * 4, 1, 0.55f)) : hex(0xFF2A2A);
    cv->fillRect(p.sx - hw, p.sy - hh, hw * 2, hh * 2, hex(o.super ? hsl(frame * 4, 1, 0.85f) : 0xFFD0D0));
    cv->drawRect(p.sx - hw, p.sy - hh, hw * 2, hh * 2, c);
    cv->drawRect(p.sx - hw + 1, p.sy - hh + 1, hw * 2 - 2, hh * 2 - 2, c);
    cv->drawLine(p.sx - hw, p.sy - hh, p.sx + hw, p.sy + hh, c);
    cv->drawLine(p.sx + hw, p.sy - hh, p.sx - hw, p.sy + hh, c);
    if (bossDef1 && o.hp < o.maxHp) { int w = (int)(hw * 2 * o.hp / o.maxHp); cv->fillRect(p.sx - hw, p.sy - hh - 4, w, 2, hex(0xFFAA00)); }
    return;
  }
  if (o.kind == K_FRUIT) {
    const FruitDef &f = FRUITS[o.fruit];
    cv->fillCircle(p.sx, p.sy, r * 0.75f, hex(f.col));
    cv->drawCircle(p.sx, p.sy, r * 0.75f, hex(0x3A1C10));
    cv->fillCircle(p.sx - r * 0.25f, p.sy - r * 0.25f, max(1.0f, r * 0.18f), 0xFFFF);
    cv->fillTriangle(p.sx, p.sy - r * 0.7f, p.sx + r * 0.4f, p.sy - r * 0.9f, p.sx + r * 0.15f, p.sy - r * 0.6f, hex(0x2FBF3A));
    return;
  }
  if (o.kind == K_TANK) {
    cv->fillRect(p.sx - r, p.sy - r * 0.8f, r * 2, r * 1.6f, hex(0xFFE0C0));
    cv->drawRect(p.sx - r, p.sy - r * 0.8f, r * 2, r * 1.6f, col);
    cv->drawRect(p.sx - r * 0.6f, p.sy - r * 0.5f, r * 1.2f, r, col);
    for (int i = 0; i < o.hp; i++) cv->fillRect(p.sx - r + 2 + i * 4, p.sy - r * 0.8f - 4, 3, 2, col);
    return;
  }
  if (o.kind == K_WEAVER) {
    for (int i = -2; i < 2; i++) cv->drawLine(p.sx + i * r * 0.5f, p.sy + ((i & 1) ? -r * 0.5f : r * 0.5f), p.sx + (i + 1) * r * 0.5f, p.sy + ((i & 1) ? r * 0.5f : -r * 0.5f), col);
    cv->fillCircle(p.sx, p.sy, max(1.0f, r * 0.3f), col);
    return;
  }
  if (o.kind == K_SPLITTER) { polyRot(p.sx - r * 0.35f, p.sy, r * 0.6f, 4, o.rot, col, false); polyRot(p.sx + r * 0.35f, p.sy, r * 0.6f, 4, -o.rot, col, false); return; }
  if (o.kind == K_SHARD) { polyRot(p.sx, p.sy, r * 0.6f, 3, o.rot, col, true); return; }
  // basic shapes
  switch (o.shape) {
    case 0: polyRot(p.sx, p.sy, r, 4, o.rot, col, false); break;
    case 1: polyRot(p.sx, p.sy, r, 6, o.rot, col, false); break;
    case 2: cv->drawCircle(p.sx, p.sy, r, col); cv->drawCircle(p.sx, p.sy, max(1.0f, r * 0.5f), col); break;
    case 3: polyRot(p.sx, p.sy, r, 3, o.rot, col, false); break;
    case 4: for (int i = 0; i < 5; i++) { float a = o.rot + i * 1.2566f; cv->drawLine(p.sx, p.sy, p.sx + cosf(a) * r, p.sy + sinf(a) * r, col); } break;
    default: cv->drawLine(p.sx - r, p.sy, p.sx + r, p.sy, col); cv->drawLine(p.sx, p.sy - r, p.sx, p.sy + r, col); cv->drawLine(p.sx - r, p.sy + 1, p.sx + r, p.sy + 1, col); break;
  }
}

void drawBossShape() {
  if (!boss.on) return;
  Proj p = project(boss.wx, boss.wz);
  float r = max(4.0f, 36 * p.scale);
  uint16_t c1 = hex(boss.num == 1 ? 0xFF2A4A : 0xA040FF), c2 = hex(boss.num == 1 ? 0xFFB000 : 0x40D0FF);
  polyRot(p.sx, p.sy, r, 8, boss.rot, c1, false);
  polyRot(p.sx, p.sy, r * 0.65f, 6, -boss.rot * 1.5f, c2, false);
  cv->fillCircle(p.sx, p.sy, r * 0.25f, c1);
  int w = 120, x = (SW - w) / 2, y = 24;
  cv->drawRect(x, y, w, 5, C_INK);
  cv->fillRect(x + 1, y + 1, (w - 2) * boss.hp / boss.maxHp, 3, c1);
}

void drawShip() {
  float sy = SH * SHIP_Y_R, x = shipX, t = shipTilt * 0.18f, ct = cosf(t), st = sinf(t);
  auto R = [&](float dx, float dy, float &ox, float &oy) { ox = x + dx * ct - dy * st; oy = sy + dx * st + dy * ct; };
  float ax, ay, bx, by, cx2, cy2, dx2, dy2;
  R(0, -18, ax, ay); R(15, 10, bx, by); R(0, 4, cx2, cy2); R(-15, 10, dx2, dy2);
  cv->fillTriangle(ax, ay, bx, by, cx2, cy2, C_SHIPFILL);
  cv->fillTriangle(ax, ay, dx2, dy2, cx2, cy2, C_SHIPFILL);
  cv->drawLine(ax, ay, bx, by, C_SHIP); cv->drawLine(bx, by, cx2, cy2, C_SHIP);
  cv->drawLine(cx2, cy2, dx2, dy2, C_SHIP); cv->drawLine(dx2, dy2, ax, ay, C_SHIP);
  float wx1, wy1, wx2, wy2;
  R(15, 10, bx, by); R(26, 17, wx1, wy1); R(14, 17, wx2, wy2); cv->drawTriangle(bx, by, wx1, wy1, wx2, wy2, C_SHIP);
  R(-15, 10, bx, by); R(-26, 17, wx1, wy1); R(-14, 17, wx2, wy2); cv->drawTriangle(bx, by, wx1, wy1, wx2, wy2, C_SHIP);
  R(0, -5, ax, ay); cv->fillCircle(ax, ay, 3, hex(0x00FFCC));
  float fl = 6 + frand() * 8; R(-5, 10, ax, ay); R(0, 10 + fl, bx, by); R(5, 10, cx2, cy2);
  cv->drawLine(ax, ay, bx, by, hex(hsl(170 + frand() * 50, 1, 0.5f))); cv->drawLine(bx, by, cx2, cy2, hex(hsl(170 + frand() * 50, 1, 0.5f)));
}

void drawHud() {
  char b[32];
  snprintf(b, sizeof(b), "%06lu", (unsigned long)score);
  cv->setTextSize(2); cv->setTextColor(C_INK); cv->setCursor(4, 4); cv->print(b);
  snprintf(b, sizeof(b), "LV %02d", level);
  textAt(b, SW - 34, 4, C_INK);
  if (combo > 1) { snprintf(b, sizeof(b), "X%d", combo); textAt(b, SW - 34, 14, C_HOT); }
  // hull bar
  int w = 70, x = 4, y = 22;
  cv->drawRect(x, y, w, 6, C_INK);
  cv->fillRect(x + 1, y + 1, (w - 2) * health / 100, 4, health > 40 ? hex(0x00C090) : C_HOT);
  textAt("HULL", x + w + 4, y - 1, C_INK);
}

void drawRun() {
  drawBackdrop();
  // far things first
  Obs *order[MAXOBS]; int n = 0;
  for (auto &o : obs) if (o.on) order[n++] = &o;
  for (int i = 1; i < n; i++) { Obs *k = order[i]; int j = i - 1; while (j >= 0 && order[j]->wz < k->wz) { order[j + 1] = order[j]; j--; } order[j + 1] = k; }
  drawBossShape();
  for (int i = 0; i < n; i++) drawObstacle(*order[i]);
  if (repair.on) { Proj p = project(repair.wx, repair.wz); float r = max(2.0f, 10 * p.scale); cv->fillRect(p.sx - r, p.sy - r / 3, r * 2, r * 2 / 3, hex(0x1AC050)); cv->fillRect(p.sx - r / 3, p.sy - r, r * 2 / 3, r * 2, hex(0x1AC050)); }
  for (auto &b : bul) {
    if (!b.on) continue;
    Proj a = project(b.wx, b.wz), c = project(b.wx, max(0.0f, b.wz - 0.05f));
    cv->drawLine(c.sx, c.sy, a.sx, a.sy, hex(0x00B894));
    cv->drawLine(c.sx + 1, c.sy, a.sx + 1, a.sy, hex(0x00FFCC));
  }
  if (!dead) drawShip();
  for (auto &p : parts) if (p.life > 0) { int r = max(1, (int)(p.size * p.life)); cv->fillCircle(p.x, p.y, r, p.col); }
  for (auto &p : pops) if (p.life > 0) textAt(p.text, (int)p.x - strlen(p.text) * 3, (int)p.y, p.col);
  drawHud();
  if (countdown > 0) {
    if (countdown > 30) { char b[4]; snprintf(b, sizeof(b), "%d", (countdown - 30) / 60 + 1); textC(b, 110, 5, C_INK); }
    else textC("GO", 110, 5, C_SHIP);
  }
  if (zoneBanner > 0 && (zoneBanner / 8) % 2) textC(ZONES[zoneIdx].name, 60, 1, C_INK);
  if (warningTimer > 0 && (warningTimer % 8) < 4) textC(warnText, 74, 1, warnCol);
}

Btn bMenu = { 112, 4, 56, 20 };
Btn bCtrl = { 16, 230, 140, 24 }, bAxis = { 16, 258, 68, 20 }, bFlip = { 88, 258, 68, 20 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 6, 0xFFFF);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 6, C_INK);
  int w = strlen(s) * 6;
  cv->setTextSize(1);
  cv->setTextColor(C_INK);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}

void drawTitle() {
  frame++;
  updateBend();
  drawBackdrop();
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("ROGUE", 40, 4, C_INK);
  textC("RAIL", 78, 4, C_HOT);
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 120, 1, C_INK);
  shipX = CX; shipTilt = sinf(frame * 0.05f) * 8;
  drawShip();
  if ((millis() / 500) % 2) textC("TAP TO RUN", 290, 1, C_INK);
  drawBtn(bCtrl, ctrlMode == 0 && hasImu ? "TILT STEER" : (hasImu ? "TOUCH STEER" : "HOLD LEFT OR RIGHT"));
  if (hasImu) { drawBtn(bAxis, tiltAxis == 0 ? "AXIS X" : "AXIS Y"); drawBtn(bFlip, tiltFlip ? "FLIPPED" : "NORMAL"); }
}

void drawResults() {
  drawBackdrop();
  cv->fillRoundRect(10, 40, SW - 20, 236, 10, 0xFFFF);
  cv->drawRoundRect(10, 40, SW - 20, 236, 10, C_INK);
  textC("HULL GONE", 52, 2, C_HOT);
  char b[32];
  snprintf(b, sizeof(b), "%lu", (unsigned long)score);
  textC(b, 78, 2, C_INK);
  snprintf(b, sizeof(b), "LEVEL %d", level);
  textC(b, 100, 1, C_INK);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 114, 1, C_HOT);
  textC("HIGH SCORES", 132, 1, C_INK);
  cv->drawFastHLine(24, 143, SW - 48, C_INK);
  for (int i = 0; i < scores.count; i++) {
    textAt(scores.list[i].tag, 22, 150 + i * 16, i == newRank ? C_HOT : C_INK);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    textAt(b, SW - 22 - strlen(b) * 6, 150 + i * 16, i == newRank ? C_HOT : C_INK);
  }
  if (scores.count == 0) textC("NONE YET", 154, 1, C_INK);
  if (overT > 40 && (millis() / 500) % 2) textC("TAP TO RUN AGAIN", 254, 1, C_INK);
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


float tiltZero0 = 0;
void readControls() {
  moveLeft = moveRight = false;
  if (ctrlMode == 0 && hasImu) {
    float t = tiltValue();
    // tilt picks a lane directly, like leaning the ship across the rail
    int want = constrain((int)roundf(3 + t / 0.12f), 0, LANES - 1);
    if (want < shipLane) moveLeft = true; else if (want > shipLane) moveRight = true;
    return;
  }
  if (touchDown) { if (touchX < SW / 2) moveLeft = true; else moveRight = true; }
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
  prefs.begin("roguerail", false);
  scores.begin(prefs);
  ctrlMode = hasImu ? prefs.getUChar("ctrl", 1) : 1;
  tiltAxis = prefs.getUChar("axis", 0);
  tiltFlip = prefs.getUChar("flip", 0);
  newRun();
}

bool wasDown = false;
uint32_t lastFrame = 0;
float stepAcc = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 18) { delay(1); return; }
  float dt = (now - lastFrame) / 1000.0f;
  lastFrame = now;
  touchRead();
  imuRead();
  deckPoll();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;

  if (state == 0) {
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      else if (hasImu && inBtn(bCtrl, touchX, touchY)) { ctrlMode = 1 - ctrlMode; prefs.putUChar("ctrl", ctrlMode); }
      else if (hasImu && inBtn(bAxis, touchX, touchY)) { tiltAxis = 1 - tiltAxis; prefs.putUChar("axis", tiltAxis); }
      else if (hasImu && inBtn(bFlip, touchX, touchY)) { tiltFlip = 1 - tiltFlip; prefs.putUChar("flip", tiltFlip); }
      else { newRun(); tiltZero = tiltRaw(); state = 1; wasDown = true; stepAcc = 0; }
    }
    if (state == 0) drawTitle();
  } else if (state == 1) {
    readControls();
    stepAcc += min(dt, 0.1f) * 60;
    while (stepAcc >= 1 && state == 1) { step(); stepAcc -= 1; }
    if (state == 1) drawRun();
  } else {
    overT++;
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      if (overT > 40) { newRun(); tiltZero = tiltRaw(); state = 1; stepAcc = 0; }
    }
    drawResults();
  }
  cv->flush();
}
