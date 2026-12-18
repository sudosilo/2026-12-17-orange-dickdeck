// Trebuchet Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47), held sideways.
// Siege a castle from across the field. Touch anywhere, drag back to set the angle and
// the power, let go to fire. Wind changes every shot and pushes the stone sideways.
// Knock down every red flag to take the castle. A flag falls when it is hit or when its
// tower loses half its height. Wood breaks in one hit, stone cracks first.
// Six stones per castle. Unused stones and the level number are a bonus.
// Back to the Dick Deck menu: MENU on the title or results screen, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "game_types.h"
#include "deck_scores.h"

#define PW 172
#define PH 320
#define SW 320   // landscape canvas
#define SH 172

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
        int px = constrain(PW - 1 - rx, 0, PW - 1);
        int py = constrain(ry, 0, PH - 1);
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

// ---------- field ----------
#define HUD 14
#define BASE_Y 150        // flat ground height at the launcher and the castle
#define BLK 8             // castle block size
#define MAXCOL 10
#define MAXROW 10
#define MAXFLAG 3
#define MAXPART 48
#define GRAV 0.12f
#define VMAX 7.4f
#define PULL_MAX 80.0f
#define TX 26             // trebuchet frame x
#define PIVOT_Y 124
#define ARM 22
#define STONES_PER_LEVEL 6

// block cell: 0 empty, 1 wood, 2 stone, 3 cracked stone
uint8_t blk[MAXCOL][MAXROW];
uint8_t colH[MAXCOL];
int ncol, cx0;
Flag flags[MAXFLAG];
int nflag;
int16_t groundY[SW];
float hillX, hillH;

Stone stone;
Part parts[MAXPART];
int level, score, stonesLeft, levelScore;
float wind;               // pixels per frame squared, times 1000
float armA;               // arm angle, 0 points straight up, positive leans back
float throwT;             // counts down while the arm swings
bool aiming = false;
int aimDX = 0, aimDY = 0;
float aimAng = 45, aimPow = 0;
int waitT = 0;            // frames after a stone lands before the next turn
uint8_t state = 0;        // 0 title, 1 playing, 2 results, 3 level clear
int overT = 0, clearT = 0, newRank = -1, shakeT = 0;
uint32_t frameN = 0;

float frand(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFF) / 65535.0f; }
int irand(int a, int b) { return a + (int)(esp_random() % (uint32_t)(b - a + 1)); }

void buildGround() {
  hillX = frand(120, 170);
  hillH = min(46.0f, 6.0f + level * 4.0f) * frand(0.7f, 1.0f);
  for (int x = 0; x < SW; x++) {
    float d = (x - hillX) / 30.0f;
    groundY[x] = (int16_t)(BASE_Y - hillH * expf(-d * d));
  }
}

void buildCastle() {
  memset(blk, 0, sizeof(blk));
  ncol = min(MAXCOL, 4 + level / 2);
  cx0 = SW - 10 - ncol * BLK;
  int maxH = min(MAXROW - 1, 3 + level);
  int stonePct = min(70, 15 + level * 6);
  for (int c = 0; c < ncol; c++) {
    int h = irand(2, maxH);
    if (c == 0 || c == ncol - 1) h = min(MAXROW - 1, h + 1);   // corner towers
    colH[c] = h;
    for (int r = 0; r < h; r++) blk[c][r] = (irand(0, 99) < stonePct) ? 2 : 1;
  }
  nflag = min(MAXFLAG, 1 + level / 3);
  // flags go on the tallest columns, never two on one column
  for (int i = 0; i < nflag; i++) {
    int best = -1;
    for (int c = 0; c < ncol; c++) {
      bool used = false;
      for (int j = 0; j < i; j++) if (flags[j].col == c) used = true;
      if (!used && (best < 0 || colH[c] > colH[best])) best = c;
    }
    flags[i] = { true, best, colH[best] };
  }
}

void newWind() {
  float span = min(6.0f, 1.0f + level * 0.6f);
  wind = roundf(frand(-span, span) * 2) / 2.0f;
  if (fabsf(wind) < 0.01f) wind = 0;
}

void startLevel() {
  buildGround();
  buildCastle();
  newWind();
  stonesLeft = STONES_PER_LEVEL;
  stone.on = false;
  armA = 2.4f; throwT = 0; waitT = 0; aiming = false; levelScore = 0;
}

void newGame() {
  level = 1; score = 0; newRank = -1;
  startLevel();
}

void endGame() { state = 2; overT = 0; newRank = scores.add(score); }

void burst(float x, float y, uint16_t col, int n) {
  for (int i = 0; i < MAXPART && n > 0; i++) if (!parts[i].on) {
    parts[i] = { true, x, y, frand(-1.8f, 1.8f), frand(-2.4f, 0.2f), (uint8_t)(14 + esp_random() % 12), col };
    n--;
  }
}

int flagsUp() { int n = 0; for (int i = 0; i < nflag; i++) if (flags[i].up) n++; return n; }

// a flag falls when it is hit or its tower loses half its height
void checkFlags() {
  for (int i = 0; i < nflag; i++) if (flags[i].up) {
    int h = colH[flags[i].col];
    if (h * 2 <= flags[i].startH) { flags[i].up = false; score += 100; levelScore += 100; shakeT = 8; }
  }
}

void removeBlock(int c, int r) {
  for (int k = r; k < MAXROW - 1; k++) blk[c][k] = blk[c][k + 1];
  blk[c][MAXROW - 1] = 0;
  if (colH[c] > 0) colH[c]--;
  score += 10; levelScore += 10;
}

uint16_t blockColor(uint8_t v) {
  if (v == 1) return hex(0xB07A40);
  if (v == 2) return hex(0x9AA0A8);
  return hex(0x7E848C);
}

// returns true when the stone is spent
bool hitBlock(int c, int r, float spd) {
  uint8_t &v = blk[c][r];
  float bx = cx0 + c * BLK + BLK / 2, by = BASE_Y - r * BLK - BLK / 2;
  burst(bx, by, blockColor(v), 6);
  if (v == 2) v = 3;
  else removeBlock(c, r);
  // a fast stone punches into the block behind it too
  if (spd > 5.2f && c + 1 < ncol && r < colH[c + 1]) {
    uint8_t &w = blk[c + 1][r];
    if (w == 2) w = 3; else removeBlock(c + 1, r);
  }
  checkFlags();
  shakeT = max(shakeT, 4);
  return true;
}

void fire() {
  float a = aimAng * DEG_TO_RAD;
  float v = aimPow * VMAX;
  stone = { true, (float)TX + 2, (float)PIVOT_Y - ARM, cosf(a) * v, -sinf(a) * v };
  stonesLeft--;
  throwT = 8;
}

void endShot() {
  stone.on = false;
  waitT = 40;
}

void stepStone() {
  stone.vx += wind * 0.003f;
  stone.vy += GRAV;
  float spd = sqrtf(stone.vx * stone.vx + stone.vy * stone.vy);
  int steps = (int)ceilf(spd / 1.5f);
  if (steps < 1) steps = 1;
  float sx = stone.vx / steps, sy = stone.vy / steps;
  for (int s = 0; s < steps; s++) {
    stone.x += sx; stone.y += sy;
    int ix = (int)stone.x;
    if (ix < -10 || ix > SW + 10 || stone.y > SH + 10) { endShot(); return; }
    // flags first, they stand on top of the towers
    for (int i = 0; i < nflag; i++) if (flags[i].up) {
      int fx = cx0 + flags[i].col * BLK + 2;
      int fy = BASE_Y - colH[flags[i].col] * BLK - 11;
      if (stone.x >= fx - 1 && stone.x <= fx + 7 && stone.y >= fy && stone.y <= fy + 11) {
        flags[i].up = false; score += 150; levelScore += 150; shakeT = 8;
        burst(stone.x, stone.y, hex(0xC8362B), 10);
        endShot(); return;
      }
    }
    int c = (int)floorf((stone.x - cx0) / BLK);
    int r = (int)floorf((BASE_Y - stone.y) / BLK);
    if (c >= 0 && c < ncol && r >= 0 && r < colH[c] && blk[c][r]) {
      hitBlock(c, r, spd);
      endShot(); return;
    }
    if (ix >= 0 && ix < SW && stone.y >= groundY[ix]) {
      burst(stone.x, groundY[ix], hex(0xA8895A), 8);
      endShot(); return;
    }
  }
}

void update() {
  frameN++;
  if (shakeT > 0) shakeT--;
  // arm swing: thrown forward fast, then eases back to rest
  if (throwT > 0) { throwT--; armA += (-1.1f - armA) * 0.55f; }
  else if (!stone.on) armA += (2.4f - armA) * 0.08f;
  if (stone.on) stepStone();
  else if (waitT > 0) {
    waitT--;
    if (waitT == 0) {
      if (flagsUp() == 0) { state = 3; clearT = 0; int bonus = stonesLeft * 50 + level * 100; score += bonus; levelScore += bonus; }
      else if (stonesLeft <= 0) endGame();
      else newWind();
    }
  }
  for (int i = 0; i < MAXPART; i++) if (parts[i].on) {
    Part &p = parts[i];
    p.x += p.vx; p.y += p.vy; p.vy += 0.15f;
    if (--p.life == 0) p.on = false;
  }
}

// ---------- drawing ----------
#define C_SKY hex(0xEAF2FB)
#define C_SKY2 hex(0xD6E6F7)
#define C_DIRT hex(0xD9C59A)
#define C_DIRT2 hex(0xB89C68)
#define C_INK hex(0x2E3338)
#define C_SOFT hex(0x6B6F75)
#define C_BLUE hex(0x2A62B0)
#define C_RED hex(0xC8362B)
#define C_WOOD hex(0x8A5A2B)

void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}

void drawField(int ox) {
  cv->fillRect(0, 0, SW, 70, C_SKY2);
  cv->fillRect(0, 70, SW, SH - 70, C_SKY);
  // two slow clouds
  int c1 = (int)(frameN / 6) % (SW + 60) - 30, c2 = (int)(frameN / 9 + 170) % (SW + 60) - 30;
  cv->fillRoundRect(c1, 28, 30, 9, 4, 0xFFFF);
  cv->fillRoundRect(c2, 46, 24, 8, 4, 0xFFFF);
  for (int x = 0; x < SW; x++) {
    int gy = groundY[x];
    cv->drawFastVLine(x + ox, gy, SH - gy, C_DIRT);
    cv->drawPixel(x + ox, gy, C_DIRT2);
  }
}

void drawTrebuchet(int ox) {
  int bx = TX + ox;
  // frame: two legs and a base
  cv->fillRect(bx - 12, BASE_Y - 3, 24, 3, C_WOOD);
  cv->drawLine(bx - 9, BASE_Y - 3, bx, PIVOT_Y, C_WOOD);
  cv->drawLine(bx + 9, BASE_Y - 3, bx, PIVOT_Y, C_WOOD);
  cv->drawLine(bx - 8, BASE_Y - 3, bx + 1, PIVOT_Y, C_WOOD);
  // arm: long end throws, short end holds the counterweight
  float sx = sinf(armA), sy = -cosf(armA);
  int tx = bx - (int)(sx * ARM), ty = PIVOT_Y + (int)(sy * ARM);
  int wx = bx + (int)(sx * 9), wy = PIVOT_Y - (int)(sy * 9);
  cv->drawLine(tx, ty, wx, wy, C_WOOD);
  cv->drawLine(tx + 1, ty, wx + 1, wy, C_WOOD);
  cv->fillRect(wx - 4, wy, 8, 7, C_INK);
  cv->fillCircle(bx, PIVOT_Y, 2, C_INK);
  // the loaded stone rides in the sling while waiting
  if (!stone.on && waitT == 0 && throwT == 0 && state == 1 && stonesLeft > 0) cv->fillCircle(tx, ty + 3, 2, C_INK);
}

void drawCastle(int ox) {
  for (int c = 0; c < ncol; c++) for (int r = 0; r < colH[c]; r++) {
    int x = cx0 + c * BLK + ox, y = BASE_Y - (r + 1) * BLK;
    uint8_t v = blk[c][r];
    cv->fillRect(x, y, BLK, BLK, blockColor(v));
    cv->drawRect(x, y, BLK, BLK, C_INK);
    if (v == 1) cv->drawFastHLine(x + 2, y + 4, BLK - 4, C_WOOD);
    if (v == 3) cv->drawLine(x + 2, y + 2, x + 5, y + 6, C_INK);
  }
  for (int i = 0; i < nflag; i++) if (flags[i].up) {
    int fx = cx0 + flags[i].col * BLK + 2 + ox;
    int fy = BASE_Y - colH[flags[i].col] * BLK - 11;
    cv->drawFastVLine(fx, fy, 11, C_INK);
    int wave = ((frameN / 8) + i) % 2;
    cv->fillTriangle(fx + 1, fy, fx + 1, fy + 6, fx + 7, fy + 2 + wave, C_RED);
  }
}

void drawHud() {
  cv->fillRect(0, 0, SW, HUD, 0xFFFF);
  cv->drawFastHLine(0, HUD, SW, C_BLUE);
  char b[32];
  cv->setTextSize(1);
  cv->setTextColor(C_INK);
  snprintf(b, sizeof(b), "%d", score);
  cv->setCursor(4, 3);
  cv->print(b);
  snprintf(b, sizeof(b), "LV %d", level);
  cv->setTextColor(C_SOFT);
  cv->setCursor(64, 3);
  cv->print(b);
  // stones left as dots
  for (int i = 0; i < stonesLeft; i++) cv->fillCircle(112 + i * 8, 7, 2, C_INK);
  // wind arrow and value
  snprintf(b, sizeof(b), "WIND %s%.1f", wind > 0 ? "+" : "", wind);
  int wx = SW - strlen(b) * 6 - 22;
  cv->setTextColor(C_BLUE);
  cv->setCursor(wx, 3);
  cv->print(b);
  int ax = SW - 12;
  int len = (int)(fabsf(wind) * 1.6f) + 2;
  if (wind > 0.01f) { cv->drawFastHLine(ax - len / 2, 7, len, C_BLUE); cv->fillTriangle(ax + len / 2, 7, ax + len / 2 - 3, 4, ax + len / 2 - 3, 10, C_BLUE); }
  else if (wind < -0.01f) { cv->drawFastHLine(ax - len / 2, 7, len, C_BLUE); cv->fillTriangle(ax - len / 2, 7, ax - len / 2 + 3, 4, ax - len / 2 + 3, 10, C_BLUE); }
  else cv->fillCircle(ax, 7, 2, C_BLUE);
}

void drawAim() {
  if (!aiming) return;
  // a short guide of the first part of the arc, wind left out so the read is still yours
  float a = aimAng * DEG_TO_RAD, v = aimPow * VMAX;
  float x = TX + 2, y = PIVOT_Y - ARM, vx = cosf(a) * v, vy = -sinf(a) * v;
  for (int i = 0; i < 26; i++) {
    vy += GRAV; x += vx; y += vy;
    if (i % 4 == 3) cv->fillCircle((int)x, (int)y, 1, C_BLUE);
  }
  char b[24];
  snprintf(b, sizeof(b), "%d DEG  %d%%", (int)roundf(aimAng), (int)roundf(aimPow * 100));
  cv->setTextSize(1);
  cv->setTextColor(C_INK);
  cv->setCursor(6, SH - 12);
  cv->print(b);
}

void drawGame() {
  int ox = shakeT > 0 ? ((shakeT % 2) ? 2 : -2) : 0;
  drawField(0);
  drawCastle(ox);
  drawTrebuchet(0);
  if (stone.on) { cv->fillCircle((int)stone.x, (int)stone.y, 2, C_INK); }
  for (int i = 0; i < MAXPART; i++) if (parts[i].on) cv->fillRect((int)parts[i].x, (int)parts[i].y, 2, 2, parts[i].col);
  drawAim();
  drawHud();
  if (state == 1 && !aiming && !stone.on && waitT == 0 && stonesLeft == STONES_PER_LEVEL && level == 1 && (millis() / 500) % 2)
    textC("DRAG BACK, LET GO", 30, 1, C_BLUE);
}

Btn bMenu = { SW - 60, 20, 54, 20 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 5, 0xFFFF);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 5, C_INK);
  int w = strlen(s) * 6;
  cv->setTextSize(1);
  cv->setTextColor(C_INK);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}

void drawTitle() {
  frameN++;
  drawField(0);
  armA = 2.4f - fabsf(sinf(frameN * 0.03f)) * 3.4f;
  drawTrebuchet(0);
  drawCastle(0);
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("TREBUCHET", 26, 3, C_BLUE);
  textC("MINI", 54, 2, C_INK);
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 80, 1, C_INK);
  if ((millis() / 500) % 2) textC("TAP TO PLAY", 96, 1, C_BLUE);
  textC("DRAG BACK TO AIM, LET GO TO FIRE", 160, 1, C_SOFT);
}

void drawClear() {
  drawGame();
  cv->fillRoundRect(70, 44, SW - 140, 64, 10, 0xFFFF);
  cv->drawRoundRect(70, 44, SW - 140, 64, 10, C_INK);
  textC("CASTLE", 52, 2, C_INK);
  textC("TAKEN", 72, 2, C_BLUE);
  char b[24];
  snprintf(b, sizeof(b), "LEVEL +%d", levelScore);
  textC(b, 94, 1, C_SOFT);
}

void drawResults() {
  drawGame();
  cv->fillRoundRect(40, 18, SW - 80, 148, 10, 0xFFFF);
  cv->drawRoundRect(40, 18, SW - 80, 148, 10, C_INK);
  textC("OUT OF STONES", 26, 2, C_BLUE);
  char b[32];
  snprintf(b, sizeof(b), "%d  LEVEL %d", score, level);
  textC(b, 46, 1, C_INK);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 58, 1, C_BLUE);
  textC("HIGH SCORES", 72, 1, C_SOFT);
  cv->drawFastHLine(70, 82, SW - 140, C_SOFT);
  for (int i = 0; i < scores.count; i++) {
    cv->setTextSize(1);
    cv->setTextColor(i == newRank ? C_BLUE : C_INK);
    cv->setCursor(72, 88 + i * 12);
    cv->print(scores.list[i].tag);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    cv->setCursor(SW - 72 - strlen(b) * 6, 88 + i * 12);
    cv->print(b);
  }
  if (scores.count == 0) textC("NONE YET", 92, 1, C_SOFT);
  if (overT > 40 && (millis() / 500) % 2) textC("TAP TO PLAY AGAIN", 152, 1, C_INK);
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
  deckInit();
  touchInit();
  prefs.begin("trebuchet", false);
  scores.begin(prefs);
  newGame();
}

bool wasDown = false;
int downX = 0, downY = 0;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(1); return; }
  lastFrame = now;
  touchRead();
  deckPoll();
  bool tap = touchDown && !wasDown;
  bool release = !touchDown && wasDown;

  if (state == 0) {
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      newGame();
      state = 1;
      wasDown = true;
      return;
    }
    drawTitle();
  } else if (state == 1) {
    bool ready = !stone.on && waitT == 0 && throwT == 0 && stonesLeft > 0;
    if (tap && ready) { aiming = true; downX = touchX; downY = touchY; aimPow = 0; }
    if (aiming && touchDown) {
      // pull back from where the finger landed: the stone flies the other way
      float dx = downX - touchX, dy = downY - touchY;
      float len = sqrtf(dx * dx + dy * dy);
      aimPow = min(len, PULL_MAX) / PULL_MAX;
      if (len > 4) aimAng = constrain(atan2f(-dy, dx) * RAD_TO_DEG, 5.0f, 85.0f);
    }
    if (aiming && release) {
      aiming = false;
      if (aimPow > 0.08f) fire();
    }
    update();
    if (state == 2) drawResults();
    else drawGame();
  } else if (state == 3) {
    clearT++;
    for (int i = 0; i < MAXPART; i++) if (parts[i].on) { Part &p = parts[i]; p.x += p.vx; p.y += p.vy; p.vy += 0.15f; if (--p.life == 0) p.on = false; }
    drawClear();
    if (clearT > 80) { level++; startLevel(); state = 1; }
  } else {
    overT++;
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      if (overT > 40) state = 0;
    }
    drawResults();
  }
  wasDown = touchDown;
  cv->flush();
}
