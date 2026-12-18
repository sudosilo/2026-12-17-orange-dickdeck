// Dick Deck OS v1
// The boot menu for the Dick Deck, the world's smallest deck
// (Waveshare ESP32-C6-Touch-LCD-1.47, 8MB flash).
// Lives in the factory partition. Games are app images kept on the SD card in /games.
// Tapping a game copies it into the ota_0 partition and boots it.
// A game returns here when it sets the factory partition as the boot partition
// (Ascend Mini does this when BOOT is held for three seconds).
// Games can also be sent over USB from the Dick Deck site:
//   DDHELLO            -> DICKDECK <version>
//   DDLIST             -> GAME <name> <bytes> ... END
//   DDPUT <name> <n>   -> READY, then n bytes in 1024 byte chunks, OK after each chunk, DONE at the end
//   DDDEL <name>       -> DELETED or MISSING

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Update.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

#define OS_NAME "DICKDECK"
#define OS_VERSION "3"

#define SW 172
#define SH 320

#define PIN_SCK 1
#define PIN_MOSI 2
#define PIN_MISO 3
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

#define CHUNK 1024
#define MAX_GAMES 40

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;
Preferences prefs;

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

// ---------- SD ----------
bool sdOk = false;
struct Game { char name[33]; uint32_t size; };
Game games[MAX_GAMES];
int nGames = 0;

void sdStart() {
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  sdOk = SD.begin(PIN_SD_CS, SPI, 20000000, "/sd", 3, false);
  if (!sdOk) sdOk = SD.begin(PIN_SD_CS, SPI, 4000000, "/sd", 3, false);
  if (sdOk && !SD.exists("/games")) SD.mkdir("/games");
}

bool goodName(const String &n) {
  if (n.length() == 0 || n.length() > 32) return false;
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    if (!(isalnum((unsigned char)c) || c == '-' || c == '_')) return false;
  }
  return true;
}

void scanGames() {
  nGames = 0;
  if (!sdOk) return;
  File dir = SD.open("/games");
  if (!dir) return;
  while (nGames < MAX_GAMES) {
    File f = dir.openNextFile();
    if (!f) break;
    String n = f.name();
    int slash = n.lastIndexOf('/');
    if (slash >= 0) n = n.substring(slash + 1);
    if (!f.isDirectory() && n.endsWith(".bin") && !n.startsWith(".")) {
      n = n.substring(0, n.length() - 4);
      if (n.length() > 0 && n.length() <= 32) {
        strncpy(games[nGames].name, n.c_str(), 32);
        games[nGames].name[32] = 0;
        games[nGames].size = f.size();
        nGames++;
      }
    }
    f.close();
  }
  dir.close();
  // alphabetical
  for (int i = 0; i < nGames; i++)
    for (int j = i + 1; j < nGames; j++)
      if (strcasecmp(games[j].name, games[i].name) < 0) { Game t = games[i]; games[i] = games[j]; games[j] = t; }
}

String showName(const char *raw) {
  String s = raw;
  s.replace('_', ' ');
  s.replace('-', ' ');
  s.toUpperCase();
  return s;
}

// ---------- drawing ----------
void textC(const String &s, int y, uint8_t size, uint16_t col) {
  int w = s.length() * 6 * size;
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
  delay(500);
}

float scrollY = 0, scrollV = 0;
#define ROW_H 54
#define LIST_TOP 70
uint16_t gameColor(int i) {
  static const uint16_t pal[] = { rgb(232, 72, 40), rgb(40, 140, 230), rgb(60, 170, 90), rgb(160, 80, 200), rgb(240, 150, 30), rgb(20, 160, 160) };
  return pal[i % 6];
}

String statusLine;
uint32_t statusUntil = 0;

void drawMenu() {
  cv->fillScreen(C_BG);
  for (int i = 0; i < nGames; i++) {
    int y = LIST_TOP + i * ROW_H - (int)scrollY;
    if (y < LIST_TOP - ROW_H || y > SH) continue;
    cv->fillRoundRect(8, y + 4, SW - 16, ROW_H - 8, 8, C_CARD);
    cv->drawRoundRect(8, y + 4, SW - 16, ROW_H - 8, 8, C_LINE);
    uint16_t c = gameColor(i);
    cv->fillRoundRect(14, y + 10, 34, 34, 6, c);
    String nm = showName(games[i].name);
    cv->setTextColor(0xFFFF);
    cv->setTextSize(3);
    cv->setCursor(23, y + 16);
    cv->print(nm.length() ? nm.substring(0, 1) : String("?"));
    cv->setTextColor(C_INK);
    cv->setTextSize(1);
    cv->setCursor(56, y + 16);
    cv->print(nm.substring(0, 18));
    cv->setTextColor(C_SOFT);
    cv->setCursor(56, y + 30);
    cv->print(String(games[i].size / 1024) + " KB");
  }
  // header drawn last so rows slide under it
  cv->fillRect(0, 0, SW, LIST_TOP, C_BG);
  cv->setTextSize(3);
  cv->setTextColor(C_BRAND);
  cv->setCursor(10, 14);
  cv->print("DICK");
  cv->setTextColor(C_INK);
  cv->setCursor(90, 14);
  cv->print("DECK");
  cv->drawFastHLine(10, 46, SW - 20, C_BRAND2);
  cv->setTextSize(1);
  cv->setTextColor(C_SOFT);
  cv->setCursor(10, 54);
  if (!sdOk) cv->print("NO SD CARD");
  else cv->print(String(nGames) + (nGames == 1 ? " GAME" : " GAMES"));
  if (!sdOk || nGames == 0) {
    textC(sdOk ? "NO GAMES YET" : "INSERT SD CARD", 130, 1, C_INK);
    textC("SEND GAMES FROM THE", 160, 1, C_SOFT);
    textC("DICK DECK SITE OVER USB", 174, 1, C_SOFT);
    if (!sdOk) textC("THEN RESTART", 188, 1, C_SOFT);
  }
  if (millis() < statusUntil) {
    cv->fillRect(0, SH - 22, SW, 22, C_INK);
    textC(statusLine, SH - 15, 1, 0xFFFF);
  } else {
    textC("v" OS_VERSION, SH - 12, 1, C_LINE);
  }
  cv->flush();
}

void drawProgress(const String &title, const String &msg, float p) {
  cv->fillScreen(C_BG);
  drawLogo(40);
  textC(title, 160, 2, C_INK);
  cv->drawRoundRect(16, 196, SW - 32, 14, 7, C_SOFT);
  int w = (int)((SW - 36) * constrain(p, 0.0f, 1.0f));
  if (w > 0) cv->fillRoundRect(18, 198, w, 10, 5, C_BRAND);
  textC(msg, 222, 1, C_SOFT);
  cv->flush();
}

void flashStatus(const String &s) { statusLine = s; statusUntil = millis() + 2500; }

// ---------- launching ----------
const esp_partition_t *gamePart() {
  return esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, NULL);
}

void launch(int i) {
  const esp_partition_t *part = gamePart();
  if (!part) { flashStatus("NO GAME SLOT"); return; }
  String nm = games[i].name;
  String path = "/games/" + nm + ".bin";
  String stamp = nm + ":" + String(games[i].size);
  String title = showName(games[i].name).substring(0, 12);
  if (games[i].size > part->size) { flashStatus("GAME TOO BIG"); return; }

  if (prefs.getString("loaded", "") == stamp) {
    drawProgress(title, "STARTING", 1);
    if (esp_ota_set_boot_partition(part) == ESP_OK) { delay(300); ESP.restart(); }
  }

  File f = SD.open(path, FILE_READ);
  if (!f) { flashStatus("CANNOT OPEN GAME"); return; }
  uint32_t total = f.size();
  if (!Update.begin(total, U_FLASH)) { f.close(); flashStatus("GAME SLOT ERROR"); return; }
  static uint8_t buf[4096];
  uint32_t done = 0;
  uint32_t lastDraw = 0;
  while (done < total) {
    size_t n = f.read(buf, min((uint32_t)sizeof(buf), total - done));
    if (n == 0) break;
    if (Update.write(buf, n) != n) break;
    done += n;
    if (millis() - lastDraw > 120) { drawProgress(title, "LOADING " + String(done * 100 / total) + "%", (float)done / total); lastDraw = millis(); }
  }
  f.close();
  if (done != total || !Update.end(true)) {
    Update.abort();
    prefs.putString("loaded", "");
    flashStatus("GAME FILE IS BROKEN");
    return;
  }
  prefs.putString("loaded", stamp);
  drawProgress(title, "STARTING", 1);
  delay(300);
  ESP.restart();
}

// ---------- USB ----------
String line;

void usbPut(const String &name, uint32_t size) {
  Serial.println("WAIT");
  drawProgress(showName(name.c_str()).substring(0, 12), "OPENING SD CARD", 0);
  if (!sdOk) { Serial.println("ERR NOSD"); return; }
  if (!goodName(name)) { Serial.println("ERR NAME"); return; }
  const esp_partition_t *part = gamePart();
  if (part && size > part->size) { Serial.println("ERR TOOBIG"); return; }
  String tmp = "/games/" + name + ".part";
  String fin = "/games/" + name + ".bin";
  if (!SD.exists("/games")) SD.mkdir("/games");
  if (SD.exists(tmp)) SD.remove(tmp);
  File f = SD.open(tmp, FILE_WRITE, true);
  if (!f) {
    // card may have been swapped or dropped off the bus; start it again once
    SD.end();
    sdStart();
    if (sdOk) f = SD.open(tmp, FILE_WRITE, true);
  }
  if (!f) { Serial.println("ERR OPEN"); flashStatus("SD CARD WILL NOT OPEN"); return; }
  Serial.println("READY");
  static uint8_t buf[CHUNK];
  uint32_t got = 0;
  String title = showName(name.c_str()).substring(0, 12);
  uint32_t lastDraw = 0;
  while (got < size) {
    uint32_t want = min((uint32_t)CHUNK, size - got);
    uint32_t have = 0;
    uint32_t t0 = millis();
    while (have < want) {
      int a = Serial.available();
      if (a > 0) {
        have += Serial.read(buf + have, min((uint32_t)a, want - have));
        t0 = millis();
      } else if (millis() - t0 > 5000) {
        f.close();
        SD.remove(tmp);
        Serial.println("ERR TIMEOUT");
        scanGames();
        return;
      } else {
        delay(1);
      }
    }
    if (f.write(buf, have) != have) {
      f.close();
      SD.remove(tmp);
      Serial.println("ERR WRITE");
      scanGames();
      return;
    }
    got += have;
    Serial.println("OK " + String(got));
    if (millis() - lastDraw > 150) { drawProgress(title, "RECEIVING " + String(got * 100 / size) + "%", (float)got / size); lastDraw = millis(); }
  }
  f.close();
  if (SD.exists(fin)) SD.remove(fin);
  if (!SD.rename(tmp, fin)) { Serial.println("ERR RENAME"); scanGames(); return; }
  if (prefs.getString("loaded", "").startsWith(name + ":")) prefs.putString("loaded", "");
  Serial.println("DONE");
  scanGames();
  flashStatus("GOT " + showName(name.c_str()).substring(0, 16));
}

void usbLine(String l) {
  l.trim();
  if (l == "DDHELLO") { Serial.println(String(OS_NAME) + " " + OS_VERSION + (sdOk ? " SD" : " NOSD")); return; }
  if (l == "DDLIST") {
    scanGames();
    for (int i = 0; i < nGames; i++) Serial.println(String("GAME ") + games[i].name + " " + games[i].size);
    Serial.println("END");
    return;
  }
  if (l.startsWith("DDPUT ")) {
    int sp = l.indexOf(' ', 6);
    if (sp < 0) { Serial.println("ERR ARGS"); return; }
    usbPut(l.substring(6, sp), (uint32_t)l.substring(sp + 1).toInt());
    return;
  }
  if (l.startsWith("DDDEL ")) {
    String n = l.substring(6);
    if (!goodName(n)) { Serial.println("ERR NAME"); return; }
    bool ok = SD.remove("/games/" + n + ".bin");
    if (prefs.getString("loaded", "").startsWith(n + ":")) prefs.putString("loaded", "");
    Serial.println(ok ? "DELETED" : "MISSING");
    scanGames();
    return;
  }
}

void usbPoll() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') { usbLine(line); line = ""; }
    else if (c != '\r' && line.length() < 80) line += c;
  }
}

// ---------- main ----------
void setup() {
  Serial.setRxBufferSize(8192);
  Serial.begin(115200);
  pinMode(PIN_BOOT, INPUT_PULLUP);

  // screen and SD card share one SPI bus; the screen comes up first so it always shows something
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, -1);
  bus = new Arduino_HWSPI(PIN_DC, PIN_CS, PIN_SCK, PIN_MOSI, PIN_MISO, &SPI, true);
  panel = new Arduino_ST7789(bus, PIN_RST, 0, false, SW, SH, 34, 0, 34, 0);
  panel->begin(40000000);
  jd9853Init();
  panel->setRotation(0);
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);
  cv = new Arduino_Canvas(SW, SH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  cv->fillScreen(C_BG);
  drawLogo(110);
  textC("STARTING", 220, 1, C_SOFT);
  cv->flush();
  sdStart();

  touchInit();
  prefs.begin("dickdeck", false);
  // the menu runs from the factory partition; make sure the next plain reset lands here too
  const esp_partition_t *fac = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
  if (fac && esp_ota_get_boot_partition() != fac) esp_ota_set_boot_partition(fac);
  scanGames();
  splash();
}

bool wasDown = false;
int downY = 0, lastY = 0;
bool dragged = false;
uint32_t lastFrame = 0;

void loop() {
  usbPoll();
  uint32_t now = millis();
  if (now - lastFrame < 16) { delay(1); return; }
  lastFrame = now;

  touchRead();
  float maxScroll = max(0, nGames * ROW_H - (SH - LIST_TOP - 10));
  if (touchDown) {
    if (!wasDown) { downY = lastY = touchY; dragged = false; scrollV = 0; }
    int dy = touchY - lastY;
    if (abs(touchY - downY) > 8) dragged = true;
    if (dragged) { scrollY -= dy; scrollV = -dy; }
    lastY = touchY;
  } else {
    if (wasDown && !dragged && downY > LIST_TOP) {
      int idx = (int)((downY - LIST_TOP + scrollY) / ROW_H);
      if (idx >= 0 && idx < nGames) launch(idx);
    }
    scrollY += scrollV;
    scrollV *= 0.9f;
    if (fabsf(scrollV) < 0.2f) scrollV = 0;
  }
  if (scrollY < 0) { scrollY = 0; scrollV = 0; }
  if (scrollY > maxScroll) { scrollY = maxScroll; scrollV = 0; }
  wasDown = touchDown;
  drawMenu();
}
