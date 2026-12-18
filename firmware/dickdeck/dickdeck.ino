// Dick Deck OS v4
// Boot menu for the Dick Deck, the world's smallest deck
// (Waveshare ESP32-C6-Touch-LCD-1.47, 8MB flash).
//
// Flash holds the menu (factory partition) and four game slots (ota_0 to ota_3).
// The Dick Deck site writes a game straight into a slot over USB, the same way it installs this menu.
// The menu reads each slot, shows the games it finds, and boots the one you tap.
// A game finds its way back by setting the factory partition as the boot partition
// (Ascend Mini does this at start, so any reset or a three second BOOT hold returns here).
// A game names itself by carrying the text DDNAME:<name> in its image.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

#define OS_VERSION "4"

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

#define NSLOT 4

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
  bool game;
  char name[25];
};
Slot slots[NSLOT];
const char SLOT_LETTER[NSLOT] = { 'A', 'B', 'C', 'D' };

// Looks for DDNAME:<name> in the first part of the image.
bool findName(const esp_partition_t *p, char *out, size_t outLen) {
  static uint8_t buf[4096 + 32];
  const char *tag = "DDNAME:";
  const size_t tagLen = 7;
  size_t limit = min((size_t)p->size, (size_t)(768 * 1024));
  size_t carry = 0;
  for (size_t off = 0; off < limit; off += 4096) {
    if (esp_partition_read(p, off, buf + carry, 4096) != ESP_OK) return false;
    size_t len = carry + 4096;
    for (size_t i = 0; i + tagLen < len; i++) {
      if (memcmp(buf + i, tag, tagLen) == 0) {
        size_t k = 0;
        size_t j = i + tagLen;
        while (j < len && k + 1 < outLen) {
          char c = (char)buf[j++];
          if (c < 32 || c > 126) break;
          out[k++] = c;
        }
        out[k] = 0;
        if (k > 0) return true;
      }
    }
    carry = 31;
    memmove(buf, buf + len - carry, carry);
  }
  return false;
}

void scanSlots() {
  for (int i = 0; i < NSLOT; i++) {
    Slot &s = slots[i];
    s.part = esp_partition_find_first(ESP_PARTITION_TYPE_APP, (esp_partition_subtype_t)(ESP_PARTITION_SUBTYPE_APP_OTA_0 + i), NULL);
    s.game = false;
    snprintf(s.name, sizeof(s.name), "SLOT %c", SLOT_LETTER[i]);
    if (!s.part) continue;
    uint8_t magic = 0;
    if (esp_partition_read(s.part, 0, &magic, 1) != ESP_OK || magic != 0xE9) continue;
    esp_app_desc_t desc;
    if (esp_ota_get_partition_description(s.part, &desc) != ESP_OK) continue;
    s.game = true;
    char nm[25];
    if (findName(s.part, nm, sizeof(nm))) {
      for (char *c = nm; *c; c++) *c = toupper(*c);
      strncpy(s.name, nm, sizeof(s.name) - 1);
      s.name[sizeof(s.name) - 1] = 0;
    } else {
      snprintf(s.name, sizeof(s.name), "GAME %c", SLOT_LETTER[i]);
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

void drawLogo(int y) {
  textC("DICK", y, 4, C_BRAND);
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
#define ROW_H 60
const uint16_t SLOT_COLOR[NSLOT] = { rgb(232, 72, 40), rgb(40, 140, 230), rgb(60, 170, 90), rgb(160, 80, 200) };

int pressed = -1;

void drawMenu() {
  cv->fillScreen(C_BG);
  cv->setTextSize(3);
  cv->setTextColor(C_BRAND);
  cv->setCursor(10, 14);
  cv->print("DICK");
  cv->setTextColor(C_INK);
  cv->setCursor(90, 14);
  cv->print("DECK");
  cv->drawFastHLine(10, 46, SW - 20, C_BRAND2);
  int n = 0;
  for (int i = 0; i < NSLOT; i++) if (slots[i].game) n++;
  char count[12];
  snprintf(count, sizeof(count), n == 1 ? "%d GAME" : "%d GAMES", n);
  cv->setTextSize(1);
  cv->setTextColor(C_SOFT);
  cv->setCursor(10, 54);
  cv->print(count);

  for (int i = 0; i < NSLOT; i++) {
    Slot &s = slots[i];
    int y = LIST_TOP + i * ROW_H;
    bool down = (pressed == i);
    cv->fillRoundRect(8, y + 4, SW - 16, ROW_H - 8, 8, down ? C_LINE : C_CARD);
    cv->drawRoundRect(8, y + 4, SW - 16, ROW_H - 8, 8, C_LINE);
    uint16_t c = s.game ? SLOT_COLOR[i] : C_LINE;
    cv->fillRoundRect(14, y + 11, 38, 38, 7, c);
    cv->setTextColor(0xFFFF);
    cv->setTextSize(3);
    cv->setCursor(24, y + 19);
    cv->print(s.game ? s.name[0] : SLOT_LETTER[i]);
    cv->setTextSize(1);
    cv->setTextColor(s.game ? C_INK : C_SOFT);
    cv->setCursor(60, y + 20);
    char shown[17];
    strncpy(shown, s.name, 16);
    shown[16] = 0;
    cv->print(shown);
    cv->setTextColor(C_SOFT);
    cv->setCursor(60, y + 34);
    cv->print(s.game ? "TAP TO PLAY" : "EMPTY");
  }
  if (n == 0) {
    textC("SEND A GAME FROM THE", SH - 30, 1, C_SOFT);
    textC("DICK DECK SITE OVER USB", SH - 18, 1, C_SOFT);
  } else {
    textC("OS v" OS_VERSION, SH - 14, 1, C_LINE);
  }
  cv->flush();
}

void boot(int i) {
  Slot &s = slots[i];
  cv->fillScreen(C_BG);
  drawLogo(60);
  textC(s.name, 180, 2, C_INK);
  textC("STARTING", 210, 1, C_SOFT);
  cv->flush();
  if (esp_ota_set_boot_partition(s.part) == ESP_OK) {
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
int downSlot = -1;
uint32_t lastFrame = 0;

int slotAt(int x, int y) {
  if (y < LIST_TOP || x < 8 || x > SW - 8) return -1;
  int i = (y - LIST_TOP) / ROW_H;
  return (i >= 0 && i < NSLOT) ? i : -1;
}

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(2); return; }
  lastFrame = now;

  touchRead();
  if (touchDown) {
    if (!wasDown) downSlot = slotAt(touchX, touchY);
    pressed = (slotAt(touchX, touchY) == downSlot) ? downSlot : -1;
  } else {
    if (wasDown && pressed >= 0 && slots[pressed].game) {
      int pick = pressed;
      pressed = -1;
      boot(pick);
    }
    pressed = -1;
    downSlot = -1;
  }
  wasDown = touchDown;
  drawMenu();
}
