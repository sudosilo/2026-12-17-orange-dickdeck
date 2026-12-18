// Blue Belt Micro for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Small version of the browser game sudosilo/2026-12-18-blue-bluebelt.
// A clumsy ninja in shoes two sizes too big. He trips, faceplants and gets shot, says OUCH, and never dies.
// Tilt the deck left and right to run. Touch anywhere to jump, and hold longer to jump higher.
// Jump off a wall while tilting toward it to climb the same wall.
// Grab the gold, step on the blue switch to open the door, then reach the door.
// Sometimes a shoe flies off. The door will not let him leave without it.
// Turrets only shoot when their light finds him, and the shots can still be dodged.
// Back to the Dick Deck menu: MENU on the title or results screen, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "game_types.h"
#include "deck_scores.h"
#include "levels.h"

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

#define C_BG hex(0xE3ECF8)
#define C_BG2 hex(0xEEF4FB)
#define C_WALL hex(0x34405A)
#define C_BLUE hex(0x2F7DE1)
#define C_BLUE2 hex(0x1B5FBF)
#define C_LBLUE hex(0x9FC2F0)
#define C_INK hex(0x1D2433)
#define C_SOFT hex(0x6B7A90)
#define C_GOLD hex(0xE8B923)
#define C_GOLD2 hex(0xB88A10)
#define C_RED hex(0xE0563B)
#define C_SPIKE hex(0x8A94A6)
#define C_CONE hex(0xF3E7B3)
#define C_CONE2 hex(0xF5C9BE)
#define C_DOOR hex(0xA9B4C4)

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

uint8_t tiltAxis = 0;
uint8_t tiltFlip = 0;
float tiltZero = 0;
float tiltRaw() { return tiltAxis == 0 ? accX : accY; }
float tiltValue() { float t = tiltRaw() - tiltZero; return tiltFlip ? -t : t; }

// ---------- world ----------
#define TS 12
#define GY 14
#define VIEW_H (SH - GY)
#define MAXW 80
#define MAXH 40
#define NGOLD 16
#define NTUR 10
#define NBUL 16
#define NPART 40

char grid[MAXH][MAXW];
int COLS = 20, ROWS = 14;
Ninja p;
Shoe shoe;
Gold golds[NGOLD]; int nGold = 0;
Turret turrets[NTUR]; int nTur = 0;
Bullet bullets[NBUL];
Part parts[NPART];
bool switchOn = false;
int lvl = 0, tick = 0, ouches = 0, goldTotal = 0;
uint32_t score = 0, levelStartMs = 0;
float camX = 0, camY = 0;
char banner[30]; int bannerT = 0;
char bubbleT = 0; float bubX = 0, bubY = 0;
uint8_t state = 0;   // 0 title, 1 playing, 2 results, 3 level clear
int overT = 0, newRank = -1, clearT = 0;
bool inJump = false, wantL = false, wantR = false, jumpHeld = false;
float tiltAmt = 0;

const float G = 0.022f, MAXF = 0.5f, ACC_G = 0.014f, ACC_A = 0.013f, MAXV = 0.2f, JUMP = 0.24f, THRUST = 0.02f, WJX = 0.13f, WJY = 0.26f, SLIDE = 0.07f, SPLAT = 7.0f;
const int HOLD = 16;

float frand() { return (esp_random() & 0xFFFF) / 65535.0f; }
void setBanner(const char *t) { strncpy(banner, t, sizeof(banner) - 1); banner[sizeof(banner) - 1] = 0; bannerT = 110; }

static const char *LUCK[] = { "A PIGEON BROKE THE FALL", "LANDED ON LAUNDRY", "FELL ON HIS OWN HAT", "A BOX TOOK THE HIT", "BOUNCED OFF A MATTRESS", "BELT CAUGHT A HOOK. LUCKY" };
static const char *TRIP[] = { "TRIPPED ON NOTHING", "SHOES TWO SIZES TOO BIG", "WRONG SHOES. NEEDS THEM", "SHOE FOLDED UNDER HIM", "STEPPED ON HIS OWN BELT", "KICKED HIS OWN ANKLE" };
static const char *SHOT[] = { "SHOT IN THE BELT BUCKLE", "BOUNCED OFF HIS LUCKY COIN", "HEADBAND TOOK ONE. FINE" };

char tile(int x, int y) { if (x < 0 || y < 0 || x >= COLS || y >= ROWS) return '#'; return grid[y][x]; }
bool solid(int x, int y) { return tile(x, y) == '#'; }

void addPart(float x, float y, float vx, float vy, int life, uint16_t c) {
  for (int i = 0; i < NPART; i++) if (!parts[i].live) { parts[i] = { true, x, y, vx, vy, life, c }; return; }
}

void camera(bool snap) {
  float vw = (float)SW / TS, vh = (float)VIEW_H / TS;
  float tx = p.x + p.w / 2 - vw / 2, ty = p.y + p.h / 2 - vh * 0.55f;
  tx = COLS <= vw ? (COLS - vw) / 2 : max(0.0f, min(COLS - vw, tx));
  ty = ROWS <= vh ? (ROWS - vh) / 2 : max(0.0f, min(ROWS - vh, ty));
  if (snap) { camX = tx; camY = ty; } else { camX += (tx - camX) * 0.15f; camY += (ty - camY) * 0.15f; }
}

void loadLevel(int i) {
  lvl = i;
  const LevelDef &L = LEVELS[i];
  COLS = L.w; ROWS = L.h;
  nGold = 0; nTur = 0; switchOn = false;
  for (int k = 0; k < NBUL; k++) bullets[k].live = false;
  for (int k = 0; k < NPART; k++) parts[k].live = false;
  int sx = 1, sy = ROWS - 3;
  for (int y = 0; y < ROWS; y++)
    for (int x = 0; x < COLS; x++) {
      char c = pgm_read_byte(L.rows + y * COLS + x);
      if (c == 'P') { sx = x; sy = y; c = '.'; }
      else if (c == 'G') { if (nGold < NGOLD) golds[nGold++] = { x + 0.5f, y + 0.5f, false }; c = '.'; }
      else if (c == 'T') { if (nTur < NTUR) { Turret &t = turrets[nTur++]; t = { x + 0.5f, y + 0.5f, 1.5708f, x * 0.7f + y, 1.5708f, 0, 0, false }; } c = '.'; }
      grid[y][x] = c;
    }
  memset(&p, 0, sizeof(p));
  p.x = sx + 0.2f; p.y = sy + 0.1f; p.w = 0.6f; p.h = 0.9f; p.face = 1; p.peak = p.y;
  shoe.out = false;
  levelStartMs = millis();
  camera(true);
  bannerT = 0;
}

void ouch(uint8_t kind, int dur, const char *msg) {
  ouches++;
  p.down = dur; p.downKind = kind;
  bubbleT = 45; bubX = p.x + p.w / 2; bubY = p.y - 0.2f;
  for (int i = 0; i < 8; i++) addPart(p.x + p.w / 2, p.y + p.h, (frand() - 0.5f) * 0.15f, -frand() * 0.15f, 25, hex(0x9FB4CF));
  if (msg) setBanner(msg);
  if (!shoe.out && (kind == 1 || kind == 2) && frand() < 0.45f) {
    shoe = { true, false, p.x + p.w / 2, p.y + p.h * 0.7f, (frand() < 0.5f ? -1 : 1) * (0.08f + frand() * 0.08f), -0.3f, 0 };
    setBanner("LOST A SHOE. NEEDS IT LATER");
  }
}

void moveX() {
  p.x += p.vx;
  int r0 = (int)floorf(p.y), r1 = (int)floorf(p.y + p.h - 0.001f);
  if (p.vx > 0) { int c = (int)floorf(p.x + p.w); for (int r = r0; r <= r1; r++) if (solid(c, r)) { p.x = c - p.w - 0.0001f; p.vx = 0; break; } }
  else if (p.vx < 0) { int c = (int)floorf(p.x); for (int r = r0; r <= r1; r++) if (solid(c, r)) { p.x = c + 1.0001f; p.vx = 0; break; } }
}
void land(float drop) {
  if (drop > SPLAT && p.down <= 0) { ouch(2, 55, LUCK[esp_random() % 6]); p.vx *= 0.3f; }
}
void moveY() {
  if (!p.ground && p.y < p.peak) p.peak = p.y;
  p.y += p.vy;
  int c0 = (int)floorf(p.x), c1 = (int)floorf(p.x + p.w - 0.001f);
  p.ground = false;
  if (p.vy > 0) { int r = (int)floorf(p.y + p.h); for (int c = c0; c <= c1; c++) if (solid(c, r)) { p.y = r - p.h - 0.0001f; p.vy = 0; p.ground = true; land(p.y - p.peak); p.peak = p.y; break; } }
  else if (p.vy < 0) { int r = (int)floorf(p.y); for (int c = c0; c <= c1; c++) if (solid(c, r)) { p.y = r + 1.0001f; p.vy = 0; break; } }
}
bool touchWall(int d) {
  float x = d > 0 ? p.x + p.w + 0.03f : p.x - 0.03f;
  int c = (int)floorf(x);
  for (int r = (int)floorf(p.y + 0.1f); r <= (int)floorf(p.y + p.h - 0.1f); r++) if (solid(c, r)) return true;
  return false;
}
bool los(float ax, float ay, float bx, float by) {
  float d = hypotf(bx - ax, by - ay); int n = (int)ceilf(d * 4);
  for (int i = 1; i < n; i++) { float t = (float)i / n; if (solid((int)floorf(ax + (bx - ax) * t), (int)floorf(ay + (by - ay) * t))) return false; }
  return true;
}

void levelDone() {
  int got = 0; for (int i = 0; i < nGold; i++) if (golds[i].got) got++;
  uint32_t secs = (millis() - levelStartMs) / 1000;
  score += 500 + (secs < 120 ? (120 - secs) * 5 : 0);
  state = 3; clearT = 0;
}

void step() {
  tick++;
  if (p.buf > 0) p.buf--;
  if (p.down > 0) { p.down--; p.vx *= p.ground ? 0.9f : 0.99f; p.buf = 0; }
  else {
    float dir = tiltAmt;
    float acc = p.ground ? ACC_G : ACC_A;
    if (dir != 0) { p.vx += dir * acc; p.face = dir > 0 ? 1 : -1; } else if (p.ground) p.vx *= 0.8f;
    float mv = MAXV * max(0.45f, fabsf(dir));
    if (p.vx > mv) p.vx = max(mv, p.vx * 0.9f);
    if (p.vx < -mv) p.vx = min(-mv, p.vx * 0.9f);
    p.wall = 0;
    if (!p.ground) { if (touchWall(1)) p.wall = 1; else if (touchWall(-1)) p.wall = -1; }
    if (p.ground) p.coyote = 6; else if (p.coyote > 0) p.coyote--;
    bool towardWall = (p.wall == 1 && dir > 0.1f) || (p.wall == -1 && dir < -0.1f);
    if (p.buf > 0) {
      if (p.coyote > 0) { p.vy = -JUMP; p.coyote = 0; p.buf = 0; p.ground = false; p.hold = HOLD; }
      else if (p.wall) { p.vy = -WJY; p.vx = -p.wall * (towardWall ? WJX * 0.75f : WJX * 1.5f); p.face = -p.wall; p.buf = 0; p.hold = HOLD * 6 / 10; }
    }
    if (p.hold > 0) { if (jumpHeld || p.hold > HOLD - 4) { p.vy -= THRUST; p.hold--; } else { p.hold = 0; if (p.vy < 0) p.vy *= 0.55f; } }
    if (towardWall && p.vy > SLIDE) p.vy = SLIDE;
    if (p.wall && p.vy <= SLIDE + 0.001f && p.vy > 0) p.peak = max(p.peak, p.y - 2);
    if (p.ground) p.peak = p.y;
    if (p.ground && fabsf(p.vx) > 0.13f && frand() < 0.003f) { ouch(1, 40, TRIP[esp_random() % 6]); p.vx *= 1.25f; p.vy = -0.08f; }
  }
  p.vy += G; if (p.vy > MAXF) p.vy = MAXF;
  moveX(); moveY();
  if (p.ground) p.run += fabsf(p.vx) * 2.2f;
  float pcx = p.x + p.w / 2, pcy = p.y + p.h / 2;
  int cx0 = (int)floorf(p.x), cx1 = (int)floorf(p.x + p.w - 0.001f), cy0 = (int)floorf(p.y), cy1 = (int)floorf(p.y + p.h - 0.001f);
  for (int y = cy0; y <= cy1; y++) for (int x = cx0; x <= cx1; x++) {
    char t = tile(x, y);
    if (t == '^' && p.down <= 0) { p.vy = -0.3f; p.vx = -p.face * 0.08f; ouch(3, 35, "SAT ON A SPIKE. FINE"); }
    if (t == 'S' && !switchOn) { switchOn = true; grid[y][x] = 's'; setBanner("DOOR IS OPEN"); for (int i = 0; i < 12; i++) addPart(x + 0.5f, y + 0.5f, (frand() - 0.5f) * 0.2f, (frand() - 0.5f) * 0.2f, 30, C_BLUE); }
    if (t == 'D' && switchOn && shoe.out && tick % 90 == 0) setBanner("NOT LEAVING WITHOUT A SHOE");
    if (t == 'D' && switchOn && !shoe.out) { levelDone(); return; }
  }
  for (int i = 0; i < nGold; i++) {
    Gold &g = golds[i];
    if (!g.got && fabsf(g.x - pcx) < 0.6f && fabsf(g.y - pcy) < 0.7f) {
      g.got = true; goldTotal++; score += 100;
      for (int k = 0; k < 6; k++) addPart(g.x, g.y, (frand() - 0.5f) * 0.15f, (frand() - 0.5f) * 0.15f, 20, C_GOLD);
    }
  }
  if (shoe.out) {
    if (!shoe.rest) {
      shoe.vy += G; if (shoe.vy > MAXF) shoe.vy = MAXF;
      float nx = shoe.x + shoe.vx;
      if (solid((int)floorf(nx), (int)floorf(shoe.y))) shoe.vx *= -0.5f; else shoe.x = nx;
      float ny = shoe.y + shoe.vy;
      if (solid((int)floorf(shoe.x), (int)floorf(ny + 0.15f))) { shoe.vy = 0; shoe.vx *= 0.6f; if (fabsf(shoe.vx) < 0.01f) shoe.rest = true; }
      else if (solid((int)floorf(shoe.x), (int)floorf(ny - 0.15f))) shoe.vy = 0;
      else shoe.y = ny;
      shoe.spin += shoe.vx * 3;
    }
    if (shoe.y > ROWS) { shoe = { true, false, pcx, 1.5f, 0, 0, 0 }; }
    if (fabsf(shoe.x - pcx) < 0.6f && fabsf(shoe.y - pcy) < 0.8f) { shoe.out = false; setBanner("SHOE BACK ON"); }
  }
  for (int i = 0; i < nTur; i++) {
    Turret &t = turrets[i];
    t.ang = t.base + sinf(tick * 0.018f + t.ph) * 1.25f;
    float dx = pcx - t.x, dy = pcy - t.y, d = hypotf(dx, dy);
    float a = atan2f(dy, dx) - t.ang;
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    t.lit = d < 9 && fabsf(a) < 0.33f && los(t.x, t.y, pcx, pcy);
    if (t.lit) { t.see++; t.base += a * 0.04f; } else t.see = max(0, t.see - 1);
    if (t.cd > 0) t.cd--;
    if (t.see > 25 && t.cd <= 0) {
      t.cd = 55;
      for (int k = 0; k < NBUL; k++) if (!bullets[k].live) { bullets[k] = { true, t.x, t.y, dx / d * 0.17f, dy / d * 0.17f, 200 }; break; }
    }
  }
  for (int i = 0; i < NBUL; i++) {
    Bullet &b = bullets[i];
    if (!b.live) continue;
    b.x += b.vx; b.y += b.vy; b.life--;
    if (solid((int)floorf(b.x), (int)floorf(b.y))) { b.live = false; for (int k = 0; k < 4; k++) addPart(b.x, b.y, (frand() - 0.5f) * 0.1f, (frand() - 0.5f) * 0.1f, 12, C_RED); continue; }
    if (b.x > p.x && b.x < p.x + p.w && b.y > p.y && b.y < p.y + p.h) {
      b.live = false;
      if (p.down <= 0) { p.vx = (b.vx > 0 ? 1 : -1) * 0.2f; p.vy = -0.22f; ouch(4, 45, SHOT[esp_random() % 3]); }
      continue;
    }
    if (b.life <= 0) b.live = false;
  }
  for (int i = 0; i < NPART; i++) if (parts[i].live) { Part &q = parts[i]; q.x += q.vx; q.y += q.vy; q.vy += 0.008f; if (--q.life <= 0) q.live = false; }
  if (bubbleT > 0) { bubbleT--; bubY -= 0.01f; }
  if (bannerT > 0) bannerT--;
  if (p.y > ROWS + 2) loadLevel(lvl);
}

// ---------- drawing ----------
int sxOf(float v) { return (int)lroundf((v - camX) * TS); }
int syOf(float v) { return GY + (int)lroundf((v - camY) * TS); }

void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}

void drawNinja() {
  int X = sxOf(p.x + p.w / 2), Y = syOf(p.y + p.h);
  int f = p.face;
  if (p.down > 0) {
    // flat on his back, legs kicking
    int bx = X - 6, by = Y - 2;
    cv->drawLine(bx, by, bx + 10, by, C_INK); cv->drawLine(bx, by - 1, bx + 10, by - 1, C_INK);
    cv->fillCircle(bx - 2, by - 1, 3, C_INK);
    cv->drawFastHLine(bx - 5, by - 2, 6, C_BLUE);
    int k = (tick / 4) % 2 ? 3 : 0;
    cv->drawLine(bx + 10, by, bx + 14, by - 4 - k, C_INK);
    cv->fillCircle(bx + 14, by - 5 - k, 2, C_BLUE);
    if (!shoe.out) cv->fillCircle(bx + 12, by - 2 + k, 2, C_BLUE);
    cv->fillRect(bx + 4, by - 2, 3, 2, C_BLUE);
    return;
  }
  bool air = !p.ground;
  float leg = (p.ground && fabsf(p.vx) > 0.02f) ? sinf(p.run) * 0.5f : 0;
  int hipY = Y - 5, shY = Y - 9;
  int l1 = (int)(sinf(leg) * 4), l2 = (int)(sinf(-leg) * 4);
  cv->drawLine(X, hipY, X + l1, Y, C_INK);
  cv->drawLine(X, hipY, X + l2, Y, C_INK);
  cv->drawLine(X, hipY, X, shY, C_INK); cv->drawLine(X + f, hipY, X + f, shY, C_INK);
  if (air) { cv->drawLine(X, shY, X - 3 * f, shY - 3, C_INK); cv->drawLine(X, shY, X + 4 * f, shY, C_INK); }
  else { cv->drawLine(X, shY, X + l2, shY + 3, C_INK); cv->drawLine(X, shY, X + l1, shY + 3, C_INK); }
  // oversized shoes
  cv->fillRoundRect(X + l1 + (f > 0 ? -1 : -3), Y - 1, 5, 2, 1, C_BLUE);
  if (!shoe.out) cv->fillRoundRect(X + l2 + (f > 0 ? -1 : -3), Y - 1, 5, 2, 1, C_BLUE);
  cv->fillRect(X - 2, hipY - 1, 5, 2, C_BLUE);   // the blue belt
  cv->drawLine(X - f, hipY, X - 4 * f, hipY + 1 + (tick / 6) % 2, C_BLUE);
  cv->fillCircle(X, shY - 3, 3, C_INK);
  cv->drawFastHLine(X - 3, shY - 4, 7, C_BLUE);   // headband
  cv->drawLine(X - 3 * f, shY - 4, X - 6 * f, shY - 5 + (tick / 5) % 2, C_BLUE);
  cv->drawPixel(X + f, shY - 3, 0xFFFF);
}

void drawWorld() {
  camera(false);
  cv->fillScreen(C_BG2);
  int x0 = max(0, (int)floorf(camX) - 1), x1 = min(COLS - 1, (int)ceilf(camX + (float)SW / TS) + 1);
  int y0 = max(0, (int)floorf(camY) - 1), y1 = min(ROWS - 1, (int)ceilf(camY + (float)VIEW_H / TS) + 1);
  cv->fillRect(sxOf(0), syOf(0), COLS * TS, ROWS * TS, C_BG);
  // turret light cones under everything
  for (int i = 0; i < nTur; i++) {
    Turret &t = turrets[i];
    int X = sxOf(t.x), Y = syOf(t.y);
    if (X < -120 || X > SW + 120 || Y < -120 || Y > SH + 120) continue;
    int px0 = 0, py0 = 0;
    for (int k = 0; k <= 8; k++) {
      float a = t.ang - 0.33f + 0.66f * k / 8;
      float d = 0;
      while (d < 9 && !solid((int)floorf(t.x + cosf(a) * d), (int)floorf(t.y + sinf(a) * d))) d += 0.25f;
      int ex = X + (int)(cosf(a) * d * TS), ey = Y + (int)(sinf(a) * d * TS);
      if (k > 0) cv->fillTriangle(X, Y, px0, py0, ex, ey, t.lit ? C_CONE2 : C_CONE);
      px0 = ex; py0 = ey;
    }
  }
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      char t = grid[y][x];
      int X = sxOf(x), Y = syOf(y);
      if (t == '#') {
        cv->fillRect(X, Y, TS, TS, C_WALL);
        if (!solid(x, y - 1)) cv->fillRect(X, Y, TS, 2, C_BLUE);
      } else if (t == '^') {
        for (int i = 0; i < 3; i++) cv->fillTriangle(X + i * 4, Y + TS - 1, X + i * 4 + 2, Y + 5, X + i * 4 + 4, Y + TS - 1, C_SPIKE);
      } else if (t == 'S' || t == 's') {
        cv->fillRect(X + 3, Y + 7, 6, 5, t == 's' ? C_BLUE : C_LBLUE);
        cv->drawRect(X + 3, Y + 7, 6, 5, C_BLUE2);
      } else if (t == 'D') {
        cv->fillRect(X + 1, Y - 2, TS - 2, TS + 2, switchOn ? C_BLUE : C_DOOR);
        cv->fillRect(X + 3, Y + 1, TS - 6, TS - 2, switchOn ? hex(0xD8E8FC) : C_SOFT);
      }
    }
  for (int i = 0; i < nTur; i++) {
    Turret &t = turrets[i];
    int X = sxOf(t.x), Y = syOf(t.y);
    cv->fillCircle(X, Y, 4, C_WALL);
    cv->drawLine(X, Y, X + (int)(cosf(t.ang) * 6), Y + (int)(sinf(t.ang) * 6), t.lit ? C_RED : C_BLUE);
    cv->fillCircle(X, Y, 1, t.lit ? C_RED : C_LBLUE);
  }
  for (int i = 0; i < nGold; i++) if (!golds[i].got) {
    int X = sxOf(golds[i].x), Y = syOf(golds[i].y) + (int)(sinf(tick * 0.08f + golds[i].x) * 1.5f);
    int rw = 1 + (int)(fabsf(cosf(tick * 0.05f + golds[i].x)) * 2.5f);
    cv->fillEllipse(X, Y, rw, 3, C_GOLD);
    cv->drawEllipse(X, Y, rw, 3, C_GOLD2);
  }
  if (shoe.out) {
    int X = sxOf(shoe.x), Y = syOf(shoe.y);
    cv->fillRoundRect(X - 3, Y - 1, 7, 3, 1, C_BLUE);
    cv->drawRoundRect(X - 3, Y - 1, 7, 3, 1, C_INK);
    if (shoe.rest && (tick / 20) % 2) { cv->setTextSize(1); cv->setTextColor(C_BLUE2); cv->setCursor(X - 2, Y - 12); cv->print("!"); }
  }
  for (int i = 0; i < NBUL; i++) if (bullets[i].live) cv->fillCircle(sxOf(bullets[i].x), syOf(bullets[i].y), 1, C_RED);
  drawNinja();
  for (int i = 0; i < NPART; i++) if (parts[i].live) cv->fillRect(sxOf(parts[i].x) - 1, syOf(parts[i].y) - 1, 2, 2, parts[i].c);
  if (bubbleT > 0) {
    int X = sxOf(bubX), Y = syOf(bubY);
    cv->setTextSize(1);
    cv->setTextColor(0xFFFF); cv->setCursor(X - 14, Y - 1); cv->print("OUCH!"); cv->setCursor(X - 16, Y - 1); cv->print("OUCH!");
    cv->setTextColor(C_BLUE2); cv->setCursor(X - 15, Y - 2); cv->print("OUCH!");
  }
  // HUD
  cv->fillRect(0, 0, SW, GY, 0xFFFF);
  cv->drawFastHLine(0, GY - 1, SW, C_BLUE);
  char b[32];
  int got = 0; for (int i = 0; i < nGold; i++) if (golds[i].got) got++;
  cv->setTextSize(1); cv->setTextColor(C_BLUE2); cv->setCursor(2, 3);
  snprintf(b, sizeof(b), "LV%d", lvl + 1); cv->print(b);
  cv->setTextColor(C_INK); cv->setCursor(28, 3);
  snprintf(b, sizeof(b), "G%d/%d", got, nGold); cv->print(b);
  cv->setCursor(70, 3);
  snprintf(b, sizeof(b), "OUCH %d", ouches); cv->print(b);
  cv->setTextColor(shoe.out ? C_RED : C_BLUE2); cv->setCursor(SW - 30, 3); cv->print(shoe.out ? "SHOE!" : "SHOES");
  if (bannerT > 0) {
    int w = strlen(banner) * 6 + 8;
    cv->fillRoundRect((SW - w) / 2, GY + 4, w, 13, 4, C_BLUE);
    textC(banner, GY + 7, 1, 0xFFFF);
  }
  if (!hasImu) {
    cv->drawFastVLine(SW / 4, SH - 30, 30, C_SOFT);
    cv->drawFastVLine(SW * 3 / 4, SH - 30, 30, C_SOFT);
    textC("<            JUMP            >", SH - 18, 1, C_SOFT);
  }
}

Btn bMenu = { 112, 4, 56, 22 };
Btn bAxis = { 6, 236, 76, 26 };
Btn bFlip = { 90, 236, 76, 26 };
Btn bStart = { 6, 268, 160, 30 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s, bool hot = false) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 5, hot ? C_BLUE : 0xFFFF);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 5, C_BLUE);
  int w = strlen(s) * 6;
  cv->setTextSize(1); cv->setTextColor(hot ? 0xFFFF : C_INK);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}

void drawTitle() {
  tick++;
  cv->fillScreen(C_BG2);
  for (int x = 0; x < SW; x += TS) { cv->fillRect(x, SH - TS, TS, TS, C_WALL); cv->fillRect(x, SH - TS, TS, 2, C_BLUE); }
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("BLUE", 40, 5, C_BLUE);
  textC("BELT", 84, 5, C_INK);
  textC("MICRO", 128, 2, C_BLUE2);
  // a ninja doing a faceplant loop
  int X = SW / 2, Y = 178;
  bool down = (tick / 50) % 2;
  if (down) {
    cv->drawLine(X - 8, Y, X + 6, Y, C_INK); cv->fillCircle(X - 10, Y - 1, 3, C_INK); cv->drawFastHLine(X - 13, Y - 2, 6, C_BLUE);
    cv->fillRoundRect(X + 6, Y - 4, 5, 2, 1, C_BLUE); cv->fillRect(X - 2, Y - 2, 3, 2, C_BLUE);
    textC("OUCH!", Y - 18, 1, C_BLUE2);
  } else {
    cv->drawLine(X, Y - 5, X - 3, Y, C_INK); cv->drawLine(X, Y - 5, X + 3, Y, C_INK);
    cv->drawLine(X, Y - 5, X, Y - 9, C_INK); cv->fillCircle(X, Y - 12, 3, C_INK); cv->drawFastHLine(X - 3, Y - 13, 7, C_BLUE);
    cv->fillRect(X - 2, Y - 6, 5, 2, C_BLUE);
    cv->fillRoundRect(X - 5, Y - 1, 5, 2, 1, C_BLUE); cv->fillRoundRect(X + 2, Y - 1, 5, 2, 1, C_BLUE);
  }
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 194, 1, C_INK);
  if (hasImu) {
    textC("TILT TO RUN, HOLD TO JUMP", 210, 1, C_SOFT);
    textC("HOLD FLAT, THEN START", 222, 1, C_SOFT);
    drawBtn(bAxis, tiltAxis == 0 ? "AXIS A" : "AXIS B");
    drawBtn(bFlip, tiltFlip ? "TILT FLIPPED" : "TILT NORMAL");
    // live tilt meter so the axis and flip choice can be checked before playing
    float t = constrain(tiltValue() / 0.35f, -1.0f, 1.0f);
    cv->drawRect(30, 302, 112, 8, C_SOFT);
    cv->fillRect(85 + (int)(t * 52), 303, 4, 6, C_BLUE);
  } else {
    textC("EDGES TO RUN, MIDDLE JUMPS", 216, 1, C_SOFT);
  }
  drawBtn(bStart, "START", (millis() / 500) % 2);
}

void drawClear() {
  drawWorld();
  cv->fillRoundRect(14, 90, SW - 28, 110, 10, 0xFFFF);
  cv->drawRoundRect(14, 90, SW - 28, 110, 10, C_BLUE);
  textC("LEVEL CLEAR", 102, 2, C_BLUE);
  textC(LEVELS[lvl].name, 126, 1, C_INK);
  char b[32];
  snprintf(b, sizeof(b), "SCORE %lu", (unsigned long)score);
  textC(b, 146, 1, C_INK);
  snprintf(b, sizeof(b), "OUCHES %d, STILL ALIVE", ouches);
  textC(b, 162, 1, C_SOFT);
  if (clearT > 40 && (millis() / 500) % 2) textC(lvl + 1 < NLEVELS ? "TAP FOR NEXT LEVEL" : "TAP TO FINISH", 182, 1, C_INK);
}

void drawResults() {
  cv->fillScreen(C_BG2);
  cv->fillRoundRect(10, 34, SW - 20, 240, 10, 0xFFFF);
  cv->drawRoundRect(10, 34, SW - 20, 240, 10, C_BLUE);
  textC("ALL CLEAR", 46, 2, C_BLUE);
  char b[32];
  snprintf(b, sizeof(b), "%lu", (unsigned long)score);
  textC(b, 72, 2, C_INK);
  snprintf(b, sizeof(b), "%d OUCHES. NEVER DIED", ouches);
  textC(b, 94, 1, C_SOFT);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 108, 1, C_BLUE2);
  textC("HIGH SCORES", 126, 1, C_SOFT);
  cv->drawFastHLine(24, 137, SW - 48, C_SOFT);
  for (int i = 0; i < scores.count; i++) {
    cv->setTextSize(1);
    cv->setTextColor(i == newRank ? C_BLUE2 : C_INK);
    cv->setCursor(22, 144 + i * 16);
    cv->print(scores.list[i].tag);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    cv->setCursor(SW - 22 - strlen(b) * 6, 144 + i * 16);
    cv->print(b);
  }
  if (scores.count == 0) textC("NONE YET", 148, 1, C_SOFT);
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

// tilt runs, any touch jumps; without a tilt sensor the screen edges run and the middle jumps
void readControls() {
  jumpHeld = false;
  float t = 0;
  if (hasImu) {
    float v = tiltValue();
    if (fabsf(v) > 0.07f) t = constrain((v - (v > 0 ? 0.07f : -0.07f)) / 0.25f, -1.0f, 1.0f);
    jumpHeld = touchDown;
  } else {
    for (int i = 0; i < nTouch; i++) {
      if (tX[i] < SW / 4) t = -1;
      else if (tX[i] > SW * 3 / 4) t = 1;
      else jumpHeld = true;
    }
  }
  tiltAmt = t;
}

void newRun() { score = 0; ouches = 0; goldTotal = 0; loadLevel(0); }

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
  prefs.begin("bluebelt", false);
  scores.begin(prefs);
  tiltAxis = prefs.getUChar("axis", 0);
  tiltFlip = prefs.getUChar("flip", 0);
  for (int i = 0; i < 10; i++) { imuRead(); delay(5); }
  tiltZero = tiltRaw();
  newRun();
}

bool wasDown = false;
uint32_t lastFrame = 0;
float stepAcc = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 16) { delay(1); return; }
  float dtMs = min(100.0f, (float)(now - lastFrame));
  lastFrame = now;
  touchRead();
  imuRead();
  deckPoll();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;

  if (state == 0) {
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      else if (hasImu && inBtn(bAxis, touchX, touchY)) { tiltAxis = 1 - tiltAxis; prefs.putUChar("axis", tiltAxis); tiltZero = tiltRaw(); }
      else if (hasImu && inBtn(bFlip, touchX, touchY)) { tiltFlip = 1 - tiltFlip; prefs.putUChar("flip", tiltFlip); }
      else if (inBtn(bStart, touchX, touchY)) { newRun(); tiltZero = tiltRaw(); state = 1; stepAcc = 0; }
    }
    drawTitle();
  } else if (state == 1) {
    readControls();
    bool jumpTap = hasImu ? tap : (jumpHeld && tap);
    if (jumpTap) p.buf = 8;
    stepAcc += dtMs;
    while (stepAcc >= 16.667f && state == 1) { step(); stepAcc -= 16.667f; }
    if (state == 1) drawWorld(); else drawClear();
  } else if (state == 3) {
    clearT++;
    if (tap && clearT > 40) {
      if (lvl + 1 < NLEVELS) { loadLevel(lvl + 1); state = 1; stepAcc = 0; }
      else { state = 2; overT = 0; newRank = scores.add(score); }
    }
    drawClear();
  } else {
    overT++;
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      else if (overT > 40) state = 0;
    }
    drawResults();
  }
  cv->flush();
}
