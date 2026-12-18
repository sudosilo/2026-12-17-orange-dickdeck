// Pancakes Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Port of the browser game sudosilo/pancake-orange.
// Pancakes cook in griddle slots and darken as they go. Tap one once it turns golden to save it.
// Tapping a pale one or letting one burn adds a strike. The griddle grows every twenty seconds,
// the strike limit grows with it, and pancakes come faster. Score is pancakes saved.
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

#define C_BG hex(0xFFF6E8)
#define C_GRIDDLE hex(0x3A3A3F)
#define C_SLOT hex(0x55555C)
#define C_INK hex(0x2A1E14)
#define C_SOFT hex(0x8A7660)
#define C_ORANGE hex(0xF08A24)
#define C_RED hex(0xC7361F)
#define C_BUTTER hex(0xFFE08A)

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


// ---------- game, same numbers as the browser version ----------
#define START_GRID 3
#define MAX_GRID 6
#define START_MAX_BURNT 5
#define MIN_BURN 3000
#define MAX_BURN 8000
#define START_SPAWN 1800
#define EXPAND_MS 20000
#define READY_RATIO 0.4f
#define HUD 34

Cake cakes[MAX_GRID * MAX_GRID];
int gridN, maxBurnt, saved, burnt, flashIdx, flashT;
float spawnMs;
uint32_t lastSpawn, lastExpand, frameN;
uint8_t state = 0;   // 0 title, 1 cooking, 2 results
int overT = 0, newRank = -1;

float frand(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFF) / 65535.0f; }

uint16_t cakeColor(float r) {
  if (r < 0.4f) return hex(0xF2E4C9);
  if (r < 0.7f) return hex(0xE0B566);
  if (r < 1.0f) return hex(0xA8742F);
  return hex(0x3B2A1A);
}

void cellRect(int i, int &x, int &y, int &s) {
  int area = min(SW - 12, SH - HUD - 12);
  s = area / gridN;
  int ox = (SW - s * gridN) / 2, oy = HUD + 6 + (SH - HUD - 12 - s * gridN) / 2;
  x = ox + (i % gridN) * s;
  y = oy + (i / gridN) * s;
}

void newGame() {
  gridN = START_GRID; maxBurnt = START_MAX_BURNT; spawnMs = START_SPAWN;
  saved = 0; burnt = 0; flashT = 0; newRank = -1;
  for (int i = 0; i < MAX_GRID * MAX_GRID; i++) cakes[i].on = false;
  lastSpawn = lastExpand = millis();
}

void endGame() { state = 2; overT = 0; newRank = scores.add(saved); }

bool strike(int idx) {
  burnt++;
  flashIdx = idx; flashT = 12;
  if (burnt >= maxBurnt) { endGame(); return true; }
  return false;
}

void expand() {
  if (gridN >= MAX_GRID) { spawnMs *= 0.92f; return; }
  // keep the cakes where they sit in the old grid by remapping rows and columns
  Cake old[MAX_GRID * MAX_GRID];
  memcpy(old, cakes, sizeof(old));
  for (int i = 0; i < MAX_GRID * MAX_GRID; i++) cakes[i].on = false;
  for (int r = 0; r < gridN; r++) for (int c = 0; c < gridN; c++) cakes[r * (gridN + 1) + c] = old[r * gridN + c];
  gridN++;
  maxBurnt++;
  spawnMs *= 0.85f;
}

void update() {
  frameN++;
  uint32_t now = millis();
  if (flashT > 0) flashT--;
  if (now - lastSpawn >= spawnMs) {
    lastSpawn = now;
    int empty[MAX_GRID * MAX_GRID], n = 0;
    for (int i = 0; i < gridN * gridN; i++) if (!cakes[i].on) empty[n++] = i;
    if (n > 0) { int i = empty[esp_random() % n]; cakes[i] = { true, now, (uint32_t)frand(MIN_BURN, MAX_BURN) }; }
  }
  if (now - lastExpand >= EXPAND_MS) { lastExpand = now; expand(); }
  for (int i = 0; i < gridN * gridN; i++) {
    if (!cakes[i].on) continue;
    if (now - cakes[i].born >= cakes[i].burn) { cakes[i].on = false; if (strike(i)) return; }
  }
}

void tapAt(int tx, int ty) {
  for (int i = 0; i < gridN * gridN; i++) {
    int x, y, s; cellRect(i, x, y, s);
    if (tx >= x && tx < x + s && ty >= y && ty < y + s) {
      if (!cakes[i].on) return;
      float r = (millis() - cakes[i].born) / (float)cakes[i].burn;
      cakes[i].on = false;
      if (r < READY_RATIO) strike(i); else saved++;
      return;
    }
  }
}

// ---------- drawing ----------
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}

void drawCake(int cx, int cy, int r, uint16_t c) {
  cv->fillCircle(cx, cy + 2, r, hex(0x2A2A2E));
  cv->fillCircle(cx, cy, r, c);
  cv->drawCircle(cx, cy, r, hex(0x7A5A30));
  if (r > 8) cv->fillRoundRect(cx - r / 4, cy - r / 3, r / 2, r / 3, 2, C_BUTTER);
}

void drawGame() {
  cv->fillScreen(C_BG);
  char b[32];
  snprintf(b, sizeof(b), "%d", saved);
  cv->setTextSize(3);
  cv->setTextColor(C_INK);
  cv->setCursor(6, 6);
  cv->print(b);
  cv->setTextSize(1);
  cv->setTextColor(C_SOFT);
  cv->setCursor(6 + strlen(b) * 18 + 4, 16);
  cv->print("SAVED");
  snprintf(b, sizeof(b), "BURNT %d OF %d", burnt, maxBurnt);
  cv->setTextColor(burnt >= maxBurnt - 1 ? C_RED : C_INK);
  cv->setCursor(SW - strlen(b) * 6 - 6, 6);
  cv->print(b);
  snprintf(b, sizeof(b), "BOARD %d", gridN - START_GRID + 1);
  cv->setTextColor(C_SOFT);
  cv->setCursor(SW - strlen(b) * 6 - 6, 18);
  cv->print(b);
  int x0, y0, s; cellRect(0, x0, y0, s);
  cv->fillRoundRect(x0 - 5, y0 - 5, s * gridN + 10, s * gridN + 10, 8, C_GRIDDLE);
  uint32_t now = millis();
  for (int i = 0; i < gridN * gridN; i++) {
    int x, y; cellRect(i, x, y, s);
    uint16_t slot = (flashT > 0 && flashIdx == i && (flashT / 2) % 2) ? C_RED : C_SLOT;
    cv->fillRoundRect(x + 2, y + 2, s - 4, s - 4, 5, slot);
    if (cakes[i].on) {
      float r = (now - cakes[i].born) / (float)cakes[i].burn;
      drawCake(x + s / 2, y + s / 2, s / 2 - 5, cakeColor(r));
    }
  }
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

void drawTitle() {
  frameN++;
  cv->fillScreen(C_BG);
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("PAN", 50, 5, C_ORANGE);
  textC("CAKES", 94, 4, C_INK);
  float t = fmodf(frameN / 200.0f, 1.3f);
  drawCake(SW / 2, 170, 28, cakeColor(t));
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 214, 1, C_INK);
  if ((millis() / 500) % 2) textC("TAP TO COOK", 232, 1, C_INK);
  textC("TAP THEM GOLDEN", 260, 1, C_SOFT);
  textC("PALE OR BURNT IS A STRIKE", 274, 1, C_SOFT);
}

void drawResults() {
  drawGame();
  cv->fillRoundRect(10, 40, SW - 20, 236, 10, 0xFFFF);
  cv->drawRoundRect(10, 40, SW - 20, 236, 10, C_INK);
  textC("SHIFT OVER", 52, 2, C_ORANGE);
  char b[32];
  snprintf(b, sizeof(b), "%d SAVED", saved);
  textC(b, 80, 2, C_INK);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 104, 1, C_ORANGE);
  textC("HIGH SCORES", 124, 1, C_SOFT);
  cv->drawFastHLine(24, 135, SW - 48, C_SOFT);
  for (int i = 0; i < scores.count; i++) {
    cv->setTextSize(1);
    cv->setTextColor(i == newRank ? C_ORANGE : C_INK);
    cv->setCursor(22, 142 + i * 16);
    cv->print(scores.list[i].tag);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    cv->setCursor(SW - 22 - strlen(b) * 6, 142 + i * 16);
    cv->print(b);
  }
  if (scores.count == 0) textC("NONE YET", 146, 1, C_SOFT);
  if (overT > 40 && (millis() / 500) % 2) textC("TAP TO COOK AGAIN", 250, 1, C_INK);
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
  prefs.begin("pancakes", false);
  scores.begin(prefs);
  newGame();
}

bool wasDown = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(1); return; }
  lastFrame = now;
  touchRead();
  deckPoll();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;

  if (state == 0) {
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      newGame();
      state = 1;
    }
    drawTitle();
  } else if (state == 1) {
    if (tap) tapAt(touchX, touchY);
    if (state == 1) update();
    drawGame();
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
