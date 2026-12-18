// Final Victor for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Port of the browser game sudosilo/final-vector: eat what is smaller than you, dodge what is bigger.
// Things drift in from the right. Tilt the deck to steer up and down, or touch and drag anywhere.
// The title screen has a tilt test dot and buttons to switch between tilt and touch, swap the tilt axis or flip it.
// Eating grows you through seven sizes; at the top size you scale up to the next level and start small again.
// Combos up to x8, close call points for skimming past bigger things, shield pickups, and a boss once per level.
// Back to the Dick Deck menu: MENU button on the title or game over screen, RESET, or hold BOOT for three seconds.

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

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static inline uint16_t hex(uint32_t c) { return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF); }

uint16_t hsl(float h, float s, float l) {
  h = fmodf(h, 360.0f); if (h < 0) h += 360.0f;
  float c = (1 - fabsf(2 * l - 1)) * s, x = c * (1 - fabsf(fmodf(h / 60.0f, 2) - 1)), m = l - c / 2;
  float r, g, b;
  if (h < 60) { r = c; g = x; b = 0; } else if (h < 120) { r = x; g = c; b = 0; }
  else if (h < 180) { r = 0; g = c; b = x; } else if (h < 240) { r = 0; g = x; b = c; }
  else if (h < 300) { r = x; g = 0; b = c; } else { r = c; g = 0; b = x; }
  return rgb((r + m) * 255, (g + m) * 255, (b + m) * 255);
}

// day theme from the browser game
#define C_INK hex(0x263238)
#define C_DIM hex(0x607D8B)
#define C_HI hex(0xE65100)
#define C_LINE hex(0xB0BEC5)
#define C_PANEL 0xFFFF
const uint32_t DAY_PALETTES[4][10] = {
  { 0xF57C00, 0xD81B60, 0x8E24AA, 0x2E7D32, 0xC62828, 0xAD1457, 0x00897B, 0xEF6C00, 0x43A047, 0x5E35B1 },
  { 0xC2185B, 0x0097A7, 0xE64A19, 0x00A152, 0xF9A825, 0xD50057, 0x0277BD, 0xFF6D00, 0x689F38, 0x7B1FA2 },
  { 0xAD1457, 0x7CB342, 0x0288D1, 0xE65100, 0x4527A0, 0x00C853, 0xFF8F00, 0x6A1B9A, 0x558B2F, 0x1565C0 },
  { 0xD32F2F, 0x388E3C, 0x1976D2, 0xFBC02D, 0xC2185B, 0x0097A7, 0xF57C00, 0x512DA8, 0x00897B, 0xAD1457 },
};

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


// ---------- IMU (QMI8658, shares I2C with touch) ----------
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
  imuWrite(0x60, 0xB0);   // soft reset
  delay(30);
  imuWrite(0x02, 0x40);   // auto increment, little endian
  imuWrite(0x03, 0x05);   // accel 2g
  imuWrite(0x08, 0x01);   // accel on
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

uint8_t ctrlMode = 0;   // 0 tilt, 1 touch
uint8_t tiltAxis = 1;   // 0 X, 1 Y (Y runs along the long side of the screen)
uint8_t tiltFlip = 0;
float tiltZero = 0;
float tiltRaw() { return tiltAxis == 0 ? accX : accY; }
float tiltValue() { float t = tiltRaw() - tiltZero; return tiltFlip ? -t : t; }

// ---------- game rules, scaled from the 360 by 640 browser canvas ----------
#define PLAYER_X 26
#define NTIER 7
const int TIER_SIZES[NTIER] = { 3, 4, 6, 8, 10, 13, 16 };
const int TIER_POINTS[NTIER] = { 1, 2, 4, 8, 15, 30, 60 };
const int TIER_TO_NEXT[NTIER] = { 8, 20, 40, 70, 110, 160, 220 };
#define PLAYER_START 1
#define SCROLL 0.75f
#define SHIELD_DURATION 600
#define BOSS_SIZE 16
#define BOSS_HP 8
#define BOSS_HX 110


#define NENT 48
#define NPART 90
#define NPOP 6
#define NDOT 50
Ent ents[NENT];
Part parts[NPART];
Pop pops[NPOP];
Dot dots[NDOT];
Shield shield;
Boss boss;

float py, targetY;
int ptier, ps, progress, level, combo, lastEat, shieldTimer, frameN, bossDone;
uint32_t score, best;
bool newBest;
int newRank = -1;
DeckScores scores;
int bannerT;
char banner[24];

float frand(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFF) / 65535.0f; }
uint16_t rndColor() { return hex(DAY_PALETTES[level % 4][esp_random() % 10]); }
uint16_t bgColor() {
  if (level == 0) return hex(0xEEF5FA);
  if (level <= 2) return hsl(200 + level * 20, 0.6f, 0.93f);
  if (level <= 4) return hsl(280 + level * 15, 0.55f, 0.94f);
  return hsl((frameN / 2) % 360, 0.55f, 0.93f);
}

void burst(float x, float y, int n, float sp, int sz, uint16_t c) {
  for (int k = 0; k < n; k++)
    for (int i = 0; i < NPART; i++)
      if (parts[i].life <= 0) {
        float a = frand(0, 6.283f), v = frand(0.4f, sp);
        parts[i] = { x, y, cosf(a) * v, sinf(a) * v - 0.2f, (int16_t)frand(14, 30), (int8_t)max(1, sz), c };
        break;
      }
}

void pop(float x, float y, uint16_t c, const char *t) {
  int slot = 0;
  for (int i = 0; i < NPOP; i++) if (pops[i].life < pops[slot].life) slot = i;
  pops[slot].x = x; pops[slot].y = y; pops[slot].life = 45; pops[slot].c = c;
  strncpy(pops[slot].t, t, sizeof(pops[slot].t) - 1);
  pops[slot].t[sizeof(pops[slot].t) - 1] = 0;
}

void setBanner(const char *t) { strncpy(banner, t, sizeof(banner) - 1); banner[sizeof(banner) - 1] = 0; bannerT = 120; }

void newGame() {
  for (int i = 0; i < NENT; i++) ents[i].alive = false;
  for (int i = 0; i < NPART; i++) parts[i].life = 0;
  for (int i = 0; i < NPOP; i++) pops[i].life = 0;
  for (int i = 0; i < NDOT; i++) dots[i] = { frand(0, SW), frand(0, SH), -frand(0.08f, 0.28f), frand(-0.03f, 0.03f) };
  py = SH / 2; targetY = SH / 2;
  ptier = PLAYER_START; ps = TIER_SIZES[ptier];
  progress = 0; score = 0; level = 0; combo = 0; lastEat = -999; shieldTimer = 0; frameN = 0;
  bossDone = -1; boss.active = false; shield.alive = false;
  newBest = false; newRank = -1; bannerT = 0;
}

Ent *freeEnt() {
  for (int i = 0; i < NENT; i++) if (!ents[i].alive) return &ents[i];
  return nullptr;
}

void spawn() {
  // same weights as the browser game: mostly food one or two sizes down, some danger one size up
  float w[NTIER], total = 0;
  for (int s = 0; s < NTIER; s++) {
    int l = s - ptier;
    w[s] = l <= -3 ? 0.3f : l == -2 ? 2 : l == -1 ? 5 : l == 0 ? 0 : l == 1 ? 3 : l == 2 ? 1.2f : 0.4f;
    total += w[s];
  }
  float r = frand(0, total);
  int a = 0;
  for (int k = 0; k < NTIER; k++) { r -= w[k]; if (r <= 0) { a = k; break; } }
  Ent *e = freeEnt();
  if (!e) return;
  int s = TIER_SIZES[a];
  e->ti = a; e->s = s; e->danger = a > ptier; e->alive = true; e->passed = false; e->boss = false;
  e->c = rndColor();
  e->x = SW + s + 1;
  e->y = frand(6, SH - s - 6);
  e->vy = frand(-0.14f, 0.14f);
  e->vx = e->danger ? -(SCROLL + 0.2f + frand(0, 0.35f)) : -(SCROLL * frand(0.55f, 1.2f));
}

void die();

void updateBoss() {
  if (!boss.active && ptier >= 5 && bossDone != level) {
    bossDone = level;
    boss = { (float)SW + 5, (float)SH / 2 - BOSS_SIZE / 2, BOSS_HP, 0, 0, B_ENTER, true };
    setBanner("BOSS INCOMING");
  }
  if (!boss.active) return;
  boss.t++;
  if (boss.flash > 0) boss.flash--;
  float ty = py + ps / 2.0f - BOSS_SIZE / 2.0f;
  switch (boss.mode) {
    case B_ENTER: boss.x -= 0.6f; if (boss.x <= BOSS_HX) boss.mode = B_HOVER; break;
    case B_HOVER: {
      boss.y += constrain((ty - boss.y) * 0.02f, -0.55f, 0.55f);
      boss.x = BOSS_HX + sinf(boss.t * 0.03f) * 12;
      if (boss.t % 50 == 0) {
        Ent *e = freeEnt();
        if (e) {
          int ti = esp_random() % min(ptier, 3);
          *e = { boss.x - 3, boss.y + BOSS_SIZE / 2 + frand(-5, 5), -frand(0.65f, 0.95f), frand(-0.3f, 0.3f), (int8_t)ti, (int8_t)TIER_SIZES[ti], false, true, false, true, hex(0xD32F2F) };
        }
      }
      if (boss.t % 260 == 200) boss.mode = B_WARN;
      if (boss.t > 1500) boss.mode = B_LEAVE;
      break;
    }
    case B_WARN: if (boss.t % 260 == 230) boss.mode = B_CHARGE; break;
    case B_CHARGE: boss.x -= 2.25f; if (boss.x < PLAYER_X - 20) boss.mode = B_BACK; break;
    case B_BACK: boss.x += 1.0f; if (boss.x >= BOSS_HX) boss.mode = B_HOVER; break;
    case B_LEAVE:
    case B_DEAD:
      boss.x += 1.25f;
      if (boss.x > SW + 20) {
        if (boss.mode == B_LEAVE) {
          int bn = 100 * (level + 1);
          score += bn;
          char t[24]; snprintf(t, sizeof(t), "BOSS OUTLASTED +%d", bn); setBanner(t);
        }
        boss.active = false;
      }
      return;
  }
  if (PLAYER_X < boss.x + BOSS_SIZE && PLAYER_X + ps > boss.x && py < boss.y + BOSS_SIZE && py + ps > boss.y) {
    if (shieldTimer > 0) { boss.mode = B_BACK; boss.flash = 20; }
    else die();
  }
}

uint8_t state = 0;  // 0 title, 1 playing, 2 dead
int deadT = 0;

void die() {
  if (state != 1) return;
  state = 2;
  deadT = 0;
  burst(PLAYER_X + ps / 2.0f, py + ps / 2.0f, 14, 2.2f, max(2, ps / 2), rndColor());
  newRank = scores.add(score);
  newBest = newRank == 0;
  best = scores.best();
}

void eat(Ent &e) {
  e.alive = false;
  combo = (frameN - lastEat <= 60) ? combo + 1 : 1;
  lastEat = frameN;
  int mu = min(8, 1 + (combo - 1) / 3);
  float cx = PLAYER_X + ps / 2.0f, cy = py + ps / 2.0f;
  bool near = false;
  for (int i = 0; i < NENT; i++) {
    Ent &o = ents[i];
    if (o.alive && o.danger && hypotf(o.x + o.s / 2.0f - cx, o.y + o.s / 2.0f - cy) < (o.s + ps) / 2.0f + 13) { near = true; break; }
  }
  int pt = TIER_POINTS[e.ti] * mu * (near ? 2 : 1);
  if (e.boss && boss.active && boss.mode != B_DEAD && boss.mode != B_LEAVE) {
    boss.flash = 12;
    if (--boss.hp <= 0) {
      boss.mode = B_DEAD;
      int bn = 250 * (level + 1);
      score += bn;
      char t[24]; snprintf(t, sizeof(t), "BOSS DEFEATED +%d", bn); setBanner(t);
      burst(boss.x + BOSS_SIZE / 2, boss.y + BOSS_SIZE / 2, 24, 2.5f, 3, hex(0xD32F2F));
    }
  }
  score += pt;
  progress += TIER_POINTS[e.ti];
  if (mu > 1 || near) {
    char t[20];
    snprintf(t, sizeof(t), "+%d%s", pt, near ? " RISK" : "");
    if (mu > 1) { size_t l = strlen(t); snprintf(t + l, sizeof(t) - l, " x%d", mu); }
    pop(e.x, e.y, near ? C_HI : C_INK, t);
  }
  burst(e.x + e.s / 2.0f, e.y + e.s / 2.0f, 5, 1.2f, max(1, e.s * 2 / 3), e.c);
  if (progress >= TIER_TO_NEXT[ptier] && ptier < NTIER - 1) {
    ptier++;
    ps = TIER_SIZES[ptier];
    progress = 0;
    burst(PLAYER_X + ps / 2.0f, py + ps / 2.0f, 18, 2.0f, max(2, ps * 2 / 3), rndColor());
  }
  if (ptier == NTIER - 1 && progress >= TIER_TO_NEXT[NTIER - 1]) {
    level++;
    boss.active = false;
    ptier = PLAYER_START; ps = TIER_SIZES[ptier]; progress = 0;
    for (int i = 0; i < NENT; i++) ents[i].alive = false;
    shield.alive = false;
    char t[24]; snprintf(t, sizeof(t), "SCALE %d", level + 1); setBanner(t);
  }
}

bool touchWasDown = false;

void update() {
  frameN++;
  if (frameN - lastEat > 60) combo = 0;
  if (shieldTimer > 0) shieldTimer--;

  bool tilting = false;
  if (touchDown) targetY = touchY;
  else if (ctrlMode == 0 && hasImu) {
    float t = tiltValue();
    if (fabsf(t) > 0.03f) { targetY += constrain(t * 16.0f, -7.0f, 7.0f); tilting = true; }
    targetY = constrain(targetY, 0.0f, (float)SH);
  }
  float k = (touchDown || tilting) ? 0.22f : 0.08f;
  py += (targetY - ps / 2.0f - py) * k;
  py = constrain(py, 0.0f, (float)(SH - ps));

  for (int i = 0; i < NDOT; i++) {
    Dot &d = dots[i];
    d.x += d.vx; d.y += d.vy;
    if (d.x < 0) d.x = SW;
    if (d.y < 0 || d.y > SH) d.vy = -d.vy;
  }

  if (frameN % max(16, 36 - ptier * 2) == 0) spawn();
  if (frameN % 1200 == 600 && !shield.alive) shield = { (float)SW + 5, frand(10, SH - 20), frand(-0.1f, 0.1f), true };
  if (shield.alive) {
    shield.x -= SCROLL * 0.7f;
    shield.y += shield.vy;
    if (shield.y < 2 || shield.y > SH - 8) shield.vy = -shield.vy;
    if (shield.x < -8) shield.alive = false;
    else if (PLAYER_X < shield.x + 6 && PLAYER_X + ps > shield.x && py < shield.y + 6 && py + ps > shield.y) {
      shield.alive = false;
      shieldTimer = SHIELD_DURATION;
      burst(PLAYER_X + ps / 2.0f, py + ps / 2.0f, 16, 2.0f, 2, C_INK);
    }
  }

  for (int i = 0; i < NENT; i++) {
    Ent &e = ents[i];
    if (!e.alive) continue;
    if (e.danger && !e.passed && e.x + e.s < PLAYER_X) {
      e.passed = true;
      float gp = max(e.y - (py + ps), py - (e.y + e.s));
      if (gp >= 0 && gp < 5) {
        int mu = min(8, 1 + max(0, combo - 1) / 3);
        int pt = TIER_POINTS[min((int)e.ti, 6)] * mu;
        score += pt;
        char t[20]; snprintf(t, sizeof(t), "CLOSE CALL +%d", pt);
        pop(PLAYER_X + ps + 2, py, hex(0xD81B60), t);
      }
    }
    e.x += e.vx; e.y += e.vy;
    if (e.y < 1 || e.y + e.s > SH - 1) e.vy = -e.vy;
    if (e.x + e.s < -10) { e.alive = false; continue; }
  }

  updateBoss();
  if (state != 1) return;

  for (int i = 0; i < NENT; i++) {
    Ent &e = ents[i];
    if (!e.alive) continue;
    if (PLAYER_X < e.x + e.s && PLAYER_X + ps > e.x && py < e.y + e.s && py + ps > e.y) {
      if (e.danger) {
        if (shieldTimer > 0) { e.alive = false; burst(e.x, e.y, 4, 1.0f, 2, e.c); continue; }
        die();
        return;
      }
      eat(e);
    }
  }

  for (int i = 0; i < NPART; i++) if (parts[i].life > 0) { Part &p = parts[i]; p.x += p.vx; p.y += p.vy; p.vy += 0.03f; p.life--; }
  for (int i = 0; i < NPOP; i++) if (pops[i].life > 0) { pops[i].y -= 0.4f; pops[i].life--; }
  if (bannerT > 0) bannerT--;
}

// ---------- drawing ----------
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}

Btn bMenu = { 112, 4, 56, 22 };
Btn bCtrl = { 6, 226, 76, 26 };
Btn bAxis = { 90, 226, 76, 26 };
Btn bFlip = { 6, 258, 160, 26 };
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

bool onDeck = false;

void drawWorld() {
  cv->fillScreen(bgColor());
  for (int i = 0; i < NDOT; i++) cv->drawPixel((int)dots[i].x, (int)dots[i].y, C_LINE);
  if (shield.alive) {
    int s = 6 + ((frameN / 8) % 2);
    cv->drawRect((int)shield.x, (int)shield.y, s, s, C_INK);
    cv->fillRect((int)shield.x + 2, (int)shield.y + 2, s - 4, s - 4, C_HI);
  }
  for (int i = 0; i < NENT; i++) {
    Ent &e = ents[i];
    if (!e.alive) continue;
    cv->fillRect((int)e.x, (int)e.y, e.s, e.s, e.c);
    if (e.ti >= 5) cv->drawRect((int)e.x, (int)e.y, e.s, e.s, C_INK);
  }
  if (boss.active) {
    uint16_t bc = boss.flash > 0 && (boss.flash / 2) % 2 ? 0xFFFF : (boss.mode == B_WARN && (frameN / 6) % 2 ? C_HI : hex(0xD32F2F));
    cv->fillRect((int)boss.x, (int)boss.y, BOSS_SIZE, BOSS_SIZE, bc);
    cv->fillRect((int)boss.x + 3, (int)boss.y + 4, 3, 3, 0xFFFF);
    cv->fillRect((int)boss.x + 3, (int)boss.y + 9, 4, 2, hex(0x000000));
    int hw = BOSS_SIZE * boss.hp / BOSS_HP;
    cv->fillRect((int)boss.x, (int)boss.y - 4, hw, 2, C_INK);
  }
  for (int i = 0; i < NPART; i++) {
    Part &p = parts[i];
    if (p.life <= 0) continue;
    int s = p.life > 10 ? p.s : max(1, p.s / 2);
    cv->fillRect((int)p.x, (int)p.y, s, s, p.c);
  }
  if (state == 1 || (state == 2 && deadT < 10)) {
    int x = PLAYER_X, y = (int)py;
    cv->fillRect(x, y, ps, ps, C_INK);
    if (shieldTimer > 0 && (shieldTimer > 120 || (frameN / 6) % 2)) cv->drawCircle(x + ps / 2, y + ps / 2, ps / 2 + 4, C_HI);
  }
  for (int i = 0; i < NPOP; i++) {
    Pop &p = pops[i];
    if (p.life <= 0) continue;
    cv->setTextSize(1);
    cv->setTextColor(p.c);
    cv->setCursor(constrain((int)p.x, 0, SW - (int)strlen(p.t) * 6), (int)p.y);
    cv->print(p.t);
  }
}

void drawHud() {
  char b[24];
  snprintf(b, sizeof(b), "%lu", (unsigned long)score);
  cv->setTextSize(2);
  cv->setTextColor(C_INK);
  cv->setCursor(4, 4);
  cv->print(b);
  snprintf(b, sizeof(b), "SCALE %d", level + 1);
  cv->setTextSize(1);
  cv->setTextColor(C_DIM);
  cv->setCursor(SW - strlen(b) * 6 - 4, 6);
  cv->print(b);
  int need = TIER_TO_NEXT[ptier];
  cv->drawRect(4, 24, 60, 4, C_LINE);
  cv->fillRect(4, 24, min(60, 60 * progress / need), 4, C_INK);
  if (combo >= 4) {
    snprintf(b, sizeof(b), "COMBO x%d", min(8, 1 + (combo - 1) / 3));
    cv->setTextColor(C_HI);
    cv->setCursor(4, 32);
    cv->print(b);
  }
  if (bannerT > 0) textC(banner, 140, 1, C_INK);
}

void drawTitle() {
  frameN++;
  for (int i = 0; i < NDOT; i++) { dots[i].x += dots[i].vx; if (dots[i].x < 0) dots[i].x = SW; }
  cv->fillScreen(hex(0xEEF5FA));
  for (int i = 0; i < NDOT; i++) cv->drawPixel((int)dots[i].x, (int)dots[i].y, C_LINE);
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("WHO IS THE", 54, 1, C_DIM);
  textC("FINAL", 70, 4, C_INK);
  textC("VICTOR", 106, 4, C_HI);
  char b[24];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)best);
  textC(b, 150, 1, C_INK);
  textC("EAT SMALLER, DODGE BIGGER", 168, 1, C_DIM);
  if ((millis() / 500) % 2) textC("TAP TO PLAY", 186, 1, C_INK);
  if (hasImu) {
    // tilt test: the dot moves the way the player will
    cv->drawRoundRect(16, 202, SW - 32, 14, 7, C_LINE);
    float t = constrain(tiltValue() * 6.0f, -1.0f, 1.0f);
    cv->fillCircle(SW / 2 + (int)(t * (SW / 2 - 24)), 209, 5, ctrlMode == 0 ? C_HI : C_LINE);
    drawBtn(bCtrl, ctrlMode == 0 ? "TILT" : "TOUCH");
    drawBtn(bAxis, tiltAxis == 0 ? "AXIS X" : "AXIS Y");
    drawBtn(bFlip, tiltFlip ? "TILT FLIPPED" : "TILT NORMAL");
  }
  textC(ctrlMode == 0 && hasImu ? "TILT TO STEER, DRAG WORKS TOO" : "DRAG ANYWHERE TO STEER", SH - 16, 1, C_DIM);
}

void drawDead() {
  drawWorld();
  cv->fillRoundRect(10, 40, SW - 20, 230, 10, C_PANEL);
  cv->drawRoundRect(10, 40, SW - 20, 230, 10, C_INK);
  textC("EATEN", 52, 3, C_HI);
  char b[32];
  snprintf(b, sizeof(b), "%lu", (unsigned long)score);
  textC(b, 82, 2, C_INK);
  textC(newBest ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 104, 1, C_HI);
  textC("HIGH SCORES", 124, 1, C_DIM);
  cv->drawFastHLine(24, 135, SW - 48, C_LINE);
  for (int i = 0; i < scores.count; i++) {
    uint16_t c = i == newRank ? C_HI : C_INK;
    cv->setTextSize(1);
    cv->setTextColor(c);
    cv->setCursor(22, 142 + i * 16);
    cv->print(scores.list[i].tag);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    cv->setCursor(SW - 22 - strlen(b) * 6, 142 + i * 16);
    cv->print(b);
  }
  if (scores.count == 0) textC("NONE YET", 146, 1, C_DIM);
  if (deadT > 40 && (millis() / 500) % 2) textC("TAP TO PLAY AGAIN", 250, 1, C_INK);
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
  prefs.begin("finalvictor", false);
  scores.begin(prefs);
  uint32_t oldBest = prefs.getUInt("best", 0);   // best score from before the table existed
  if (oldBest > 0 && scores.count == 0) scores.add(oldBest);
  best = scores.best();
  ctrlMode = hasImu ? prefs.getUChar("ctrl", 0) : 1;
  tiltAxis = prefs.getUChar("axis", 1);
  tiltFlip = prefs.getUChar("flip", 0);
  for (int i = 0; i < 10; i++) { imuRead(); delay(5); }
  tiltZero = tiltRaw();
  newGame();
}

uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 16) { delay(1); return; }
  lastFrame = now;
  touchRead();
  imuRead();
  deckPoll();
  bool tap = touchDown && !touchWasDown;
  touchWasDown = touchDown;

  if (state == 0) {
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      if (hasImu && inBtn(bCtrl, touchX, touchY)) { ctrlMode = 1 - ctrlMode; prefs.putUChar("ctrl", ctrlMode); }
      else if (hasImu && inBtn(bAxis, touchX, touchY)) { tiltAxis = 1 - tiltAxis; prefs.putUChar("axis", tiltAxis); tiltZero = tiltRaw(); }
      else if (hasImu && inBtn(bFlip, touchX, touchY)) { tiltFlip = 1 - tiltFlip; prefs.putUChar("flip", tiltFlip); }
      else {
        newGame();
        tiltZero = tiltRaw();   // however the deck is held right now counts as level
        targetY = ctrlMode == 0 && hasImu ? SH / 2 : touchY;
        state = 1;
      }
    }
    drawTitle();
  } else if (state == 1) {
    update();
    drawWorld();
    drawHud();
  } else {
    deadT++;
    for (int i = 0; i < NPART; i++) if (parts[i].life > 0) { Part &p = parts[i]; p.x += p.vx; p.y += p.vy; p.life--; }
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      if (deadT > 40) state = 0;
    }
    drawDead();
  }
  cv->flush();
}
