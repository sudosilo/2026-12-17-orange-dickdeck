// Key Ring for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Unlocks paid Dick Deck games. The Dick Deck site sends a Wi-Fi network and a license key over USB,
// Key Ring checks the key with Gumroad, and a good key is saved in the deck's own flash (NVS namespace ddlic)
// where the menu looks before it starts a paid game.
// A key works on one deck. The same key typed again on the deck that already holds it checks out without using it up.
// Lines from the site, one per line over USB at 115200:
//   WIFI <network name><TAB><password>
//   KEY <gumroad product id><TAB><license key>
// Replies: KEYRING READY, WIFI SAVED, KEY OK <product name>, KEY NO <reason>
// This game needs the deck's big slot: Wi-Fi and secure web together are too big for a normal game slot.
// Back to the Dick Deck menu: MENU, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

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

#define KEY_USES 1   // decks one key may unlock

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;
Preferences lic;
bool onDeck = false;

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static inline uint16_t hex(uint32_t c) { return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF); }

#define C_BG hex(0xF4F8FF)
#define C_INK hex(0x1E1E28)
#define C_SOFT hex(0x6E7890)
#define C_BLUE hex(0x1E6FE8)
#define C_GOOD hex(0x2F9E5A)
#define C_BAD hex(0xC7361F)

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

// ---------- licenses ----------
// The menu and Key Ring name a game's license by the FNV-1a hash of its Gumroad product id,
// because NVS keys are fifteen characters at most.
uint32_t pidHash(const char *s) {
  uint32_t h = 2166136261u;
  while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; }
  return h;
}
void licKey(char pre, const char *pid, char *out) { snprintf(out, 12, "%c%08lx", pre, (unsigned long)pidHash(pid)); }

String status = "Plug the deck in and open the Dick Deck site.";
uint16_t statusColor = C_SOFT;
String unlocked[8];
int nUnlocked = 0;

void loadList() {
  nUnlocked = 0;
  String names = lic.getString("names", "");
  int at = 0;
  while (at < (int)names.length() && nUnlocked < 8) {
    int e = names.indexOf('\n', at);
    if (e < 0) e = names.length();
    if (e > at) unlocked[nUnlocked++] = names.substring(at, e);
    at = e + 1;
  }
}
void addName(const String &nm) {
  for (int i = 0; i < nUnlocked; i++) if (unlocked[i] == nm) return;
  String names = lic.getString("names", "");
  names = nm + "\n" + names;
  if (names.length() > 900) names = names.substring(0, 900);
  lic.putString("names", names);
  loadList();
}

String formEnc(const String &s) {
  String o;
  const char *hx = "0123456789ABCDEF";
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_' || c == '.' || c == '~') o += c;
    else { o += '%'; o += hx[(c >> 4) & 15]; o += hx[c & 15]; }
  }
  return o;
}
// the text of one JSON field, enough for Gumroad's flat answer
String field(const String &js, const char *name) {
  String k = String("\"") + name + "\":";
  int i = js.indexOf(k);
  if (i < 0) return "";
  i += k.length();
  while (i < (int)js.length() && js[i] == ' ') i++;
  if (i < (int)js.length() && js[i] == '"') {
    int e = i + 1;
    while (e < (int)js.length() && !(js[e] == '"' && js[e - 1] != '\\')) e++;
    return js.substring(i + 1, e);
  }
  int e = i;
  while (e < (int)js.length() && js[e] != ',' && js[e] != '}') e++;
  return js.substring(i, e);
}

void reply(const String &s, uint16_t color) {
  Serial.println(s);
  status = s;
  statusColor = color;
}

bool wifiUp() {
  if (WiFi.status() == WL_CONNECTED) return true;
  String ssid = lic.getString("wssid", "");
  if (!ssid.length()) return false;
  status = "Joining " + ssid;
  statusColor = C_SOFT;
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), lic.getString("wpass", "").c_str());
  uint32_t t = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t < 20000) delay(100);
  return WiFi.status() == WL_CONNECTED;
}

void checkKey(const String &pid, const String &key) {
  char kk[12], kn[12];
  licKey('k', pid.c_str(), kk);
  licKey('n', pid.c_str(), kn);
  if (!wifiUp()) { reply("KEY NO the deck could not join the Wi-Fi network", C_BAD); return; }
  bool mine = lic.getString(kk, "") == key;  // this deck already holds this key
  status = "Checking the key";
  statusColor = C_BLUE;
  WiFiClientSecure tls;
  tls.setInsecure();
  HTTPClient http;
  http.setTimeout(15000);
  if (!http.begin(tls, "https://api.gumroad.com/v2/licenses/verify")) { reply("KEY NO the deck could not reach Gumroad", C_BAD); return; }
  http.addHeader("Content-Type", "application/x-www-form-urlencoded");
  String body = "product_id=" + formEnc(pid) + "&license_key=" + formEnc(key) + "&increment_uses_count=" + (mine ? "false" : "true");
  int code = http.POST(body);
  String js = code > 0 ? http.getString() : "";
  http.end();
  if (code <= 0) { reply("KEY NO the deck could not reach Gumroad", C_BAD); return; }
  if (field(js, "success") != "true") { reply("KEY NO Gumroad does not know that key for this game", C_BAD); return; }
  if (field(js, "refunded") == "true" || field(js, "disputed") == "true" || field(js, "chargebacked") == "true") {
    reply("KEY NO that purchase was refunded", C_BAD);
    return;
  }
  long uses = field(js, "uses").toInt();
  if (!mine && uses > KEY_USES) { reply("KEY NO that key already unlocked another deck", C_BAD); return; }
  String nm = field(js, "product_name");
  if (!nm.length()) nm = "your game";
  lic.putString(kk, key);
  lic.putString(kn, nm);
  addName(nm);
  reply("KEY OK " + nm, C_GOOD);
}

String inLine;
void serialPoll() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c != '\n') { if (inLine.length() < 300) inLine += c; continue; }
    String ln = inLine;
    inLine = "";
    int tab = ln.indexOf('\t');
    if (ln.startsWith("WIFI ") && tab > 5) {
      lic.putString("wssid", ln.substring(5, tab));
      lic.putString("wpass", ln.substring(tab + 1));
      WiFi.disconnect();
      reply("WIFI SAVED", C_SOFT);
    } else if (ln.startsWith("KEY ") && tab > 4) {
      String pid = ln.substring(4, tab), key = ln.substring(tab + 1);
      pid.trim();
      key.trim();
      if (!pid.length() || !key.length()) reply("KEY NO the key is blank", C_BAD);
      else checkKey(pid, key);
    } else if (ln == "HELLO") {
      Serial.println("KEYRING READY");
    }
  }
}

// ---------- screen ----------
struct Btn { int x, y, w, h; };
Btn bMenu = { 36, 268, 100, 40 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

void wrapText(const String &s, int x, int y, int w, uint16_t color) {
  cv->setTextColor(color);
  cv->setTextSize(1);
  int per = w / 6, at = 0;
  while (at < (int)s.length()) {
    int n = min(per, (int)s.length() - at);
    if (at + n < (int)s.length()) { int sp = s.lastIndexOf(' ', at + n); if (sp > at) n = sp - at; }
    cv->setCursor(x, y);
    cv->print(s.substring(at, at + n));
    y += 12;
    at += n;
    while (at < (int)s.length() && s[at] == ' ') at++;
  }
}

void draw() {
  cv->fillScreen(C_BG);
  cv->fillRect(0, 0, SW, 52, C_BLUE);
  cv->setTextColor(0xFFFF);
  cv->setTextSize(2);
  cv->setCursor(38, 18);
  cv->print("KEY RING");
  wrapText(status, 10, 66, SW - 20, statusColor);
  cv->setTextColor(C_INK);
  cv->setTextSize(1);
  cv->setCursor(10, 116);
  cv->print("UNLOCKED ON THIS DECK");
  cv->drawFastHLine(10, 128, SW - 20, C_BLUE);
  if (!nUnlocked) wrapText("Nothing yet.", 10, 136, SW - 20, C_SOFT);
  for (int i = 0; i < nUnlocked; i++) wrapText(unlocked[i], 10, 136 + i * 16, SW - 20, C_INK);
  if (onDeck) {
    cv->fillRoundRect(bMenu.x, bMenu.y, bMenu.w, bMenu.h, 10, C_BLUE);
    cv->setTextColor(0xFFFF);
    cv->setTextSize(2);
    cv->setCursor(bMenu.x + 26, bMenu.y + 13);
    cv->print("MENU");
  }
}

// ---------- deck ----------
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
  lic.begin("ddlic", false);
  loadList();
  Serial.println("KEYRING READY");
}

bool wasDown = false;
uint32_t lastFrame = 0;
void loop() {
  serialPoll();
  uint32_t now = millis();
  if (now - lastFrame < 40) { delay(1); return; }
  lastFrame = now;
  touchRead();
  deckPoll();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;
  if (tap && onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
  draw();
  cv->flush();
}
