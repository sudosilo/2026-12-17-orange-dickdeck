// Dick Deck OS v4
// Boot menu for the Dick Deck, the world's smallest deck
// (Waveshare ESP32-C6-Touch-LCD-1.47, 8MB flash).
//
// Flash holds the menu (factory partition), a name catalog (ddcat), eleven game slots (ota_0 to ota_10)
// and one big slot (ota_11) for games too big for a normal slot, like Air Hunt with its three radios.
// The Dick Deck site writes a game straight into a free slot over USB and writes its name into the catalog.
// Catalog: 4096 bytes at the start of ddcat. Bytes 0 to 7 hold DDCAT1, bytes 8 to 23 the deck's owner name
// (shown as <NAME> DECK, DICK when blank), then from byte 32 one 32 byte game name per slot.
// From 0x4000 on, ddcat holds Air Hunt's saves; the site only ever writes the first 4096 bytes.
// The menu lists every slot that holds a game and boots the one you tap.
// A game finds its way back by setting the factory partition as the boot partition
// (Ascend Mini does this at start, so any reset, its MENU button or a three second BOOT hold returns here).

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

#define OS_VERSION "7"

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
#define TOUCH_ADDR 0x63

#define NSLOT 12

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}

// light theme
#define C_BG rgb(255, 248, 240)
#define C_CARD 0xFFFF
#define C_INK rgb(30, 30, 40)
#define C_SOFT rgb(120, 110, 110)
#define C_BRAND rgb(232, 72, 40)
#define C_BRAND2 rgb(255, 170, 60)
#define C_LINE rgb(235, 220, 205)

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

// ---------- slots ----------
struct Slot {
  const esp_partition_t *part;
  char name[25];
};
Slot games[NSLOT];
int nGames = 0;
char owner[17] = "DICK";

void scanSlots() {
  nGames = 0;
  static uint8_t cat[32 + NSLOT * 32];
  bool haveCat = false;
  const esp_partition_t *cp = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "ddcat");
  if (cp && esp_partition_read(cp, 0, cat, sizeof(cat)) == ESP_OK && memcmp(cat, "DDCAT1", 6) == 0) haveCat = true;
  if (haveCat) {
    char nm[17];
    size_t k = 0;
    while (k < 16 && cat[8 + k] >= 32 && cat[8 + k] <= 126) { nm[k] = toupper(cat[8 + k]); k++; }
    nm[k] = 0;
    while (k > 0 && nm[k - 1] == ' ') nm[--k] = 0;
    if (k > 0) strcpy(owner, nm);
  }
  for (int i = 0; i < NSLOT; i++) {
    const esp_partition_t *p = esp_partition_find_first(ESP_PARTITION_TYPE_APP, (esp_partition_subtype_t)(ESP_PARTITION_SUBTYPE_APP_OTA_0 + i), NULL);
    if (!p) continue;
    uint8_t magic = 0;
    if (esp_partition_read(p, 0, &magic, 1) != ESP_OK || magic != 0xE9) continue;
    esp_app_desc_t desc;
    if (esp_ota_get_partition_description(p, &desc) != ESP_OK) continue;
    Slot &g = games[nGames++];
    g.part = p;
    g.name[0] = 0;
    if (haveCat) {
      const char *nm = (const char *)cat + 32 + i * 32;
      size_t k = 0;
      while (k < sizeof(g.name) - 1 && k < 31 && nm[k] >= 32 && nm[k] <= 126) { g.name[k] = toupper(nm[k]); k++; }
      g.name[k] = 0;
    }
    if (!g.name[0]) strcpy(g.name, "GAME");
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

uint8_t fitSize(const char *s, int maxSize) {
  int n = strlen(s);
  for (int sz = maxSize; sz > 1; sz--) if (n * 6 * sz <= SW - 8) return sz;
  return 1;
}

void drawLogo(int y) {
  textC(owner, y + (4 - fitSize(owner, 4)) * 4, fitSize(owner, 4), C_BRAND);
  textC("DECK", y + 34, 4, C_INK);
  textC("THE WORLD'S SMALLEST DECK", y + 72, 1, C_SOFT);
}

void splash() {
  for (int f = 0; f <= 20; f++) {
    cv->fillScreen(C_BG);
    int r = f * 12;
    cv->fillCircle(SW / 2, SH / 2, r, C_BRAND2);
    cv->fillCircle(SW / 2, SH / 2, max(0, r - 18), C_BG);
    drawLogo(110);
    cv->flush();
    delay(25);
  }
  delay(400);
}

#define LIST_TOP 70
#define ROW_H 56
const uint16_t PAL[6] = { rgb(232, 72, 40), rgb(40, 140, 230), rgb(60, 170, 90), rgb(160, 80, 200), rgb(240, 150, 30), rgb(20, 160, 160) };

float scrollY = 0, scrollV = 0;
int pressed = -1;

void drawMenu() {
  cv->fillScreen(C_BG);
  for (int i = 0; i < nGames; i++) {
    int y = LIST_TOP + i * ROW_H - (int)scrollY;
    if (y < LIST_TOP - ROW_H || y > SH) continue;
    Slot &g = games[i];
    cv->fillRoundRect(8, y + 3, SW - 16, ROW_H - 6, 8, pressed == i ? C_LINE : C_CARD);
    cv->drawRoundRect(8, y + 3, SW - 16, ROW_H - 6, 8, C_LINE);
    cv->fillRoundRect(14, y + 9, 38, 38, 7, PAL[i % 6]);
    cv->setTextColor(0xFFFF);
    cv->setTextSize(3);
    cv->setCursor(24, y + 17);
    cv->print(g.name[0]);
    cv->setTextSize(1);
    cv->setTextColor(C_INK);
    cv->setCursor(60, y + 18);
    char shown[17];
    strncpy(shown, g.name, 16);
    shown[16] = 0;
    cv->print(shown);
    cv->setTextColor(C_SOFT);
    cv->setCursor(60, y + 32);
    cv->print("TAP TO PLAY");
  }
  cv->fillRect(0, 0, SW, LIST_TOP, C_BG);
  // header: <NAME> DECK on one line, shrunk to fit
  char title[24];
  snprintf(title, sizeof(title), "%s DECK", owner);
  uint8_t ts = fitSize(title, 3);
  int tw = strlen(title) * 6 * ts;
  int tx = (SW - tw) / 2;
  int ty = 14 + (3 - ts) * 4;
  cv->setTextSize(ts);
  cv->setTextColor(C_BRAND);
  cv->setCursor(tx, ty);
  cv->print(owner);
  cv->setTextColor(C_INK);
  cv->print(" DECK");
  cv->drawFastHLine(10, 46, SW - 20, C_BRAND2);
  char count[24];
  snprintf(count, sizeof(count), nGames == 1 ? "%d GAME" : "%d GAMES", nGames);
  cv->setTextSize(1);
  cv->setTextColor(C_SOFT);
  cv->setCursor(10, 54);
  cv->print(count);
  if (nGames == 0) {
    textC("SEND A GAME FROM THE", 150, 1, C_SOFT);
    textC("DICK DECK SITE OVER USB", 164, 1, C_SOFT);
  }
  cv->flush();
}

void boot(int i) {
  Slot &g = games[i];
  cv->fillScreen(C_BG);
  drawLogo(60);
  textC(g.name, 180, 2, C_INK);
  textC("STARTING", 210, 1, C_SOFT);
  cv->flush();
  if (esp_ota_set_boot_partition(g.part) == ESP_OK) {
    delay(250);
    ESP.restart();
  }
  textC("THIS GAME WILL NOT START", 236, 1, C_BRAND);
  cv->flush();
  delay(1500);
}

// ---------- main ----------
void setup() {
  Serial.begin(115200);

  // the SD card shares the screen wires; keep it off the bus
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);

  // same screen setup Ascend Mini uses on this board
  bus = new Arduino_ESP32SPI(PIN_DC, PIN_CS, PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED);
  panel = new Arduino_ST7789(bus, PIN_RST, 0, false, SW, SH, 34, 0, 34, 0);
  panel->begin(40000000);
  jd9853Init();
  panel->setRotation(0);
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);
  cv = new Arduino_Canvas(SW, SH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);

  // every boot lands back here unless a game is picked
  const esp_partition_t *fac = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
  if (fac && esp_ota_get_boot_partition() != fac) esp_ota_set_boot_partition(fac);

  touchInit();
  scanSlots();
  splash();
  Serial.println("DICKDECK " OS_VERSION);
}

bool wasDown = false;
int downY = 0, lastY = 0;
bool dragged = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(2); return; }
  lastFrame = now;

  touchRead();
  float maxScroll = max(0, nGames * ROW_H - (SH - LIST_TOP));
  if (touchDown) {
    if (!wasDown) { downY = lastY = touchY; dragged = false; scrollV = 0; }
    if (abs(touchY - downY) > 8) dragged = true;
    if (dragged) { scrollV = -(touchY - lastY); scrollY += scrollV; pressed = -1; }
    else if (downY > LIST_TOP) {
      int idx = (int)((downY - LIST_TOP + scrollY) / ROW_H);
      pressed = (idx >= 0 && idx < nGames) ? idx : -1;
    }
    lastY = touchY;
  } else {
    if (wasDown && !dragged && pressed >= 0) {
      int pick = pressed;
      pressed = -1;
      boot(pick);
    }
    pressed = -1;
    scrollY += scrollV;
    scrollV *= 0.9f;
    if (fabsf(scrollV) < 0.2f) scrollV = 0;
  }
  if (scrollY < 0) { scrollY = 0; scrollV = 0; }
  if (scrollY > maxScroll) { scrollY = maxScroll; scrollV = 0; }
  wasDown = touchDown;
  drawMenu();
}
