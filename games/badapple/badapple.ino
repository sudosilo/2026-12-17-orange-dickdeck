// GREEN PHONE EDIT
// Bad Apple for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47), held sideways.
// Plays the clip the site packed into this app. Tap PLAY, tap the picture to stop.
// The deck has no speaker, so it plays silent.
// Back to the Dick Deck menu: MENU on the title screen, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "deck_video.h"
#include "clip.h"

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
bool onDeck = false;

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

// ---------- screen ----------
#define C_PAPER 0xFFBD
#define C_INK 0x18E5
#define C_RED 0xE945
#define C_LEAF 0x2D0A

const Btn bPlay = { 150, 96, 150, 52 };
const Btn bMenu = { 20, 106, 100, 42 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x - 6 && x < b.x + b.w + 6 && y >= b.y - 6 && y < b.y + b.h + 6; }
void words(const char *s, int cx, int y, int size, uint16_t c) {
  cv->setTextSize(size);
  cv->setTextColor(c);
  cv->setCursor(cx - (int)strlen(s) * 3 * size, y);
  cv->print(s);
}
void button(const Btn &b, const char *s, int size, uint16_t fill, uint16_t c) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 10, fill);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 10, C_INK);
  words(s, b.x + b.w / 2, b.y + b.h / 2 - 4 * size, size, c);
}

DeckVideo video;
bool haveClip = false, playing = false, wasDown = false;
uint32_t startMs = 0;
int boxX = 0, boxY = 0, boxW = 0, boxH = 0;
uint16_t fromX[SW], fromY[SH];

void title() {
  playing = false;
  cv->fillScreen(C_PAPER);
  cv->fillCircle(48, 54, 21, C_RED);
  cv->fillCircle(70, 54, 21, C_RED);
  cv->fillRect(57, 22, 4, 16, C_INK);
  cv->fillTriangle(62, 32, 80, 18, 78, 32, C_LEAF);
  words("BAD APPLE", 204, 36, 3, C_INK);
  if (haveClip) button(bPlay, "PLAY", 3, C_RED, 0xFFFF);
  else { words("No video in here yet.", 204, 72, 1, C_INK); words("Pick one on the site.", 204, 84, 1, C_INK); }
  if (onDeck) button(bMenu, "MENU", 2, 0xFFFF, C_INK);
  cv->flush();
}

void play() {
  video.restart();
  // as big as it goes without stretching
  boxW = SW;
  boxH = video.h * SW / video.w;
  if (boxH > SH) { boxH = SH; boxW = video.w * SH / video.h; }
  boxX = (SW - boxW) / 2;
  boxY = (SH - boxH) / 2;
  for (int x = 0; x < boxW; x++) fromX[x] = x * video.w / boxW;
  for (int y = 0; y < boxH; y++) fromY[y] = y * video.h / boxH;
  cv->fillScreen(0xFFFF);
  cv->fillRect(boxX, boxY, boxW, boxH, 0);   // the unpacker starts from black
  playing = true;
  startMs = millis();
}

void paint() {
  uint16_t *fb = cv->getFramebuffer();
  for (int y = 0; y < boxH; y++) {
    if (!video.rowNew[fromY[y]]) continue;
    const uint8_t *r = video.row(fromY[y]);
    uint16_t *p = fb + boxX * PW + (PW - 1 - boxY - y);   // the picture is turned, so one step right is one panel row down
    for (int x = 0; x < boxW; x++, p += PW) *p = r[fromX[x]] ? 0xFFFF : 0;
  }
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
  haveClip = video.open(clipData, CLIP_ROOM);
  title();
}

void loop() {
  uint32_t now = millis();
  touchRead();
  deckPoll();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;
  if (!playing) {
    if (tap && haveClip && inBtn(bPlay, touchX, touchY)) play();
    else if (tap && onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
    else delay(10);
    return;
  }
  if (tap) { title(); return; }
  // the clock picks the frame. When the deck falls behind it unpacks without showing, so the speed stays right.
  int due = (int)((uint64_t)(now - startMs) * video.fps100 / 100000) + 1;
  if (video.frame >= due) { delay(1); return; }
  for (int k = 0; k < 4 && video.frame < due; k++) {
    if (!video.next()) { title(); return; }
    paint();
  }
  cv->flush();
}
