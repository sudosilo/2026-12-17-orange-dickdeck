// Brick Breaker for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Drag a finger anywhere on the screen to slide the paddle. Tap to launch the ball.
// Clear every breakable brick to move to the next board. Blue bricks take two hits,
// navy bricks take three, gray steel never breaks. Broken bricks sometimes drop a capsule:
// W widens the paddle, M splits the ball into three, S slows the ball, L adds a life.
// Score is bricks broken times the board number. Three lives to start.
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

#define C_BG hex(0xF4F8FF)
#define C_INK hex(0x16203A)
#define C_SOFT hex(0x6B7A99)
#define C_BLUE hex(0x1E6FE8)
#define C_BLUE2 hex(0x7FB2FF)
#define C_RED hex(0xE04030)
#define C_GRID hex(0xE3ECFA)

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

// ---------- board ----------
#define COLS 8
#define ROWS 10
#define BW 20
#define BH 10
#define BX0 6
#define BY0 40
#define HUD 30
#define PAD_Y 290
#define PAD_H 7
#define BALL_R 3
#define MAXBALL 6
#define MAXDROP 6
#define MAXPART 40

// brick cell: 0 empty, 1 one hit, 2 two hits, 3 three hits, 9 steel
uint8_t brick[ROWS][COLS];
uint8_t brickTint[ROWS];

// first boards are drawn by hand, after that they are rolled from the board number
const char *const LAYOUTS[] = {
  "........"
  "........"
  "11111111"
  "11111111"
  "11111111"
  "11111111"
  "........"
  "........"
  "........"
  "........",

  "........"
  "1......1"
  "21....12"
  "221..122"
  "22211222"
  "22211222"
  "221..122"
  "21....12"
  "1......1"
  "........",

  "........"
  "33333333"
  "1.1.1.1."
  ".2.2.2.2"
  "1.1.1.1."
  ".2.2.2.2"
  "........"
  "99....99"
  "........"
  "........",

  "...11..."
  "..1221.."
  ".123321."
  "12399321"
  ".123321."
  "..1221.."
  "...11..."
  "........"
  "9......9"
  "........",

  "22222222"
  "2......2"
  "2.3333.2"
  "2.3113.2"
  "2.3113.2"
  "2.3333.2"
  "2......2"
  "22222222"
  "........"
  "..9999..",
};
#define NLAYOUT 5

const uint16_t TINTS[6] = { hex(0xF2A33A), hex(0x3FBF7F), hex(0xE85D75), hex(0xA070E0), hex(0x36C2C2), hex(0xF06A3A) };

Ball balls[MAXBALL];
Drop drops[MAXDROP];
Part parts[MAXPART];
float padX, padW, padTargetX;
float speed;
int lives, board, score, bricksLeft;
bool stuck;          // ball resting on the paddle waiting for a tap
uint32_t wideUntil, slowUntil, frameN;
uint8_t state = 0;   // 0 title, 1 playing, 2 results, 3 board clear
int overT = 0, clearT = 0, newRank = -1, shakeT = 0;

float frand(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFF) / 65535.0f; }

void buildBoard() {
  memset(brick, 0, sizeof(brick));
  if (board <= NLAYOUT) {
    const char *L = LAYOUTS[board - 1];
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) {
      char ch = L[r * COLS + c];
      brick[r][c] = ch == '.' ? 0 : ch - '0';
    }
  } else {
    // mirrored random board, tougher bricks and more steel as boards climb
    int rows = min(ROWS, 5 + board / 3);
    int tough = min(70, board * 5);
    int steel = min(14, board - NLAYOUT + 2);
    for (int r = 0; r < rows; r++) for (int c = 0; c < COLS / 2; c++) {
      uint8_t v = 0;
      int roll = esp_random() % 100;
      if (roll < 78) {
        v = 1;
        int t = esp_random() % 100;
        if (t < tough) v = 2;
        if (t < tough / 3) v = 3;
      } else if (roll < 78 + steel && r > 1) v = 9;
      brick[r][c] = v;
      brick[r][COLS - 1 - c] = v;
    }
  }
  bricksLeft = 0;
  for (int r = 0; r < ROWS; r++) {
    brickTint[r] = (r + board) % 6;
    for (int c = 0; c < COLS; c++) if (brick[r][c] && brick[r][c] != 9) bricksLeft++;
  }
}

float baseSpeed() { return min(4.6f, 2.6f + board * 0.18f); }

void parkBall() {
  for (int i = 0; i < MAXBALL; i++) balls[i].on = false;
  balls[0] = { true, padX, PAD_Y - BALL_R - 1, 0, 0 };
  stuck = true;
  speed = baseSpeed();
}

void launch() {
  stuck = false;
  float a = frand(-0.5f, 0.5f);
  balls[0].vx = sinf(a) * speed;
  balls[0].vy = -cosf(a) * speed;
}

void startBoard() {
  buildBoard();
  for (int i = 0; i < MAXDROP; i++) drops[i].on = false;
  wideUntil = slowUntil = 0;
  padW = 34;
  parkBall();
}

void newGame() {
  lives = 3; board = 1; score = 0; newRank = -1;
  padX = padTargetX = SW / 2;
  startBoard();
}

void endGame() { state = 2; overT = 0; newRank = scores.add(score); }

void burst(float x, float y, uint16_t col, int n) {
  for (int i = 0; i < MAXPART && n > 0; i++) if (!parts[i].on) {
    parts[i] = { true, x, y, frand(-1.6f, 1.6f), frand(-1.8f, 0.6f), (uint8_t)(14 + esp_random() % 10), col };
    n--;
  }
}

uint16_t brickColor(int r, int c) {
  uint8_t v = brick[r][c];
  if (v == 9) return hex(0x9AA3B2);
  if (v == 3) return hex(0x123C8C);
  if (v == 2) return C_BLUE;
  return TINTS[brickTint[r]];
}

void hitBrick(int r, int c) {
  uint8_t &v = brick[r][c];
  float cx = BX0 + c * BW + BW / 2, cy = BY0 + r * BH + BH / 2;
  if (v == 9) { burst(cx, cy, hex(0xFFFFFF), 2); return; }
  uint16_t col = brickColor(r, c);
  v--;
  if (v == 0) {
    bricksLeft--;
    score += board;
    burst(cx, cy, col, 6);
    if (esp_random() % 100 < 14) {
      for (int i = 0; i < MAXDROP; i++) if (!drops[i].on) {
        int roll = esp_random() % 100;
        uint8_t k = roll < 38 ? 0 : roll < 70 ? 1 : roll < 92 ? 2 : 3;
        drops[i] = { true, cx, cy, k };
        break;
      }
    }
  } else burst(cx, cy, col, 2);
}

// steps the ball in small slices so it never skips through a brick
void moveBall(Ball &b) {
  float sp = sqrtf(b.vx * b.vx + b.vy * b.vy);
  int steps = (int)ceilf(sp / 1.5f);
  if (steps < 1) steps = 1;
  float sx = b.vx / steps, sy = b.vy / steps;
  for (int s = 0; s < steps && b.on; s++) {
    b.x += sx;
    if (b.x < BALL_R) { b.x = BALL_R; b.vx = fabsf(b.vx); sx = fabsf(sx); }
    if (b.x > SW - BALL_R) { b.x = SW - BALL_R; b.vx = -fabsf(b.vx); sx = -fabsf(sx); }
    int c = (int)floorf((b.x - BX0) / BW), r = (int)floorf((b.y - BY0) / BH);
    for (int dx = -1; dx <= 1; dx += 2) {
      int cc = (int)floorf((b.x + dx * BALL_R - BX0) / BW);
      if (r >= 0 && r < ROWS && cc >= 0 && cc < COLS && brick[r][cc] && b.y >= BY0) {
        hitBrick(r, cc);
        b.x -= sx; b.vx = -b.vx; sx = -sx;
        break;
      }
    }
    b.y += sy;
    if (b.y < HUD + BALL_R) { b.y = HUD + BALL_R; b.vy = fabsf(b.vy); sy = fabsf(sy); }
    c = (int)floorf((b.x - BX0) / BW);
    for (int dy = -1; dy <= 1; dy += 2) {
      int rr = (int)floorf((b.y + dy * BALL_R - BY0) / BH);
      if (rr >= 0 && rr < ROWS && c >= 0 && c < COLS && brick[rr][c] && b.x >= BX0) {
        hitBrick(rr, c);
        b.y -= sy; b.vy = -b.vy; sy = -sy;
        break;
      }
    }
    // paddle: where the ball lands on it sets the bounce angle
    if (b.vy > 0 && b.y + BALL_R >= PAD_Y && b.y - BALL_R <= PAD_Y + PAD_H && fabsf(b.x - padX) <= padW / 2 + BALL_R) {
      float off = constrain((b.x - padX) / (padW / 2 + BALL_R), -1.0f, 1.0f);
      float a = off * 1.05f;
      float spd = sqrtf(b.vx * b.vx + b.vy * b.vy);
      b.vx = sinf(a) * spd;
      b.vy = -cosf(a) * spd;
      b.y = PAD_Y - BALL_R - 1;
      sx = b.vx / steps; sy = b.vy / steps;
    }
    if (b.y > SH + 8) b.on = false;
  }
  // keep it from getting stuck flying almost flat
  if (fabsf(b.vy) < 0.6f) { b.vy = b.vy < 0 ? -0.6f : 0.6f; }
}

void setSpeed(float s) {
  for (int i = 0; i < MAXBALL; i++) if (balls[i].on) {
    Ball &b = balls[i];
    float cur = sqrtf(b.vx * b.vx + b.vy * b.vy);
    if (cur > 0.01f) { b.vx *= s / cur; b.vy *= s / cur; }
  }
}

void catchDrop(uint8_t k) {
  uint32_t now = millis();
  if (k == 0) { wideUntil = now + 12000; }
  else if (k == 1) {
    // split every live ball into three
    if (stuck) launch();
    int n = 0; Ball src[MAXBALL];
    for (int i = 0; i < MAXBALL; i++) if (balls[i].on) src[n++] = balls[i];
    for (int j = 0; j < n; j++) for (int t = -1; t <= 1; t += 2) {
      for (int i = 0; i < MAXBALL; i++) if (!balls[i].on) {
        Ball b = src[j];
        float a = atan2f(b.vx, -b.vy) + t * 0.45f;
        float spd = sqrtf(b.vx * b.vx + b.vy * b.vy);
        if (spd < 0.1f) spd = speed;
        b.vx = sinf(a) * spd; b.vy = -cosf(a) * spd;
        balls[i] = b;
        break;
      }
    }
  }
  else if (k == 2) { slowUntil = now + 9000; }
  else lives = min(lives + 1, 6);
  score += 5;
}

void update() {
  frameN++;
  uint32_t now = millis();
  if (shakeT > 0) shakeT--;
  float targetW = now < wideUntil ? 54 : 34;
  padW += (targetW - padW) * 0.2f;
  padX += (padTargetX - padX) * 0.6f;
  padX = constrain(padX, padW / 2, SW - padW / 2);

  // ball speed creeps up through a board, the slow capsule pulls it back
  speed = min(speed + 0.0009f, baseSpeed() + 1.6f);
  float want = now < slowUntil ? baseSpeed() * 0.65f : speed;
  if (!stuck) setSpeed(want);

  int alive = 0;
  for (int i = 0; i < MAXBALL; i++) if (balls[i].on) {
    if (stuck && i == 0) { balls[0].x = padX; balls[0].y = PAD_Y - BALL_R - 1; alive++; continue; }
    moveBall(balls[i]);
    if (balls[i].on) alive++;
  }
  if (alive == 0) {
    lives--;
    shakeT = 10;
    if (lives <= 0) { endGame(); return; }
    wideUntil = slowUntil = 0;
    parkBall();
  }

  for (int i = 0; i < MAXDROP; i++) if (drops[i].on) {
    Drop &d = drops[i];
    d.y += 1.4f;
    if (d.y >= PAD_Y - 4 && d.y <= PAD_Y + PAD_H + 4 && fabsf(d.x - padX) <= padW / 2 + 6) { d.on = false; catchDrop(d.kind); burst(d.x, d.y, C_BLUE2, 6); }
    else if (d.y > SH + 8) d.on = false;
  }
  for (int i = 0; i < MAXPART; i++) if (parts[i].on) {
    Part &p = parts[i];
    p.x += p.vx; p.y += p.vy; p.vy += 0.15f;
    if (--p.life == 0) p.on = false;
  }

  if (bricksLeft <= 0) { state = 3; clearT = 0; score += 20 * board; }
}

// ---------- drawing ----------
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}

void drawBrick(int x, int y, uint16_t col, uint8_t v) {
  cv->fillRect(x + 1, y + 1, BW - 2, BH - 2, col);
  cv->drawFastHLine(x + 2, y + 2, BW - 4, 0xFFFF);
  cv->drawRect(x + 1, y + 1, BW - 2, BH - 2, C_INK);
  if (v == 9) { cv->drawLine(x + 4, y + 3, x + 8, y + BH - 3, C_INK); cv->drawLine(x + 11, y + 3, x + 15, y + BH - 3, C_INK); }
}

void drawPaddle(int ox) {
  int x = (int)(padX - padW / 2) + ox;
  cv->fillRoundRect(x, PAD_Y, (int)padW, PAD_H, 3, C_BLUE);
  cv->drawFastHLine(x + 3, PAD_Y + 1, (int)padW - 6, C_BLUE2);
  cv->drawRoundRect(x, PAD_Y, (int)padW, PAD_H, 3, C_INK);
}

const char DROP_CH[4] = { 'W', 'M', 'S', 'L' };
const uint32_t DROP_COL[4] = { 0x3FBF7F, 0xA070E0, 0xF2A33A, 0xE04030 };

void drawGame() {
  int ox = shakeT > 0 ? ((shakeT % 2) ? 2 : -2) : 0;
  cv->fillScreen(C_BG);
  for (int y = HUD + 10; y < SH; y += 16) cv->drawFastHLine(0, y, SW, C_GRID);

  // hud
  cv->fillRect(0, 0, SW, HUD - 4, 0xFFFF);
  cv->drawFastHLine(0, HUD - 4, SW, C_BLUE);
  char b[24];
  snprintf(b, sizeof(b), "%d", score);
  cv->setTextSize(2);
  cv->setTextColor(C_INK);
  cv->setCursor(6, 5);
  cv->print(b);
  snprintf(b, sizeof(b), "BOARD %d", board);
  cv->setTextSize(1);
  cv->setTextColor(C_SOFT);
  cv->setCursor(SW - strlen(b) * 6 - 6, 4);
  cv->print(b);
  for (int i = 0; i < lives; i++) cv->fillCircle(SW - 9 - i * 10, 17, 3, C_BLUE);

  for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (brick[r][c]) drawBrick(BX0 + c * BW + ox, BY0 + r * BH, brickColor(r, c), brick[r][c]);

  for (int i = 0; i < MAXDROP; i++) if (drops[i].on) {
    Drop &d = drops[i];
    int x = (int)d.x - 8 + ox, y = (int)d.y - 5;
    cv->fillRoundRect(x, y, 16, 10, 5, hex(DROP_COL[d.kind]));
    cv->drawRoundRect(x, y, 16, 10, 5, C_INK);
    cv->setTextSize(1);
    cv->setTextColor(0xFFFF);
    cv->setCursor(x + 5, y + 1);
    cv->print(DROP_CH[d.kind]);
  }
  for (int i = 0; i < MAXPART; i++) if (parts[i].on) cv->fillRect((int)parts[i].x + ox, (int)parts[i].y, 2, 2, parts[i].col);

  drawPaddle(ox);
  for (int i = 0; i < MAXBALL; i++) if (balls[i].on) {
    cv->fillCircle((int)balls[i].x + ox, (int)balls[i].y, BALL_R, 0xFFFF);
    cv->drawCircle((int)balls[i].x + ox, (int)balls[i].y, BALL_R, C_INK);
  }
  uint32_t now = millis();
  int ty = PAD_Y + 14;
  cv->setTextSize(1);
  if (now < wideUntil) { cv->setTextColor(hex(DROP_COL[0])); cv->setCursor(6, ty); cv->print("WIDE"); }
  if (now < slowUntil) { cv->setTextColor(hex(DROP_COL[2])); cv->setCursor(SW - 30, ty); cv->print("SLOW"); }
  if (stuck && state == 1 && (now / 400) % 2) textC("TAP TO LAUNCH", 250, 1, C_BLUE);
}

Btn bMenu = { 112, 4, 56, 22 };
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

// title: a little demo wall that the ball chips away at
void drawTitle() {
  frameN++;
  cv->fillScreen(C_BG);
  for (int y = 10; y < SH; y += 16) cv->drawFastHLine(0, y, SW, C_GRID);
  for (int c = 0; c < COLS; c++) for (int r = 0; r < 3; r++) {
    if (((c * 7 + r * 3 + frameN / 20) % 11) == 0) continue;
    drawBrick(BX0 + c * BW, 34 + r * BH, r == 1 ? C_BLUE : TINTS[(c + r) % 6], 1);
  }
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("BRICK", 90, 4, C_BLUE);
  textC("BREAKER", 128, 3, C_INK);
  float t = frameN * 0.05f;
  int bx = SW / 2 + (int)(sinf(t) * 50), by = 200 + (int)(fabsf(cosf(t * 1.3f)) * -26);
  cv->fillCircle(bx, by, BALL_R, 0xFFFF);
  cv->drawCircle(bx, by, BALL_R, C_INK);
  padX = SW / 2 + sinf(t) * 46; padW = 34;
  int x = (int)(padX - padW / 2);
  cv->fillRoundRect(x, 216, 34, PAD_H, 3, C_BLUE);
  cv->drawRoundRect(x, 216, 34, PAD_H, 3, C_INK);
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 240, 1, C_INK);
  if ((millis() / 500) % 2) textC("TAP TO PLAY", 258, 1, C_BLUE);
  textC("DRAG ANYWHERE TO MOVE", 284, 1, C_SOFT);
  textC("CATCH THE CAPSULES", 298, 1, C_SOFT);
}

void drawClear() {
  drawGame();
  cv->fillRoundRect(14, 120, SW - 28, 74, 10, 0xFFFF);
  cv->drawRoundRect(14, 120, SW - 28, 74, 10, C_INK);
  textC("BOARD", 132, 2, C_INK);
  textC("CLEAR", 152, 2, C_BLUE);
  char b[24];
  snprintf(b, sizeof(b), "BONUS %d", 20 * board);
  textC(b, 178, 1, C_SOFT);
}

void drawResults() {
  drawGame();
  cv->fillRoundRect(10, 40, SW - 20, 236, 10, 0xFFFF);
  cv->drawRoundRect(10, 40, SW - 20, 236, 10, C_INK);
  textC("GAME OVER", 52, 2, C_BLUE);
  char b[32];
  snprintf(b, sizeof(b), "%d", score);
  textC(b, 78, 2, C_INK);
  snprintf(b, sizeof(b), "REACHED BOARD %d", board);
  textC(b, 98, 1, C_SOFT);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 112, 1, C_BLUE);
  textC("HIGH SCORES", 128, 1, C_SOFT);
  cv->drawFastHLine(24, 139, SW - 48, C_SOFT);
  for (int i = 0; i < scores.count; i++) {
    cv->setTextSize(1);
    cv->setTextColor(i == newRank ? C_BLUE : C_INK);
    cv->setCursor(22, 146 + i * 16);
    cv->print(scores.list[i].tag);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    cv->setCursor(SW - 22 - strlen(b) * 6, 146 + i * 16);
    cv->print(b);
  }
  if (scores.count == 0) textC("NONE YET", 150, 1, C_SOFT);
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
  prefs.begin("brickbreak", false);
  scores.begin(prefs);
  newGame();
}

bool wasDown = false;
int dragLastX = 0, downX = 0, downY = 0;
bool dragMoved = false;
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
      wasDown = touchDown;
      dragLastX = touchX; downX = touchX; downY = touchY; dragMoved = true;
      return;
    }
    drawTitle();
  } else if (state == 1) {
    // relative drag: the paddle moves with the finger from wherever it lands
    if (tap) { dragLastX = touchX; downX = touchX; downY = touchY; dragMoved = false; }
    if (touchDown && !tap) {
      padTargetX += (touchX - dragLastX) * 1.4f;
      padTargetX = constrain(padTargetX, padW / 2, SW - padW / 2);
      dragLastX = touchX;
      if (abs(touchX - downX) > 6 || abs(touchY - downY) > 6) dragMoved = true;
    }
    if (release && stuck && !dragMoved) launch();
    update();
    if (state == 1 || state == 3) drawGame();
    else drawResults();
  } else if (state == 3) {
    clearT++;
    for (int i = 0; i < MAXPART; i++) if (parts[i].on) { Part &p = parts[i]; p.x += p.vx; p.y += p.vy; p.vy += 0.15f; if (--p.life == 0) p.on = false; }
    drawClear();
    if (clearT > 70) { board++; startBoard(); state = 1; dragMoved = true; }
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
