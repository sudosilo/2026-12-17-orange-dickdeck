// Room Glow for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47), built for the big slot
// A color memory game where the room is part of the screen. The board runs its own Zigbee
// network as the coordinator, Zigbee color bulbs join it, and the game plays its color
// sequence on the bulbs. The player repeats the sequence on four giant color pads.
// SCREEN TOO shows the sequence on the board and the bulbs. ROOM ONLY hides it on the board,
// so the player has to watch the room, and scores double. FX OFF turns off the win and lose
// light cues and keeps the sequence colors only, with no fast flashing anywhere.
// The Zigbee stack keeps its network in the deck's nvs partition, so paired bulbs stay paired.
// Back to the Dick Deck menu: MENU on the title screen, RESET, or hold BOOT for three seconds.

#ifndef ZIGBEE_MODE_ZCZR
#error "Build with Zigbee mode set to ZCZR (coordinator/router)"
#endif

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "Zigbee.h"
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

#define ZB_ENDPOINT 5
#define PAIR_SECONDS 180
#define MAX_SEQ 64

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;
Preferences prefs;
DeckScores scores;
ZigbeeColorDimmerSwitch zbSwitch = ZigbeeColorDimmerSwitch(ZB_ENDPOINT);
bool radioOk = false;
bool onDeck = false;

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static inline uint16_t hex(uint32_t c) { return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF); }

#define C_BG hex(0xEAF4FF)
#define C_INK hex(0x14141E)
#define C_BLUE hex(0x1E6BFF)
#define C_SOFT hex(0x6A7890)
#define C_WHITE 0xFFFF

// the four game colors: screen color lit, screen color dark, bulb color
struct GameColor { uint32_t lit, dark; uint8_t r, g, b; };
const GameColor COLORS[4] = {
  { 0xFF3B3B, 0x7A2A2A, 255, 0, 0 },
  { 0x2BD46A, 0x22603A, 0, 255, 0 },
  { 0x2F7DFF, 0x22407A, 0, 0, 255 },
  { 0xFFD21F, 0x7A6A22, 255, 200, 0 },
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

// ---------- lights ----------
// Every bulb bound to the switch gets the same command. Commands only go out when the color
// changes, so the radio is never flooded.
int lightCount = 0;
uint32_t lastCountMs = 0;
uint32_t sentColor = 0xFFFFFFFF;
bool pairOpen = false;
uint32_t pairUntil = 0;

void refreshLightCount() {
  if (!radioOk) { lightCount = 0; return; }
  if (millis() - lastCountMs < 500) return;
  lastCountMs = millis();
  lightCount = zbSwitch.bound() ? (int)zbSwitch.getBoundDevices().size() : 0;
}

void roomColor(uint8_t r, uint8_t g, uint8_t b) {
  if (!radioOk || lightCount == 0) return;
  uint32_t c = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
  if (c == sentColor) return;
  sentColor = c;
  zbSwitch.setLightColor(r, g, b);
}
void roomWhite() { roomColor(255, 255, 255); }
void roomOn() {
  if (!radioOk || lightCount == 0) return;
  zbSwitch.lightOn();
  zbSwitch.setLightLevel(254);
  sentColor = 0xFFFFFFFF;
  roomWhite();
}

// ---------- buttons ----------
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

void textC(const char *s, int cx, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor(cx - w / 2, y);
  cv->print(s);
}

void drawBtn(const Btn &b, const char *s, uint16_t fill, uint16_t ink, uint8_t size) {
  cv->fillRoundRect(b.x + 3, b.y + 3, b.w, b.h, 10, C_INK);
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 10, fill);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 10, C_INK);
  cv->drawRoundRect(b.x + 1, b.y + 1, b.w - 2, b.h - 2, 9, C_INK);
  textC(s, b.x + b.w / 2, b.y + (b.h - 8 * size) / 2, size, ink);
}

// title
const Btn bPlay   = { 10, 96, 150, 70 };
const Btn bLights = { 10, 178, 150, 42 };
const Btn bMode   = { 10, 230, 150, 36 };
const Btn bFx     = { 10, 276, 72, 34 };
const Btn bMenu   = { 88, 276, 72, 34 };
// lights screen
const Btn bOpen   = { 10, 118, 150, 56 };
const Btn bTest   = { 10, 184, 150, 42 };
const Btn bForget = { 10, 236, 72, 36 };
const Btn bBack   = { 88, 236, 72, 36 };
// pads
#define HUD 40
Btn padRect(int i) {
  int w = (SW - 18) / 2, h = (SH - HUD - 14) / 2;
  return { 6 + (i % 2) * (w + 6), HUD + 4 + (i / 2) * (h + 6), w, h };
}

// ---------- game ----------
enum State : uint8_t { S_TITLE, S_LIGHTS, S_SHOW, S_INPUT, S_CLEAR, S_LOSE, S_RESULT };
State state = S_TITLE;
uint8_t seq[MAX_SEQ];
int seqLen = 0, step = 0, rounds = 0, newRank = -1;
bool roomOnly = false, fxOn = true;
int litPad = -1;
uint32_t phaseAt = 0, padLitAt = 0;
bool phaseOn = false;
int testStep = -1;
uint32_t testAt = 0;
int loseStep = 0;

bool canRoomOnly() { return lightCount > 0; }
bool usingRoomOnly() { return roomOnly && canRoomOnly(); }

uint32_t onMs() { return max(380, 760 - rounds * 24); }
#define GAP_MS 260

void savePrefs() { prefs.putBool("room", roomOnly); prefs.putBool("fx", fxOn); }

void startShow() {
  state = S_SHOW;
  step = 0;
  phaseOn = false;
  phaseAt = millis() + 600;
  litPad = -1;
  roomWhite();
}

void newGame() {
  seqLen = 0;
  rounds = 0;
  newRank = -1;
  seq[seqLen++] = esp_random() % 4;
  roomOn();
  startShow();
}

void finishGame() {
  uint32_t pts = (uint32_t)rounds * (usingRoomOnly() ? 2 : 1);
  newRank = scores.add(pts);
  state = S_RESULT;
  phaseAt = millis();
  roomWhite();
}

void updateShow() {
  uint32_t now = millis();
  if (now < phaseAt) return;
  if (!phaseOn) {
    if (step >= seqLen) {
      state = S_INPUT;
      step = 0;
      litPad = -1;
      roomWhite();
      return;
    }
    const GameColor &c = COLORS[seq[step]];
    litPad = seq[step];
    roomColor(c.r, c.g, c.b);
    phaseOn = true;
    phaseAt = now + onMs();
  } else {
    litPad = -1;
    roomWhite();
    phaseOn = false;
    step++;
    phaseAt = now + GAP_MS;
  }
}

void padTap(int i) {
  const GameColor &c = COLORS[i];
  litPad = i;
  padLitAt = millis();
  roomColor(c.r, c.g, c.b);
  if (seq[step] != i) {
    state = S_LOSE;
    loseStep = 0;
    phaseAt = millis() + 300;
    return;
  }
  step++;
  if (step >= seqLen) {
    rounds++;
    state = S_CLEAR;
    phaseAt = millis() + 350;
    loseStep = 0;
  }
}

void updateInputLight() {
  if (litPad >= 0 && millis() - padLitAt > 280) {
    litPad = -1;
    roomWhite();
  }
}

// round clear: a soft purple glow, then the next round
void updateClear() {
  uint32_t now = millis();
  if (now < phaseAt) return;
  if (loseStep == 0) {
    litPad = -1;
    if (fxOn) roomColor(170, 60, 255); else roomWhite();
    loseStep = 1;
    phaseAt = now + 700;
  } else {
    if (seqLen < MAX_SEQ) seq[seqLen++] = esp_random() % 4;
    startShow();
  }
}

// lose: the room fades red twice at a slow pace, then the scores
void updateLose() {
  uint32_t now = millis();
  if (now < phaseAt) return;
  litPad = -1;
  if (!fxOn) { finishGame(); return; }
  if (loseStep < 4) {
    if (loseStep % 2 == 0) roomColor(255, 0, 0); else roomWhite();
    loseStep++;
    phaseAt = now + 650;
  } else {
    finishGame();
  }
}

// lights screen test: walks the four colors once
void updateTest() {
  if (testStep < 0) return;
  uint32_t now = millis();
  if (now < testAt) return;
  if (testStep < 4) {
    const GameColor &c = COLORS[testStep];
    roomColor(c.r, c.g, c.b);
    testStep++;
    testAt = now + 800;
  } else {
    roomWhite();
    testStep = -1;
  }
}

// ---------- drawing ----------
void drawPads(bool showSeq) {
  for (int i = 0; i < 4; i++) {
    Btn r = padRect(i);
    bool lit = (litPad == i) && (showSeq || state != S_SHOW);
    uint16_t fill = hex(lit ? COLORS[i].lit : COLORS[i].dark);
    cv->fillRoundRect(r.x + 3, r.y + 3, r.w, r.h, 14, C_INK);
    cv->fillRoundRect(r.x, r.y, r.w, r.h, 14, fill);
    cv->drawRoundRect(r.x, r.y, r.w, r.h, 14, C_INK);
    cv->drawRoundRect(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 13, C_INK);
    if (lit) cv->drawRoundRect(r.x + 5, r.y + 5, r.w - 10, r.h - 10, 10, C_WHITE);
  }
}

void drawHud(const char *msg, uint16_t col) {
  char b[16];
  snprintf(b, sizeof(b), "%d", rounds);
  cv->setTextSize(3);
  cv->setTextColor(C_BLUE);
  cv->setCursor(8, 9);
  cv->print(b);
  textC(msg, SW / 2 + 22, 16, 1, col);
  if (usingRoomOnly()) textC("X2", SW - 16, 4, 1, C_BLUE);
}

void drawGameScreen() {
  cv->fillScreen(C_BG);
  bool showSeq = !usingRoomOnly();
  if (state == S_SHOW) drawHud(showSeq ? "WATCH" : "WATCH THE ROOM", C_INK);
  else if (state == S_INPUT) drawHud("YOUR TURN", C_BLUE);
  else if (state == S_CLEAR) drawHud("NICE", C_BLUE);
  else drawHud("MISS", hex(0xC7361F));
  drawPads(showSeq);
  if (state == S_SHOW && !showSeq) {
    // ROOM ONLY: a blue eye in the middle so the player knows the sequence is playing
    int cx = SW / 2, cy = HUD + (SH - HUD) / 2;
    cv->fillCircle(cx, cy, 22, C_WHITE);
    cv->drawCircle(cx, cy, 22, C_INK);
    cv->fillCircle(cx, cy, 10, C_BLUE);
  }
}

void drawTitle() {
  cv->fillScreen(C_BG);
  textC("ROOM", SW / 2, 14, 5, C_INK);
  textC("GLOW", SW / 2, 56, 5, C_BLUE);
  drawBtn(bPlay, "PLAY", C_BLUE, C_WHITE, 4);
  char b[24];
  if (!radioOk) snprintf(b, sizeof(b), "RADIO OFF");
  else if (lightCount == 0) snprintf(b, sizeof(b), "ADD LIGHTS");
  else snprintf(b, sizeof(b), "LIGHTS %d", lightCount);
  drawBtn(bLights, b, C_WHITE, C_INK, 2);
  if (!canRoomOnly()) drawBtn(bMode, "SCREEN", C_WHITE, C_SOFT, 2);
  else drawBtn(bMode, roomOnly ? "ROOM ONLY" : "SCREEN", roomOnly ? hex(0xFFD21F) : C_WHITE, C_INK, 2);
  drawBtn(bFx, fxOn ? "FX ON" : "FX OFF", C_WHITE, C_INK, 1);
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  if (onDeck) {
    drawBtn(bMenu, "MENU", C_WHITE, C_INK, 1);
    textC(b, SW / 2, 3, 1, C_SOFT);
  } else {
    textC(b, 125, 290, 1, C_INK);
  }
}

void drawLights() {
  cv->fillScreen(C_BG);
  textC("LIGHTS", SW / 2, 14, 3, C_BLUE);
  char b[24];
  snprintf(b, sizeof(b), "%d", lightCount);
  textC(b, SW / 2, 48, 6, C_INK);
  if (!radioOk) textC("RADIO DID NOT START", SW / 2, 100, 1, hex(0xC7361F));
  if (pairOpen) {
    int left = (int)((pairUntil - millis()) / 1000);
    snprintf(b, sizeof(b), "OPEN %d", left);
    drawBtn(bOpen, b, hex(0xFFD21F), C_INK, 3);
  } else {
    drawBtn(bOpen, "PAIR", C_BLUE, C_WHITE, 3);
  }
  drawBtn(bTest, testStep >= 0 ? "TESTING" : "TEST", C_WHITE, C_INK, 2);
  drawBtn(bForget, "FORGET", C_WHITE, hex(0xC7361F), 1);
  drawBtn(bBack, "BACK", C_WHITE, C_INK, 1);
  textC("TAP PAIR, THEN RESET", SW / 2, 284, 1, C_SOFT);
  textC("THE BULB TO JOIN", SW / 2, 298, 1, C_SOFT);
}

void drawResult() {
  cv->fillScreen(C_BG);
  cv->fillRoundRect(13, 23, SW - 20, 274, 12, C_INK);
  cv->fillRoundRect(10, 20, SW - 20, 274, 12, C_WHITE);
  cv->drawRoundRect(10, 20, SW - 20, 274, 12, C_INK);
  textC("LIGHTS OUT", SW / 2, 34, 2, C_BLUE);
  char b[24];
  uint32_t pts = (uint32_t)rounds * (usingRoomOnly() ? 2 : 1);
  snprintf(b, sizeof(b), "%lu", (unsigned long)pts);
  textC(b, SW / 2, 60, 5, C_INK);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), SW / 2, 106, 1, C_BLUE);
  textC("HIGH SCORES", SW / 2, 126, 1, C_SOFT);
  cv->drawFastHLine(24, 137, SW - 48, C_SOFT);
  for (int i = 0; i < scores.count; i++) {
    cv->setTextSize(1);
    cv->setTextColor(i == newRank ? C_BLUE : C_INK);
    cv->setCursor(24, 146 + i * 18);
    cv->print(scores.list[i].tag);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    cv->setCursor(SW - 24 - strlen(b) * 6, 146 + i * 18);
    cv->print(b);
  }
  if (scores.count == 0) textC("NONE YET", SW / 2, 150, 1, C_SOFT);
  if (millis() - phaseAt > 900 && (millis() / 500) % 2) textC("TAP TO GO ON", SW / 2, 268, 1, C_INK);
}

void splash(const char *msg) {
  cv->fillScreen(C_BG);
  textC("ROOM", SW / 2, 100, 5, C_INK);
  textC("GLOW", SW / 2, 142, 5, C_BLUE);
  textC(msg, SW / 2, 210, 1, C_SOFT);
  cv->flush();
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
void toMenu() { roomWhite(); cv->fillScreen(0xFFFF); cv->flush(); delay(150); ESP.restart(); }
void deckPoll() {
  if (!onDeck) return;
  if (digitalRead(PIN_BOOT) == LOW) {
    if (bootHeldSince == 0) bootHeldSince = millis();
    else if (millis() - bootHeldSince > 3000) toMenu();
  } else bootHeldSince = 0;
}

// ---------- setup and loop ----------
void startRadio() {
  if (!Zigbee.role(ZIGBEE_COORDINATOR)) return;
  zbSwitch.setManufacturerAndModel("RoomGlow", "RoomGlowBoard");
  zbSwitch.allowMultipleBinding(true);
  Zigbee.addEndpoint(&zbSwitch);
  radioOk = Zigbee.begin();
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
  splash("STARTING RADIO");
  deckInit();
  touchInit();
  prefs.begin("roomglow", false);
  roomOnly = prefs.getBool("room", false);
  fxOn = prefs.getBool("fx", true);
  scores.begin(prefs);
  startRadio();
}

bool wasDown = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(1); return; }
  lastFrame = now;
  touchRead();
  deckPoll();
  refreshLightCount();
  if (pairOpen && (int32_t)(pairUntil - now) <= 0) pairOpen = false;
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;

  switch (state) {
    case S_TITLE:
      if (tap) {
        if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
        else if (inBtn(bPlay, touchX, touchY)) newGame();
        else if (inBtn(bLights, touchX, touchY)) state = S_LIGHTS;
        else if (inBtn(bMode, touchX, touchY) && canRoomOnly()) { roomOnly = !roomOnly; savePrefs(); }
        else if (inBtn(bFx, touchX, touchY)) { fxOn = !fxOn; savePrefs(); }
      }
      if (state == S_TITLE) drawTitle(); else if (state == S_LIGHTS) drawLights(); else drawGameScreen();
      break;
    case S_LIGHTS:
      updateTest();
      if (tap) {
        if (inBtn(bOpen, touchX, touchY) && radioOk) {
          Zigbee.openNetwork(PAIR_SECONDS);
          pairOpen = true;
          pairUntil = now + PAIR_SECONDS * 1000UL;
        } else if (inBtn(bTest, touchX, touchY) && testStep < 0) {
          roomOn();
          testStep = 0;
          testAt = now + 300;
        } else if (inBtn(bForget, touchX, touchY) && radioOk) {
          splash("FORGETTING LIGHTS");
          Zigbee.factoryReset(true);
        } else if (inBtn(bBack, touchX, touchY)) {
          testStep = -1;
          state = S_TITLE;
        }
      }
      if (state == S_LIGHTS) drawLights(); else drawTitle();
      break;
    case S_SHOW:
      updateShow();
      drawGameScreen();
      break;
    case S_INPUT:
      updateInputLight();
      if (tap) {
        for (int i = 0; i < 4; i++) {
          if (inBtn(padRect(i), touchX, touchY)) { padTap(i); break; }
        }
      }
      drawGameScreen();
      break;
    case S_CLEAR:
      updateClear();
      drawGameScreen();
      break;
    case S_LOSE:
      updateLose();
      if (state == S_LOSE) drawGameScreen(); else drawResult();
      break;
    case S_RESULT:
      if (tap && millis() - phaseAt > 900) state = S_TITLE;
      if (state == S_RESULT) drawResult(); else drawTitle();
      break;
  }
  cv->flush();
}
