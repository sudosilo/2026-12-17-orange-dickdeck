// Dick Deck side of the Arduboy stand-in: screen, touch controls, the menu link and scores.
//
// Held sideways. The 128 by 64 game screen is drawn two times larger on the left
// (256 by 128), the button column is on the right.
// ORANGE PHONE EDIT: the deck's tilt flies the plane. However the deck is held when a mission starts counts as level.
// With tilt on, FIRE or a finger anywhere on the picture shoots and ROLL dodges, so one thumb off to the side is enough.
// The TILT button on the title switches between TILT, FLIPPED and DRAG.
// DRAG is the touch way: drag anywhere on the game to fly (the plane moves the way you drag from
// where your finger landed, and fires slowly while you fly). FIRE fires fast, ROLL dodges.
// Title: tap the game to start, HARDER and EASIER pick the level, MENU goes back to the deck menu.
// Other screens: tap anywhere to go on. Hold BOOT for three seconds to go back to the menu.

#include <Arduino_GFX_Library.h>
#include "font/glcdfont.h"
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "deck_scores.h"
#include "Arduboy2.h"
#include "DeckEEPROM.h"

#define PW 172
#define PH 320
#define LW 320   // landscape
#define LH 172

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

// game picture on the landscape screen
#define GX 0
#define GY 22
#define GW 256
#define GH 128
#define COL_X 256

uint8_t arduboyScreen[HEIGHT][WIDTH];
bool Arduboy2Audio::on_ = true;
DeckEEPROMClass EEPROM;

static Arduino_DataBus *bus = nullptr;
static Arduino_GFX *panel = nullptr;
static Arduino_Canvas *cv = nullptr;
static uint16_t *gbuf = nullptr;   // game picture in panel order: 128 wide, 256 tall
static Preferences scorePrefs;
static DeckScores deckScores;
static bool onDeck = false;

static inline uint16_t hex(uint32_t c) {
  uint8_t r = c >> 16, g = (c >> 8) & 0xFF, b = c & 0xFF;
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
#define C_SKY hex(0xEAF2FB)
#define C_PAGE hex(0xFFF8F0)
#define C_INK hex(0x1E2A3A)
#define C_SOFT hex(0x6B6F75)
#define C_BLUE hex(0x2A62B0)
#define C_RED hex(0xC8362B)
#define C_LINE hex(0xD6E6F7)

static void jd9853Init() {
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

// ---------- touch: up to two fingers, in landscape coordinates ----------
struct Touch { bool down; int x, y; };
static Touch tp[2];
static volatile bool touchIrq = false;
static uint32_t lastTouchMs = 0, lastTouchPoll = 0;
static void IRAM_ATTR onTouchIrq() { touchIrq = true; }

static void touchInit() {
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

static void toLandscape(const uint8_t *d, Touch &t) {
  int rx = ((d[0] & 0x0F) << 8) | d[1];
  int ry = ((d[2] & 0x0F) << 8) | d[3];
  int px = constrain(PW - 1 - rx, 0, PW - 1);
  int py = constrain(ry, 0, PH - 1);
  t.x = py;
  t.y = PW - 1 - px;
  t.down = true;
}

static void touchRead() {
  uint32_t now = millis();
  if (touchIrq || digitalRead(PIN_TP_INT) == LOW || now - lastTouchPoll > 30) {
    touchIrq = false;
    lastTouchPoll = now;
    Wire.beginTransmission(TOUCH_ADDR);
    Wire.write(0x01);
    if (Wire.endTransmission() == 0 && Wire.requestFrom((uint16_t)TOUCH_ADDR, (size_t)14, true) == 14) {
      uint8_t d[14];
      for (int i = 0; i < 14; i++) d[i] = Wire.read();
      uint8_t n = d[1];
      if (n >= 1 && n <= 5) {
        toLandscape(d + 2, tp[0]);
        if (n >= 2) toLandscape(d + 8, tp[1]); else tp[1].down = false;
        lastTouchMs = now;
      } else if (n == 0) {
        tp[0].down = tp[1].down = false;
      }
    }
  }
  if (now - lastTouchMs > 120) tp[0].down = tp[1].down = false;
}

// ---------- IMU ----------
static bool hasImu = false;
static uint8_t imuAddr = 0x6B;
static void imuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(imuAddr);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}
static uint8_t imuReadReg(uint8_t addr, uint8_t reg, bool &ok) {
  ok = false;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom((uint16_t)addr, (size_t)1, true) != 1) return 0;
  ok = true;
  return Wire.read();
}
static void imuInit() {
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
static float accX = 0, accY = 0;
static void imuRead() {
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

// ---------- tilt flying ----------
enum { FLY_TILT, FLY_FLIPPED, FLY_DRAG, NFLY };
static uint8_t flyMode = FLY_TILT;
static const char *const FLY_NAME[NFLY] = { "TILT", "FLIP", "DRAG" };
static bool tilting() { return hasImu && flyMode != FLY_DRAG; }
static float levelX = 0, levelY = 0, owedX = 0, owedY = 0;
static void tiltLevel() { levelX = accX; levelY = accY; owedX = owedY = 0; }
// a little lean presses the direction now and then, a big lean holds it down, so the speed follows the lean
static int tiltStep(float t, float &owed) {
  const float dead = 0.045f, full = 0.26f;
  float a = fabsf(t);
  if (a < dead) { owed = 0; return 0; }
  owed += min(1.0f, 0.15f + 0.85f * (a - dead) / (full - dead));
  if (owed < 1) return 0;
  owed -= 1;
  return t > 0 ? 1 : -1;
}

// ---------- deck menu link ----------
static void toMenu() {
  cv->fillScreen(0xFFFF);
  cv->flush();
  delay(100);
  ESP.restart();
}
static uint32_t bootHeldSince = 0;
static void deckPoll() {
  if (!onDeck) return;
  if (digitalRead(PIN_BOOT) == LOW) {
    if (bootHeldSince == 0) bootHeldSince = millis();
    else if (millis() - bootHeldSince > 3000) toMenu();
  } else bootHeldSince = 0;
}

static const char LICENSE_1943[] =
  "Nineteen43 MIT License. Copyright (c) 2017 Simon Holmes. "
  "Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated "
  "documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation "
  "the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to "
  "permit persons to whom the Software is furnished to do so, subject to the following conditions: The above copyright "
  "notice and this permission notice shall be included in all copies or substantial portions of the Software. "
  "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO "
  "THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE "
  "AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, "
  "TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.";

void deckAddScore(uint32_t s) { deckScores.add(s); }

// ---------- side column and strips ----------
// game states from the game itself
extern uint8_t gameState;
#define MODE_TITLE 0
#define MODE_PLAY 1
#define MODE_OTHER 2
static int uiMode = -1;
static int modeNow() {
  if (gameState <= 1) return MODE_TITLE;      // intro
  if (gameState == 3) return MODE_PLAY;       // game loop
  return MODE_OTHER;
}

struct Btn { int x, y, w, h; };
static const Btn bHarder = { COL_X + 4, 3, 56, 38 };
static const Btn bEasier = { COL_X + 4, 45, 56, 38 };
static const Btn bFly = { COL_X + 4, 87, 56, 38 };
static const Btn bMenuT = { COL_X + 4, 129, 56, 38 };
static const Btn bFire = { COL_X + 4, 6, 56, 92 };
static const Btn bRoll = { COL_X + 4, 104, 56, 62 };
static const Btn bMenuO = { COL_X + 4, 126, 56, 38 };
static bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

static void textAt(const char *s, int cx, int y, uint8_t size, uint16_t col) {
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor(cx - (int)strlen(s) * 3 * size, y);
  cv->print(s);
}
static void drawBtn(const Btn &b, const char *s, uint16_t col) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 8, 0xFFFF);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 8, col);
  cv->drawRoundRect(b.x + 1, b.y + 1, b.w - 2, b.h - 2, 7, col);
  uint8_t sz = strlen(s) * 12 <= b.w - 6 ? 2 : 1;
  textAt(s, b.x + b.w / 2, b.y + (b.h - 8 * sz) / 2, sz, col);
}

static void drawUi(int mode) {
  cv->fillScreen(C_PAGE);
  cv->fillRect(GX, GY, GW, GH, C_SKY);
  cv->drawFastHLine(GX, GY - 1, GW, C_LINE);
  cv->drawFastHLine(GX, GY + GH, GW, C_LINE);
  cv->drawFastVLine(COL_X, 0, LH, C_LINE);
  char b[32];
  if (mode == MODE_TITLE) {
    textAt("1943 THE BATTLE OF MIDWAY  BY FILMOTE", GW / 2, 7, 1, C_INK);
    snprintf(b, sizeof(b), "TAP TO FLY    BEST %lu", (unsigned long)deckScores.best());
    textAt(b, GW / 2, GY + GH + 7, 1, C_BLUE);
    drawBtn(bHarder, "HARDER", C_INK);
    drawBtn(bEasier, "EASIER", C_INK);
    if (onDeck) drawBtn(bMenuT, "MENU", C_INK);
    if (hasImu) drawBtn(bFly, FLY_NAME[flyMode], C_BLUE);
  } else if (mode == MODE_PLAY) {
    textAt(tilting() ? "TILT TO FLY" : "DRAG TO FLY", GW / 2, 7, 1, C_SOFT);
    textAt("FIRE AND ROLL ON THE RIGHT", GW / 2, GY + GH + 7, 1, C_SOFT);
    drawBtn(bFire, "FIRE", C_RED);
    drawBtn(bRoll, "ROLL", C_BLUE);
  } else {
    textAt("TAP TO GO ON", GW / 2, GY + GH + 7, 1, C_BLUE);
    if (onDeck) drawBtn(bMenuO, "MENU", C_INK);
  }
}

// ---------- buttons from touch ----------
static bool wasDown[2] = { false, false };
static bool stale[2] = { false, false };   // a finger still down from the last screen does nothing
static int inputMode = -1;
static bool stickOn = false;
static int stickX = 0, stickY = 0;
static uint32_t inputFrame = 0;

static uint8_t readButtons() {
  touchRead();
  imuRead();
  deckPoll();
  inputFrame++;
  int mode = modeNow();
  if (mode != inputMode) {
    inputMode = mode;
    if (mode == MODE_PLAY) tiltLevel();
    for (int i = 0; i < 2; i++) stale[i] = tp[i].down;
  }
  uint8_t bits = 0;
  bool stickSeen = false;
  for (int i = 0; i < 2; i++) {
    Touch &t = tp[i];
    bool fresh = t.down && !wasDown[i];
    wasDown[i] = t.down;
    if (!t.down) { stale[i] = false; continue; }
    if (stale[i]) continue;
    if (t.x >= COL_X) {
      if (mode == MODE_TITLE) {
        if (inBtn(bHarder, t.x, t.y)) bits |= UP_BUTTON;
        else if (inBtn(bEasier, t.x, t.y)) bits |= DOWN_BUTTON;
        else if (hasImu && fresh && inBtn(bFly, t.x, t.y)) { flyMode = (flyMode + 1) % NFLY; scorePrefs.putUChar("fly", flyMode); uiMode = -1; }
        else if (onDeck && fresh && inBtn(bMenuT, t.x, t.y)) toMenu();
      } else if (mode == MODE_PLAY) {
        if (inBtn(bFire, t.x, t.y)) { if (inputFrame % 5 < 2) bits |= A_BUTTON; }
        else if (inBtn(bRoll, t.x, t.y)) bits |= B_BUTTON;
      } else {
        if (onDeck && fresh && inBtn(bMenuO, t.x, t.y)) toMenu();
        else if (!inBtn(bMenuO, t.x, t.y)) bits |= A_BUTTON;
      }
      continue;
    }
    if (mode != MODE_PLAY) { bits |= A_BUTTON; continue; }
    if (tilting()) { if (inputFrame % 5 < 2) bits |= A_BUTTON; continue; }
    // floating stick: drag away from where the finger landed
    stickSeen = true;
    if (!stickOn) { stickOn = true; stickX = t.x; stickY = t.y; }
    int dx = t.x - stickX, dy = t.y - stickY;
    const int dead = 7, reach = 36;
    if (dx > dead) bits |= RIGHT_BUTTON;
    if (dx < -dead) bits |= LEFT_BUTTON;
    if (dy > dead) bits |= DOWN_BUTTON;
    if (dy < -dead) bits |= UP_BUTTON;
    if (dx > reach) stickX = t.x - reach;
    if (dx < -reach) stickX = t.x + reach;
    if (dy > reach) stickY = t.y - reach;
    if (dy < -reach) stickY = t.y + reach;
    if (inputFrame % 12 < 2) bits |= A_BUTTON;
  }
  if (!stickSeen) stickOn = false;
  if (mode == MODE_PLAY && tilting()) {
    // held sideways: the screen's long way is the sensor's Y, and up on the picture is its X
    float k = flyMode == FLY_FLIPPED ? -1 : 1;
    int sx = tiltStep(k * (accY - levelY), owedX), sy = tiltStep(-k * (accX - levelX), owedY);
    if (sx) bits |= sx > 0 ? RIGHT_BUTTON : LEFT_BUTTON;
    if (sy) bits |= sy > 0 ? DOWN_BUTTON : UP_BUTTON;
  }
  return bits;
}

static uint32_t lastInput = 0;
void Arduboy2::pollButtons() {
  prevButtons = curButtons;
  curButtons = readButtons();
  lastInput = millis();
}
bool Arduboy2::pressed(uint8_t b) {
  // some screens wait in a loop on pressed(), so read the touch screen again here
  if (millis() - lastInput > 15) { curButtons = readButtons(); lastInput = millis(); }
  return (curButtons & b) == b;
}

bool Arduboy2::nextFrame() {
  uint32_t now = millis();
  if (now - lastFrame < frameMs) { delay(1); return false; }
  lastFrame = now;
  frameCount++;
  return true;
}

// ---------- screen ----------
void Arduboy2::boot() {
  Serial.begin(115200);
  Serial.println(LICENSE_1943);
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
  gbuf = (uint16_t *)malloc(GW * GH * sizeof(uint16_t));

  const esp_partition_t *fac = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
  const esp_partition_t *run = esp_ota_get_running_partition();
  if (fac && run && run != fac) {
    onDeck = true;
    if (esp_ota_get_boot_partition() != fac) esp_ota_set_boot_partition(fac);
  }
  touchInit();
  imuInit();
  scorePrefs.begin("nineteen43", false);
  flyMode = scorePrefs.getUChar("fly", FLY_TILT) % NFLY;
  deckScores.begin(scorePrefs);
  memset(arduboyScreen, 0, sizeof(arduboyScreen));
}

void Arduboy2::display() {
  deckPoll();
  int mode = modeNow();
  if (mode != uiMode) {
    uiMode = mode;
    drawUi(mode);
    cv->flush();
  }
  if (!gbuf) return;
  // landscape (lx, ly) sits at panel (171 - ly, lx); the game block starts at panel x 22
  // the game over screen is drawn white with black ink, so it keeps the light look the other way round
  bool flip = gameState == 5;
  const uint16_t on = flip ? C_SKY : C_INK, off = flip ? C_INK : C_SKY;
  for (int y = 0; y < HEIGHT; y++) {
    const uint8_t *row = arduboyScreen[y];
    int col = (GH - 1) - y * 2;   // panel column inside the block for the first of the two rows
    for (int x = 0; x < WIDTH; x++) {
      uint16_t c = row[x] ? on : off;
      uint16_t *p = gbuf + (x * 2) * GH + col;
      p[0] = c; p[-1] = c;
      p[GH] = c; p[GH - 1] = c;
    }
  }
  panel->draw16bitRGBBitmap(PW - GY - GH, GX, gbuf, GH, GW);
}

// ---------- text, the classic 5 by 7 Arduboy font ----------
void Arduboy2::drawChar(int16_t x, int16_t y, uint8_t ch) {
  for (int i = 0; i < 6; i++) {
    uint8_t line = i < 5 ? font[ch * 5 + i] : 0;
    for (int j = 0; j < 8; j++, line >>= 1) {
      bool on = line & 1;
      if (on) {
        if (textSize == 1) drawPixel(x + i, y + j, textColor);
        else fillRect(x + i * textSize, y + j * textSize, textSize, textSize, textColor);
      } else if (textBg != textColor) {
        if (textSize == 1) drawPixel(x + i, y + j, textBg);
        else fillRect(x + i * textSize, y + j * textSize, textSize, textSize, textBg);
      }
    }
  }
}

size_t Arduboy2::write(uint8_t ch) {
  if (ch == '\n') { curY += 8 * textSize; curX = 0; return 1; }
  if (ch == '\r') return 1;
  if (wrap && curX + 6 * textSize > WIDTH) { curY += 8 * textSize; curX = 0; }
  drawChar(curX, curY, ch);
  curX += 6 * textSize;
  return 1;
}
