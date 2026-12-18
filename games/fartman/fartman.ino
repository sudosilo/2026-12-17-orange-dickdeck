// Fart Man Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Single player classic mode of the browser game sudosilo/2026-12-09-blue-fartman, in its Fart Man look.
// Drop whoopee cushions with TOOT; after a short fuse they burst into green gas in a plus shape.
// Gas stops at pillars, breaks the first bean crate it reaches and gasses anything caught in it, you included.
// Gas every Sniffer, then find the throne hidden under a crate to flush to the next level.
// Crates hide power ups: more cushions at once, longer gas, faster feet. Three lives per run.
// Joystick and TOOT button on screen, or tilt to walk and tap anywhere to toot.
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

// Fart Man pack colors
#define C_FLOOR1 hex(0xCFE9B0)
#define C_FLOOR2 hex(0xC4E2A2)
#define C_SOLID hex(0x6E8B5A)
#define C_SOLID2 hex(0x55703F)
#define C_CRATE hex(0xD9B377)
#define C_CRATE2 hex(0x9A6E35)
#define C_PINK hex(0xFF9EC4)
#define C_GAS hex(0x8FD14F)
#define C_GAS2 hex(0x5FAE2E)
#define C_INK hex(0x2A2A2A)
#define C_PANEL hex(0xF4FAEC)
#define C_BLUE hex(0x1E6FFF)
#define C_PURPLE hex(0x8A4FC9)
#define C_SOFT hex(0x6B7A5E)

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

// ---------- grid ----------
#define GW 13
#define GH 15
#define CELLPX 13
#define OX ((SW - GW * CELLPX) / 2)
#define OY 18
enum { FLOOR = 0, SOLID = 1, CRATE = 2 };
enum { IT_NONE = 0, IT_BOMB, IT_RANGE, IT_SPEED, IT_THRONE };
uint8_t grid[GH][GW];
uint8_t item[GH][GW];      // hidden under crates, shown once a crate breaks
bool itemShown[GH][GW];

#define NENEMY 8
#define NBOMB 10
#define NGAS 80
Mover player;
Mover enemies[NENEMY];
int nEnemies;
Bomb bombs[NBOMB];
Gas gas[NGAS];
int lives, level, frameN, invulnT, deadT, bannerT;
uint32_t score;
char banner[24];
uint8_t state = 0;   // 0 title, 1 playing, 2 results
int overT = 0, newRank = -1;

float frand(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFF) / 65535.0f; }
void setBanner(const char *t) { strncpy(banner, t, sizeof(banner) - 1); banner[sizeof(banner) - 1] = 0; bannerT = 90; }

Bomb *bombAt(int x, int y) { for (int i = 0; i < NBOMB; i++) if (bombs[i].live && bombs[i].x == x && bombs[i].y == y) return &bombs[i]; return nullptr; }
bool walkable(int x, int y, const Mover *m) {
  if (x < 0 || y < 0 || x >= GW || y >= GH) return false;
  if (grid[y][x] != FLOOR) return false;
  Bomb *b = bombAt(x, y);
  if (b && !(m && m->cx == x && m->cy == y)) return false;
  return true;
}

void placeMover(Mover &m, int x, int y, float speed, uint16_t c) {
  m.x = x; m.y = y; m.cx = m.tx = x; m.cy = m.ty = y; m.dx = m.dy = 0;
  m.alive = true; m.speed = speed; m.color = c; m.think = 0;
}

void buildLevel() {
  for (int y = 0; y < GH; y++)
    for (int x = 0; x < GW; x++) {
      bool solid = x == 0 || y == 0 || x == GW - 1 || y == GH - 1 || (x % 2 == 0 && y % 2 == 0);
      grid[y][x] = solid ? SOLID : FLOOR;
      item[y][x] = IT_NONE;
      itemShown[y][x] = false;
    }
  int crates[GW * GH][2], nc = 0;
  for (int y = 1; y < GH - 1; y++)
    for (int x = 1; x < GW - 1; x++) {
      if (grid[y][x] != FLOOR) continue;
      if (x + y <= 3) continue;   // the start corner stays open
      if (frand(0, 1) < 0.55f) { grid[y][x] = CRATE; crates[nc][0] = x; crates[nc][1] = y; nc++; }
    }
  if (nc > 0) {
    int t = esp_random() % nc;
    item[crates[t][1]][crates[t][0]] = IT_THRONE;
    for (int i = 0; i < nc; i++) {
      if (i == t) continue;
      float r = frand(0, 1);
      if (r < 0.08f) item[crates[i][1]][crates[i][0]] = IT_BOMB;
      else if (r < 0.16f) item[crates[i][1]][crates[i][0]] = IT_RANGE;
      else if (r < 0.21f) item[crates[i][1]][crates[i][0]] = IT_SPEED;
    }
  }
  for (int i = 0; i < NBOMB; i++) bombs[i].live = false;
  for (int i = 0; i < NGAS; i++) gas[i].live = false;
  nEnemies = min(NENEMY, 2 + level);
  for (int i = 0; i < nEnemies; i++) {
    for (int tries = 0; tries < 200; tries++) {
      int x = 1 + esp_random() % (GW - 2), y = 1 + esp_random() % (GH - 2);
      if (grid[y][x] != FLOOR || x + y < 10) continue;
      placeMover(enemies[i], x, y, 1.8f + level * 0.15f, C_PURPLE);
      break;
    }
  }
  float keepSpeed = player.speed;
  uint8_t keepBombs = player.maxBombs, keepRange = player.range;
  placeMover(player, 1, 1, keepSpeed, C_BLUE);
  player.maxBombs = keepBombs; player.range = keepRange; player.bombsOut = 0;
  invulnT = 60;
  char t[24]; snprintf(t, sizeof(t), "LEVEL %d", level + 1); setBanner(t);
}

void newRun() {
  lives = 3; level = 0; score = 0; frameN = 0; deadT = 0; newRank = -1;
  player.speed = 4.0f; player.maxBombs = 1; player.range = 2;
  buildLevel();
}

void addGas(int x, int y) {
  for (int i = 0; i < NGAS; i++) if (!gas[i].live) { gas[i] = { true, x, y, 0.6f }; return; }
}

void explode(Bomb &b) {
  b.live = false;
  if (b.owner == -1) player.bombsOut = player.bombsOut > 0 ? player.bombsOut - 1 : 0;
  addGas(b.x, b.y);
  const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
  for (int d = 0; d < 4; d++)
    for (int k = 1; k <= b.range; k++) {
      int x = b.x + dx[d] * k, y = b.y + dy[d] * k;
      if (x < 0 || y < 0 || x >= GW || y >= GH || grid[y][x] == SOLID) break;
      addGas(x, y);
      if (grid[y][x] == CRATE) { grid[y][x] = FLOOR; itemShown[y][x] = item[y][x] != IT_NONE; score += 10; break; }
      Bomb *o = bombAt(x, y);
      if (o) o->timer = min(o->timer, 0.05f);
    }
}

bool gasAt(int x, int y) { for (int i = 0; i < NGAS; i++) if (gas[i].live && gas[i].x == x && gas[i].y == y) return true; return false; }

void dropBomb() {
  if (deadT > 0 || player.bombsOut >= player.maxBombs) return;
  int x = (int)roundf(player.x), y = (int)roundf(player.y);
  if (bombAt(x, y) || grid[y][x] != FLOOR) return;
  for (int i = 0; i < NBOMB; i++) if (!bombs[i].live) { bombs[i] = { true, x, y, 2.3f, player.range, -1 }; player.bombsOut++; return; }
}

// step a mover toward its target cell; returns true when it arrives
bool stepMover(Mover &m, float dt) {
  float sp = m.speed * dt;
  float ex = m.tx - m.x, ey = m.ty - m.y;
  float d = fabsf(ex) + fabsf(ey);
  if (d <= sp) { m.x = m.tx; m.y = m.ty; m.cx = m.tx; m.cy = m.ty; return true; }
  m.x += (ex > 0 ? 1 : ex < 0 ? -1 : 0) * sp;
  m.y += (ey > 0 ? 1 : ey < 0 ? -1 : 0) * sp;
  return false;
}

int wantDX = 0, wantDY = 0;
bool tootPressed = false;

void loseLife() {
  lives--;
  deadT = 60;
  setBanner(lives > 0 ? "GASSED" : "GAS OUT");
}

void update(float dt) {
  frameN++;
  if (bannerT > 0) bannerT--;
  if (invulnT > 0) invulnT--;
  if (deadT > 0) {
    if (--deadT == 0) {
      if (lives <= 0) { state = 2; overT = 0; newRank = scores.add(score); return; }
      placeMover(player, 1, 1, player.speed, C_BLUE);
      invulnT = 90;
    }
  }

  // player: turn at cell centers, reverse any time
  if (deadT == 0) {
    if (tootPressed) dropBomb();
    bool atCenter = player.x == player.tx && player.y == player.ty;
    if (atCenter) {
      if ((wantDX || wantDY) && walkable(player.cx + wantDX, player.cy + wantDY, &player)) {
        player.tx = player.cx + wantDX; player.ty = player.cy + wantDY;
      }
    } else if (wantDX == -(player.tx - player.cx) && wantDY == -(player.ty - player.cy) && (wantDX || wantDY)) {
      int ox = player.cx, oy = player.cy;
      player.cx = player.tx; player.cy = player.ty; player.tx = ox; player.ty = oy;
    }
    if (!atCenter || player.tx != player.cx || player.ty != player.cy) stepMover(player, dt);
    int px = (int)roundf(player.x), py = (int)roundf(player.y);
    if (itemShown[py][px]) {
      uint8_t it = item[py][px];
      if (it == IT_THRONE) {
        bool clear = true;
        for (int i = 0; i < nEnemies; i++) if (enemies[i].alive) clear = false;
        if (clear) { score += 500; level++; buildLevel(); setBanner("FLUSHED"); return; }
      } else {
        if (it == IT_BOMB) { player.maxBombs = min(8, player.maxBombs + 1); setBanner("MORE CUSHIONS"); }
        if (it == IT_RANGE) { player.range = min(8, player.range + 1); setBanner("LONGER GAS"); }
        if (it == IT_SPEED) { player.speed = min(7.0f, player.speed + 0.6f); setBanner("FASTER FEET"); }
        item[py][px] = IT_NONE; itemShown[py][px] = false;
      }
    }
  }

  // Sniffers wander from cell to cell
  for (int i = 0; i < nEnemies; i++) {
    Mover &e = enemies[i];
    if (!e.alive) continue;
    if (stepMover(e, dt)) {
      int opts[4][2], n = 0;
      const int dx[4] = { 1, -1, 0, 0 }, dy[4] = { 0, 0, 1, -1 };
      for (int d = 0; d < 4; d++) if (walkable(e.cx + dx[d], e.cy + dy[d], nullptr)) { opts[n][0] = dx[d]; opts[n][1] = dy[d]; n++; }
      bool canStraight = walkable(e.cx + e.dx, e.cy + e.dy, nullptr) && (e.dx || e.dy);
      if (canStraight && frand(0, 1) < 0.7f) { e.tx = e.cx + e.dx; e.ty = e.cy + e.dy; }
      else if (n > 0) { int k = esp_random() % n; e.dx = opts[k][0]; e.dy = opts[k][1]; e.tx = e.cx + e.dx; e.ty = e.cy + e.dy; }
    }
    if (deadT == 0 && invulnT == 0 && fabsf(e.x - player.x) < 0.6f && fabsf(e.y - player.y) < 0.6f) loseLife();
  }

  // cushions and gas
  for (int i = 0; i < NBOMB; i++) if (bombs[i].live) { bombs[i].timer -= dt; if (bombs[i].timer <= 0) explode(bombs[i]); }
  for (int i = 0; i < NGAS; i++) if (gas[i].live) { gas[i].t -= dt; if (gas[i].t <= 0) gas[i].live = false; }
  for (int i = 0; i < nEnemies; i++) {
    Mover &e = enemies[i];
    if (e.alive && gasAt((int)roundf(e.x), (int)roundf(e.y))) {
      e.alive = false; score += 100;
      bool clear = true;
      for (int k = 0; k < nEnemies; k++) if (enemies[k].alive) clear = false;
      setBanner(clear ? "ALL GASSED, FIND THE THRONE" : "SNIFFER GASSED");
    }
  }
  if (deadT == 0 && invulnT == 0 && gasAt((int)roundf(player.x), (int)roundf(player.y))) loseLife();
}

// ---------- drawing ----------
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}

void drawMan(int cx, int cy, uint16_t hat, bool blink) {
  cv->fillCircle(cx, cy + 1, 5, 0xFFFF);
  cv->drawCircle(cx, cy + 1, 5, C_INK);
  cv->fillRect(cx - 4, cy - 5, 9, 3, hat);
  if (!blink) { cv->drawPixel(cx - 2, cy, C_INK); cv->drawPixel(cx + 2, cy, C_INK); }
}
void drawSniffer(int cx, int cy, int f) {
  cv->fillCircle(cx, cy, 5, C_PURPLE);
  cv->fillCircle(cx + (f % 2 ? 2 : -2), cy + 1, 2, C_PINK);
  cv->drawPixel(cx - 2, cy - 2, 0xFFFF); cv->drawPixel(cx + 2, cy - 2, 0xFFFF);
}

// joystick and button areas
#define JOY_X 48
#define JOY_Y 268
#define JOY_R 38
#define BTN_X 132
#define BTN_Y 268
#define BTN_R 28

void drawGame() {
  cv->fillScreen(C_PANEL);
  for (int y = 0; y < GH; y++)
    for (int x = 0; x < GW; x++) {
      int sx = OX + x * CELLPX, sy = OY + y * CELLPX;
      uint8_t g = grid[y][x];
      if (g == SOLID) { cv->fillRect(sx, sy, CELLPX, CELLPX, C_SOLID); cv->drawRect(sx, sy, CELLPX, CELLPX, C_SOLID2); }
      else if (g == CRATE) {
        cv->fillRect(sx, sy, CELLPX, CELLPX, (x + y) % 2 ? C_FLOOR1 : C_FLOOR2);
        cv->fillRect(sx + 1, sy + 2, CELLPX - 2, CELLPX - 3, C_CRATE);
        cv->drawRect(sx + 1, sy + 2, CELLPX - 2, CELLPX - 3, C_CRATE2);
        cv->drawFastHLine(sx + 1, sy + 7, CELLPX - 2, C_CRATE2);
      } else {
        cv->fillRect(sx, sy, CELLPX, CELLPX, (x + y) % 2 ? C_FLOOR1 : C_FLOOR2);
        if (itemShown[y][x]) {
          uint8_t it = item[y][x];
          int cx = sx + CELLPX / 2, cy = sy + CELLPX / 2;
          if (it == IT_THRONE) { cv->fillRect(cx - 4, cy - 1, 9, 6, 0xFFFF); cv->drawRect(cx - 4, cy - 1, 9, 6, C_INK); cv->fillRect(cx - 4, cy - 6, 3, 6, 0xFFFF); cv->drawRect(cx - 4, cy - 6, 3, 6, C_INK); }
          else {
            uint16_t c = it == IT_BOMB ? C_PINK : (it == IT_RANGE ? hex(0xE8442E) : hex(0xF2B705));
            cv->fillRoundRect(cx - 4, cy - 4, 9, 9, 2, c);
            cv->drawRoundRect(cx - 4, cy - 4, 9, 9, 2, C_INK);
            char l = it == IT_BOMB ? 'B' : (it == IT_RANGE ? 'G' : 'S');
            cv->setTextSize(1); cv->setTextColor(C_INK); cv->setCursor(cx - 2, cy - 3); cv->print(l);
          }
        }
      }
    }
  for (int i = 0; i < NBOMB; i++) if (bombs[i].live) {
    Bomb &b = bombs[i];
    int cx = OX + b.x * CELLPX + CELLPX / 2, cy = OY + b.y * CELLPX + CELLPX / 2;
    int r = 4 + ((frameN / 4) % 2);
    cv->fillCircle(cx, cy + 1, r, C_PINK);
    cv->drawCircle(cx, cy + 1, r, hex(0xC2507E));
    cv->drawFastHLine(cx - 1, cy - r, 3, hex(0xC2507E));
  }
  for (int i = 0; i < NGAS; i++) if (gas[i].live) {
    int cx = OX + gas[i].x * CELLPX + CELLPX / 2, cy = OY + gas[i].y * CELLPX + CELLPX / 2;
    int r = 3 + (int)(gas[i].t * 6);
    cv->fillCircle(cx - 2, cy + 1, r, C_GAS);
    cv->fillCircle(cx + 2, cy - 1, r - 1, C_GAS2);
  }
  for (int i = 0; i < nEnemies; i++) if (enemies[i].alive)
    drawSniffer(OX + (int)(enemies[i].x * CELLPX) + CELLPX / 2, OY + (int)(enemies[i].y * CELLPX) + CELLPX / 2, frameN / 8 + i);
  bool show = deadT == 0 ? (invulnT == 0 || (invulnT / 4) % 2) : (deadT / 5) % 2;
  if (show) drawMan(OX + (int)(player.x * CELLPX) + CELLPX / 2, OY + (int)(player.y * CELLPX) + CELLPX / 2, C_BLUE, (frameN / 40) % 6 == 0);

  // HUD
  char b[32];
  snprintf(b, sizeof(b), "%lu", (unsigned long)score);
  cv->setTextSize(2); cv->setTextColor(C_INK); cv->setCursor(2, 1); cv->print(b);
  snprintf(b, sizeof(b), "LV %d", level + 1);
  cv->setTextSize(1); cv->setTextColor(C_SOFT); cv->setCursor(SW / 2 + 4, 5); cv->print(b);
  for (int i = 0; i < lives; i++) drawMan(SW - 8 - i * 13, 8, C_BLUE, false);
  if (bannerT > 0) textC(banner, OY + GH * CELLPX + 3, 1, C_INK);

  // controls
  if (!(ctrlMode == 0 && hasImu)) {
    cv->drawCircle(JOY_X, JOY_Y, JOY_R, C_SOFT);
    cv->fillCircle(JOY_X + wantDX * 22, JOY_Y + wantDY * 22, 13, touchDown ? C_SOFT : hex(0xD4E3C4));
  } else {
    textC("TILT TO WALK, TAP TO TOOT", JOY_Y - 4, 1, C_SOFT);
  }
  cv->fillCircle(BTN_X, BTN_Y, BTN_R, C_PINK);
  cv->drawCircle(BTN_X, BTN_Y, BTN_R, hex(0xC2507E));
  cv->setTextSize(1); cv->setTextColor(C_INK); cv->setCursor(BTN_X - 11, BTN_Y - 3); cv->print("TOOT");
  snprintf(b, sizeof(b), "%d/%d", player.maxBombs - player.bombsOut, player.maxBombs);
  cv->setTextColor(C_SOFT); cv->setCursor(BTN_X - strlen(b) * 3, BTN_Y + BTN_R + 4); cv->print(b);
}

Btn bMenu = { 112, 4, 56, 22 };
Btn bCtrl = { 6, 226, 76, 26 };
Btn bAxis = { 90, 226, 76, 26 };
Btn bFlip = { 6, 258, 160, 26 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 5, 0xFFFF);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 5, C_SOFT);
  int w = strlen(s) * 6;
  cv->setTextSize(1); cv->setTextColor(C_INK);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}

float tiltZeroX = 0, tiltZeroY = 0;

void drawTitle() {
  frameN++;
  cv->fillScreen(C_FLOOR1);
  for (int x = 0; x < SW; x += 13) { cv->fillRect(x, 0, 13, 13, C_SOLID); cv->fillRect(x, SH - 13, 13, 13, C_SOLID); }
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("FART", 44, 5, hex(0xC2507E));
  textC("MAN", 88, 5, C_INK);
  drawMan(SW / 2 - 20, 150, C_BLUE, false);
  for (int k = 0; k < 3; k++) cv->fillCircle(SW / 2 + 2 + k * 9 + (frameN / 6 + k) % 3, 152 - k * 2, 4 + (frameN / 8 + k) % 2, C_GAS);
  drawSniffer(SW / 2 + 34, 150, frameN / 8);
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 172, 1, C_INK);
  if ((millis() / 500) % 2) textC("TAP TO PLAY", 188, 1, C_INK);
  textC("GAS THE SNIFFERS, FIND THE THRONE", 204, 1, C_SOFT);
  if (hasImu) {
    drawBtn(bCtrl, ctrlMode == 0 ? "TILT" : "JOYSTICK");
    drawBtn(bAxis, tiltAxis == 0 ? "AXES NORMAL" : "AXES SWAPPED");
    drawBtn(bFlip, tiltFlip ? "TILT FLIPPED" : "TILT NORMAL");
  }
}

void drawResults() {
  drawGame();
  cv->fillRoundRect(10, 40, SW - 20, 236, 10, 0xFFFF);
  cv->drawRoundRect(10, 40, SW - 20, 236, 10, C_SOLID);
  textC("GAS OUT", 52, 2, hex(0xC2507E));
  char b[32];
  snprintf(b, sizeof(b), "%lu", (unsigned long)score);
  textC(b, 80, 2, C_INK);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 104, 1, C_GAS2);
  textC("HIGH SCORES", 124, 1, C_SOFT);
  cv->drawFastHLine(24, 135, SW - 48, C_SOFT);
  for (int i = 0; i < scores.count; i++) {
    cv->setTextSize(1);
    cv->setTextColor(i == newRank ? C_GAS2 : C_INK);
    cv->setCursor(22, 142 + i * 16);
    cv->print(scores.list[i].tag);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    cv->setCursor(SW - 22 - strlen(b) * 6, 142 + i * 16);
    cv->print(b);
  }
  if (scores.count == 0) textC("NONE YET", 146, 1, C_SOFT);
  if (overT > 40 && (millis() / 500) % 2) textC("TAP TO PLAY AGAIN", 250, 1, C_INK);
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


void readControls(bool tap) {
  wantDX = wantDY = 0;
  tootPressed = false;
  if (ctrlMode == 0 && hasImu) {
    float tx = accX - tiltZeroX, ty = accY - tiltZeroY;
    if (tiltFlip) { tx = -tx; ty = -ty; }
    if (tiltAxis == 1) { float t = tx; tx = ty; ty = t; }
    if (fabsf(tx) > 0.12f || fabsf(ty) > 0.12f) { if (fabsf(tx) > fabsf(ty)) wantDX = tx > 0 ? 1 : -1; else wantDY = ty > 0 ? 1 : -1; }
    tootPressed = tap;
    return;
  }
  for (int i = 0; i < nTouch; i++) {
    int x = tX[i], y = tY[i];
    if (hypotf(x - BTN_X, y - BTN_Y) < BTN_R + 10) { if (tap || nTouch > 1) tootPressed = true; continue; }
    if (y > OY + GH * CELLPX) {
      int dx = x - JOY_X, dy = y - JOY_Y;
      if (abs(dx) > 8 || abs(dy) > 8) { if (abs(dx) > abs(dy)) wantDX = dx > 0 ? 1 : -1; else wantDY = dy > 0 ? 1 : -1; }
    }
  }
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
  prefs.begin("fartman", false);
  scores.begin(prefs);
  ctrlMode = hasImu ? prefs.getUChar("ctrl", 1) : 1;
  tiltAxis = prefs.getUChar("axis", 0);
  tiltFlip = prefs.getUChar("flip", 0);
  for (int i = 0; i < 10; i++) { imuRead(); delay(5); }
  tiltZeroX = accX; tiltZeroY = accY;
  newRun();
}

bool wasDown = false;
int lastN = 0;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(1); return; }
  float dt = min(0.04f, (now - lastFrame) / 1000.0f);
  lastFrame = now;
  touchRead();
  imuRead();
  deckPoll();
  bool tap = (touchDown && !wasDown) || (nTouch > lastN);
  wasDown = touchDown;
  lastN = nTouch;

  if (state == 0) {
    if (touchDown && tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      if (hasImu && inBtn(bCtrl, touchX, touchY)) { ctrlMode = 1 - ctrlMode; prefs.putUChar("ctrl", ctrlMode); }
      else if (hasImu && inBtn(bAxis, touchX, touchY)) { tiltAxis = 1 - tiltAxis; prefs.putUChar("axis", tiltAxis); }
      else if (hasImu && inBtn(bFlip, touchX, touchY)) { tiltFlip = 1 - tiltFlip; prefs.putUChar("flip", tiltFlip); }
      else { newRun(); tiltZeroX = accX; tiltZeroY = accY; state = 1; wasDown = true; }
    }
    drawTitle();
  } else if (state == 1) {
    readControls(tap);
    update(dt);
    drawGame();
  } else {
    overT++;
    if (touchDown && tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      if (overT > 40) state = 0;
    }
    drawResults();
  }
  cv->flush();
}
