// PURPLE EDIT
// Dick Print for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Business cards on the spot: swipe to a card, tap PRINT, and a Kodak Mini 2 Retro prints it. No phone, no internet.
//
// Runs two ways from the same source:
//   on a Dick Deck, in the big slot, with the cards on the memory card in /cards
//   on its own on the same board, with the cards in the chip, or on a memory card when one is in
//
// Each card is two files the Dick Print page makes: NAME.jpg, 640 by 1024 and ready for the printer,
// and NAME.pic, the 125 by 200 picture shown here (16 bit color, low byte first).
//
// Lines from the page over USB at 115200:
//   HELLO                                   DICKPRINT READY <cards> <CARD, CHIP or NONE>
//   LIST                                    CARD <bytes> <name> for each, then END
//   PUT <jpg bytes> <pic bytes> <crc> <name>  GO, then +<bytes so far> after each 1024, then SAVED <name> or NO <reason>
//   DEL <name>                              GONE <name> or NO <reason>
// Back to the Dick Deck menu: MENU, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <dirent.h>
#include <sys/stat.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_rom_crc.h>
#ifndef __wasm__
#include <LittleFS.h>
#endif
#include "deck_font.h"
#include "jd9853.h"
#include "dp_types.h"
#include "printer.h"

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

#define PW 125
#define PH 200
#define PIC_BYTES (PW * PH * 2)
#define MAX_CARDS 40
#define MAX_JPG 900000

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;
uint16_t *fb = nullptr;
Preferences prefs;
bool onDeck = false;

static inline uint16_t hex(uint32_t c) { return ((c >> 8) & 0xF800) | ((c >> 5) & 0x07E0) | ((c >> 3) & 0x1F); }
#define C_BG hex(0xFFF8F0)
#define C_INK hex(0x1E1E28)
#define C_SOFT hex(0x786E6E)
#define C_RED hex(0xE84828)
#define C_LINE hex(0xEBDCCD)
#define C_ORANGE hex(0xFFAA3C)
#define C_WHITE 0xFFFF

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
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

// ---------- text, in the deck's own letters ----------
int textW(const Font &f, const char *s, int n = 999) {
  int w = 0;
  for (; *s && n > 0; s++, n--) if (*s >= 32 && *s < 127) w += f.g[*s - 32].adv;
  return w;
}
uint16_t mixc(uint16_t a, uint16_t b, int t) {
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  return ((ar + (((br - ar) * t) >> 4)) << 11) | ((ag + (((bg - ag) * t) >> 4)) << 5) | (ab + (((bb - ab) * t) >> 4));
}
void text(const Font &f, const char *s, int x, int y, uint16_t c, int n = 999) {
  for (; *s && n > 0; s++, n--) {
    if (*s < 32 || *s >= 127) continue;
    const Glyph &g = f.g[*s - 32];
    const uint8_t *b = f.bits + g.off;
    int i = 0;
    for (int j = 0; j < g.h; j++) for (int q = 0; q < g.w; q++, i++) {
      int a = (i & 1) ? b[i >> 1] & 15 : b[i >> 1] >> 4, X = x + g.xo + q, Y = y + g.yo + j;
      if (!a || (unsigned)X >= SW || (unsigned)Y >= SH) continue;
      uint16_t &d = fb[Y * SW + X];
      d = a == 15 ? c : mixc(d, c, a + 1);
    }
    x += g.adv;
  }
}
void textMid(const Font &f, const char *s, int cx, int y, uint16_t c) { text(f, s, cx - textW(f, s) / 2, y, c); }
int textWrap(const Font &f, const char *s, int y, int w, int lh, uint16_t c) {
  int y0 = y;
  while (*s) {
    while (*s == ' ') s++;
    int n = 0, last = 0, wid = 0;
    while (s[n]) {
      wid += f.g[constrain((int)s[n], 32, 126) - 32].adv;
      if (wid > w) break;
      n++;
      if (!s[n] || s[n] == ' ') last = n;
    }
    if (!last) last = n > 0 ? n : 1;
    text(f, s, (SW - textW(f, s, last)) / 2, y, c, last);
    s += last;
    y += lh;
    while (*s == ' ') s++;
  }
  return y - y0;
}

// ---------- the cards ----------
CardFile cards[MAX_CARDS];
int nCards = 0, sel = 0, copies = 1;
char base[16] = "";
const char *store = "NONE";

void findStore() {
  base[0] = 0;
  store = "NONE";
  SD.end();
  bool sd = SD.begin(PIN_SD_CS, SPI, 20000000, "/sd", 5, false);
  if (!sd) { SD.end(); sd = SD.begin(PIN_SD_CS, SPI, 4000000, "/sd", 5, false); }
  if (sd) { strcpy(base, "/sd/cards"); store = "CARD"; }
#ifndef __wasm__
  else {
    SD.end();
    if (esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "cards") && LittleFS.begin(true, "/chip", 5, "cards")) { strcpy(base, "/chip/cards"); store = "CHIP"; }
  }
#endif
  if (base[0]) mkdir(base, 0777);
}
void pathOf(const char *name, const char *ext, char *out, size_t cap) { snprintf(out, cap, "%s/%s.%s", base, name, ext); }

void loadCards() {
  char keep[25] = "";
  if (nCards) strcpy(keep, cards[sel].name);
  else { String s = prefs.getString("last", ""); strncpy(keep, s.c_str(), 24); keep[24] = 0; }
  nCards = 0;
  DIR *d = base[0] ? opendir(base) : nullptr;
  if (d) {
    struct dirent *e;
    while ((e = readdir(d)) && nCards < MAX_CARDS) {
      int n = strlen(e->d_name);
      if (e->d_type == DT_DIR || e->d_name[0] == '.' || n < 5 || n > 28 || strcasecmp(e->d_name + n - 4, ".jpg") != 0) continue;
      CardFile c;
      memcpy(c.name, e->d_name, n - 4);
      c.name[n - 4] = 0;
      int at = nCards++;
      while (at > 0 && strcasecmp(cards[at - 1].name, c.name) > 0) { cards[at] = cards[at - 1]; at--; }
      cards[at] = c;
    }
    closedir(d);
  }
  sel = 0;
  for (int i = 0; i < nCards; i++) {
    char p[64];
    struct stat st;
    pathOf(cards[i].name, "jpg", p, sizeof(p));
    cards[i].size = stat(p, &st) == 0 ? st.st_size : 0;
    if (strcmp(cards[i].name, keep) == 0) sel = i;
  }
}

// ---------- screens ----------
enum { V_LIST, V_NOTE };
int view = V_LIST;
bool dirty = true;
bool noteGood = false;
int slide = 0;
Btn bMenu = { 0, 0, 58, 30 }, bCopies = { 6, 270, 48, 44 }, bPrint = { 60, 270, 106, 44 }, bWide = { 6, 270, 160, 44 };

void button(const Btn &b, const char *s, uint16_t fill, uint16_t ink, uint16_t edge) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 11, fill);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 11, edge);
  textMid(F_M, s, b.x + b.w / 2, b.y + (b.h - F_M.lh) / 2, ink);
}
void header(const char *right, bool menu = false) {
  cv->fillScreen(C_BG);
  cv->fillRect(0, 0, SW, 30, C_WHITE);
  cv->fillRect(0, 29, SW, 2, C_ORANGE);
  if (menu) text(F_S, "< MENU", 7, 10, C_RED);
  else text(F_S, "DICK PRINT", 7, 10, C_RED);
  text(F_S, right, SW - 7 - textW(F_S, right), 10, C_SOFT);
}
// the picture comes off the card one row at a time, so it never needs memory of its own
bool drawPic(int i, int x0, int y0) {
  char p[64];
  pathOf(cards[i].name, "pic", p, sizeof(p));
  FILE *f = fopen(p, "rb");
  cv->fillRect(x0 - 2, y0 - 2, PW + 4, PH + 4, C_LINE);
  cv->fillRect(x0, y0, PW, PH, C_WHITE);
  if (!f) { textMid(F_S, "No picture", x0 + PW / 2, y0 + 92, C_SOFT); return false; }
  static uint16_t row[PW];
  for (int y = 0; y < PH && fread(row, 2, PW, f) == PW; y++)
    for (int x = 0; x < PW; x++) if ((unsigned)(x0 + x) < SW) fb[(y0 + y) * SW + x0 + x] = row[x];
  fclose(f);
  return true;
}
void arrow(int x, int y, int dir, uint16_t c) { cv->fillTriangle(x + dir * 5, y, x - dir * 4, y - 9, x - dir * 4, y + 9, c); }

void drawList() {
  char b[16] = "";
  if (nCards) snprintf(b, sizeof(b), "%d of %d", sel + 1, nCards);
  header(b, onDeck);
  if (!nCards) {
    if (!base[0]) {
      textWrap(F_M, "No memory card", 104, 150, 22, C_INK);
      textWrap(F_S, "Your business cards live on it. Put one in, then tap here.", 160, 144, 16, C_SOFT);
    } else {
      textWrap(F_M, "No business cards yet", 104, 150, 22, C_INK);
      textWrap(F_S, "Leave this open, plug in the USB cable, and load them from the Dick Print page.", 160, 144, 16, C_SOFT);
    }
    return;
  }
  int x0 = (SW - PW) / 2 + slide;
  drawPic(sel, x0, 38);
  if (nCards > 1 && !slide) { arrow(11, 138, -1, C_RED); arrow(SW - 12, 138, 1, C_RED); }
  textMid(F_S, cards[sel].name, SW / 2, 249, C_INK);
  snprintf(b, sizeof(b), "x%d", copies);
  button(bCopies, b, C_WHITE, C_RED, C_RED);
  button(bPrint, "PRINT", C_RED, C_WHITE, C_RED);
}

static const char *QUIPS[] = {
  "Small card. Big energy.", "Stall. Compliment their shoes.", "It's not small, it's pocket size.", "Fresh off the deck.",
  "Tell them it's artisanal.", "Good things come in inches.", "Yes, it always takes this long.", "Hold eye contact."
};
int stepNow = -1, valNow = -1, quip = 0;
uint32_t stepDrawn = 0, quipAt = 0;
bool tapWas = false;

void drawPrinting(int step, int value) {
  header("");
  static const char *PASS[4] = { "Yellow", "Magenta", "Cyan", "Clear coat" };
  char big[28], small[40] = "";
  int prog = 0;   // out of 1000
  bool stop = false;
  switch (step) {
    case P_LOOK: strcpy(big, "Finding printer"); strcpy(small, "Is the printer on?"); stop = true; break;
    case P_JOIN: strcpy(big, "Found it"); break;
    case P_HOT: strcpy(big, "Too hot"); strcpy(small, "Letting it cool down"); stop = true; break;
    case P_SEND: snprintf(big, sizeof(big), "Sending %d%%", value / 10); prog = value * 200 / 1000; stop = true; break;
    case P_START: strcpy(big, "Warming up"); prog = 200; break;
    default:
      strcpy(big, PASS[value & 3]);
      prog = 200 + 800 * (value + 1) / (copies * 4 + 1);
      if (copies > 1) snprintf(small, sizeof(small), "Card %d of %d", min(value / 4 + 1, copies), copies);
  }
  // a little printer with the card sliding out of it
  int t = millis() / 40, out = step >= P_START ? 26 + abs((t % 80) - 40) : 0;
  cv->fillRoundRect(46, 62, 80, 58, 10, C_ORANGE);
  cv->drawRoundRect(46, 62, 80, 58, 10, C_RED);
  cv->fillRect(58, 108, 56, 5, C_INK);
  if (out) { cv->fillRect(62, 111, 48, out, C_WHITE); cv->drawRect(62, 111, 48, out, C_RED); }
  cv->fillCircle(110, 76, 4, (t / 8) & 1 ? hex(0x3F86EA) : C_WHITE);
  textMid(F_M, big, SW / 2, 192, C_INK);
  if (small[0]) textMid(F_S, small, SW / 2, 215, C_SOFT);
  cv->drawRoundRect(16, 232, 140, 10, 5, C_LINE);
  if (prog > 40) cv->fillRoundRect(16, 232, 140 * prog / 1000, 10, 5, C_RED);
  if (stop) button(bWide, "CANCEL", C_WHITE, C_RED, C_RED);
  else textWrap(F_S, QUIPS[quip], 276, 150, 16, C_SOFT);
}

uint32_t bootHeldSince = 0;
void toMenu() { cv->fillScreen(C_WHITE); cv->flush(); delay(100); ESP.restart(); }
void deckPoll() {
  if (!onDeck) return;
  if (digitalRead(PIN_BOOT) == LOW) {
    if (bootHeldSince == 0) bootHeldSince = millis();
    else if (millis() - bootHeldSince > 3000) toMenu();
  } else bootHeldSince = 0;
}

// called all through a print. The picture is only redrawn a few times a second so the radio gets the time
bool uiTick(int step, int value) {
  uint32_t now = millis();
  bool keep = true;
  touchRead();
  deckPoll();
  bool can = step == P_LOOK || step == P_HOT || step == P_SEND;
  if (touchDown && !tapWas && can && inBtn(bWide, touchX, touchY)) keep = false;
  tapWas = touchDown;
  if (now - quipAt > 9000) { quipAt = now; quip = (quip + 1) % 8; }
  if (step != stepNow || now - stepDrawn > (step == P_SEND ? 400 : 120)) {
    stepNow = step; valNow = value; stepDrawn = now;
    drawPrinting(step, value);
    cv->flush();
  }
  return keep;
}

void note(const char *a, const char *b, bool good) { pWhy = a; pWhat = b; noteGood = good; view = V_NOTE; dirty = true; }
void drawNote() {
  header("");
  uint16_t c = noteGood ? hex(0x2F9E5A) : C_RED;
  cv->fillCircle(SW / 2, 82, 28, c);
  if (noteGood) for (int i = -2; i <= 2; i++) { cv->drawLine(73, 82 + i, 82, 91 + i, C_WHITE); cv->drawLine(82, 91 + i, 100, 72 + i, C_WHITE); }
  else { cv->fillRect(83, 66, 6, 20, C_WHITE); cv->fillRect(83, 91, 6, 6, C_WHITE); }
  int h = textWrap(F_M, pWhy, 126, 160, 21, C_INK);
  textWrap(F_S, pWhat, 134 + h, 154, 16, C_SOFT);
  button(bWide, "OK", C_RED, C_WHITE, C_RED);
}

void doPrint() {
  char p[64];
  pathOf(cards[sel].name, "jpg", p, sizeof(p));
  FILE *f = fopen(p, "rb");
  uint8_t head[2] = { 0, 0 };
  if (!f || cards[sel].size < 1000 || fread(head, 1, 2, f) != 2 || head[0] != 0xFF || head[1] != 0xD8) {
    if (f) fclose(f);
    note("That card will not open", "Load it again from the Dick Print page.", false);
    return;
  }
  rewind(f);
  prefs.putString("last", cards[sel].name);
  stepNow = -1;
  tapWas = true;
  quip = esp_random() % 8;
  quipAt = millis();
  bool ok = printerRun(f, cards[sel].size, copies);
  fclose(f);
  if (ok) note(copies > 1 ? "Cards are ready" : "Card is ready", "Snap off the white strip and hand it over.", true);
  else note(pWhy, pWhat, false);
  copies = 1;
}

// ---------- the page, over USB ----------
String inLine;
bool safeName(const char *s) {
  int n = strlen(s);
  if (n < 1 || n > 24 || s[0] == ' ' || s[n - 1] == ' ') return false;
  for (int i = 0; i < n; i++) if (!isalnum((unsigned char)s[i]) && s[i] != ' ' && s[i] != '-' && s[i] != '_') return false;
  return true;
}
void takeCard(uint32_t jpg, uint32_t pic, uint32_t crc, const char *name) {
  if (!base[0]) { Serial.println("NO there is no memory card in"); return; }
  if (!safeName(name) || jpg < 1000 || jpg > MAX_JPG || pic != PIC_BYTES) { Serial.println("NO that card is not the right shape"); return; }
  bool have = false;
  for (int i = 0; i < nCards; i++) if (strcasecmp(cards[i].name, name) == 0) have = true;
  if (!have && nCards >= MAX_CARDS) { Serial.println("NO the list is full"); return; }
  header("");
  textMid(F_M, "Loading card", SW / 2, 140, C_INK);
  textMid(F_S, name, SW / 2, 168, C_SOFT);
  cv->flush();
  // written beside the old one first, so a pulled cable never ruins a card that worked
  char tj[64], tp[64], p[64];
  pathOf("new", "tmj", tj, sizeof(tj));
  pathOf("new", "tmp", tp, sizeof(tp));
  FILE *f = fopen(tj, "wb");
  const char *why = f ? nullptr : "the card would not take it";
  uint32_t got = 0, total = jpg + pic, sum = 0, last = millis();
  static uint8_t buf[1024];
  int n = 0;
  if (!why) Serial.println("GO");
  while (!why && got < total) {
    while (Serial.available() && n < 1024 && got + n < total) { buf[n++] = Serial.read(); last = millis(); }
    if (n == 1024 || got + n == total) {
      sum = esp_rom_crc32_le(sum, buf, n);
      int a = got < jpg ? min((uint32_t)n, jpg - got) : 0;
      if (a && (int)fwrite(buf, 1, a, f) != a) why = "there is no room left";
      if (!why && got < jpg && got + n >= jpg) { fclose(f); f = fopen(tp, "wb"); if (!f) why = "the card would not take it"; }
      if (!why && n > a && (int)fwrite(buf + a, 1, n - a, f) != n - a) why = "there is no room left";
      got += n;
      n = 0;
      if (!why) Serial.printf("+%lu\n", (unsigned long)got);
    } else if (millis() - last > 6000) why = "the cable went quiet";
    else delay(1);
  }
  if (f && fclose(f) != 0 && !why) why = "there is no room left";
  if (!why && sum != crc) why = "it got scrambled on the way, try again";
  if (!why) {
    pathOf(name, "jpg", p, sizeof(p)); remove(p); if (rename(tj, p) != 0) why = "the card would not take it";
    pathOf(name, "pic", p, sizeof(p)); remove(p); if (rename(tp, p) != 0) why = "the card would not take it";
  }
  remove(tj); remove(tp);
  loadCards();
  if (!why) for (int i = 0; i < nCards; i++) if (strcasecmp(cards[i].name, name) == 0) sel = i;
  view = V_LIST;
  dirty = true;
  if (why) Serial.printf("NO %s\n", why); else Serial.printf("SAVED %s\n", name);
}
void serialPoll() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c != '\n') { if (inLine.length() < 100) inLine += c; continue; }
    String ln = inLine;
    inLine = "";
    if (ln == "HELLO") Serial.printf("DICKPRINT READY %d %s\n", nCards, store);
    else if (ln == "LIST") { for (int i = 0; i < nCards; i++) Serial.printf("CARD %lu %s\n", (unsigned long)cards[i].size, cards[i].name); Serial.println("END"); }
    else if (ln.startsWith("PUT ")) {
      unsigned long j = 0, p = 0, k = 0;
      int at = 0;
      if (sscanf(ln.c_str(), "PUT %lu %lu %lx %n", &j, &p, &k, &at) == 3 && at) takeCard(j, p, k, ln.c_str() + at);
      else Serial.println("NO that did not make sense");
    } else if (ln.startsWith("DEL ")) {
      String nm = ln.substring(4);
      char p[64];
      int hit = -1;
      for (int i = 0; i < nCards; i++) if (strcmp(cards[i].name, nm.c_str()) == 0) hit = i;
      if (hit < 0) { Serial.println("NO that card is not here"); continue; }
      pathOf(nm.c_str(), "jpg", p, sizeof(p)); remove(p);
      pathOf(nm.c_str(), "pic", p, sizeof(p)); remove(p);
      loadCards();
      view = V_LIST;
      dirty = true;
      Serial.printf("GONE %s\n", nm.c_str());
    }
  }
}

// ---------- deck ----------
void deckInit() {
  const esp_partition_t *fac = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
  const esp_partition_t *run = esp_ota_get_running_partition();
  if (!fac || !run || run == fac) return;
  onDeck = true;
  if (esp_ota_get_boot_partition() != fac) esp_ota_set_boot_partition(fac);
}

void setup() {
#ifndef __wasm__
  Serial.setRxBufferSize(4096);   // a whole piece of a card fits while the last one is being written
#endif
  Serial.begin(115200);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  // screen and memory card share one set of wires, so both go through the same SPI driver
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, -1);
  bus = new Arduino_HWSPI(PIN_DC, PIN_CS, PIN_SCK, PIN_MOSI, PIN_MISO, &SPI, true);
  panel = new Arduino_ST7789(bus, PIN_RST, 0, false, SW, SH, 34, 0, 34, 0);
  panel->begin(40000000);
  jd9853Init(bus);
  panel->setRotation(0);
  cv = new Arduino_Canvas(SW, SH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  fb = cv->getFramebuffer();
  deckInit();
  cv->fillScreen(C_BG);
  textMid(F_M, "DICK PRINT", SW / 2, 150, C_RED);
  cv->flush();
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);
  touchInit();
  prefs.begin("dickprint", false);
  findStore();
  loadCards();
  Serial.printf("DICKPRINT READY %d %s\n", nCards, store);
}

bool wasDown = false, moved = false;
int downX = 0, downY = 0;
uint32_t lastFrame = 0;
void loop() {
  serialPoll();
  uint32_t now = millis();
  if (now - lastFrame < 25) { delay(1); return; }
  lastFrame = now;
  touchRead();
  deckPoll();
  if (touchDown && !wasDown) { downX = touchX; downY = touchY; moved = false; }
  bool swiping = touchDown && view == V_LIST && nCards > 1 && downY > 34 && downY < 262;
  int dx = touchX - downX;
  if (swiping && abs(dx) > 9) moved = true;
  int want = swiping && moved ? constrain(dx, -120, 120) : 0;
  bool up = !touchDown && wasDown;
  wasDown = touchDown;
  if (want != slide) { slide = want; dirty = true; }
  if (up) {
    int turn = 0;
    if (view == V_NOTE) { if (inBtn(bWide, downX, downY)) { view = V_LIST; dirty = true; } }
    else if (moved) turn = dx < -30 ? 1 : dx > 30 ? -1 : 0;
    else if (onDeck && inBtn(bMenu, downX, downY)) toMenu();
    else if (!nCards) { findStore(); loadCards(); dirty = true; }
    else if (inBtn(bCopies, downX, downY)) { copies = copies % 5 + 1; dirty = true; }
    else if (inBtn(bPrint, downX, downY)) doPrint();
    else if (downY > 34 && downY < 262) turn = downX < 36 ? -1 : downX > SW - 36 ? 1 : 0;
    if (turn && nCards > 1) { sel = (sel + turn + nCards) % nCards; dirty = true; }
    moved = false;
  }
  if (dirty) {
    dirty = false;
    if (view == V_LIST) drawList(); else drawNote();
    cv->flush();
  }
}
