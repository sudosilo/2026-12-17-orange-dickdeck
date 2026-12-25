// Termbeat for the Dick Deck
// ORANGE PHONE EDIT
// A wall of fake terminals that all type on the same beat. Every screen shows its own skin and its own words.
// The same program runs on both boards. A touch board (Waveshare ESP32-C6-Touch-LCD-1.47, the Dick Deck) can tap
// the beat. A plain board (Waveshare ESP32-C6-LCD-1.47) follows. The board type is found at boot.
// The beat comes from tapping any deck, or from the Termbeat page playing a song with any one board on the USB cable.
// The deck that got the beat leads and tells the rest over ESP-NOW, so no router is needed. Between packets each
// screen keeps time by itself, so a lost packet does not drop a beat.
// Cable talk, one line each. Page to deck: "TB1 B 0" to "TB1 B 9", a beat and how hard it hit. Deck to page: "TB1 HI".
// Back to the Dick Deck menu: MENU, RESET, or hold BOOT for three seconds. A short press on BOOT changes the skin.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_wifi.h>
#include <esp_event.h>
#include <esp_now.h>
#include <esp_mac.h>
#include "tb_types.h"
#include "tb_words.h"
#include "jd9853.h"

#define SW 172
#define SH 320

// touch board pins
#define T_SCK 1
#define T_MOSI 2
#define T_CS 14
#define T_DC 15
#define T_RST 22
#define T_BL 23
#define T_SDA 18
#define T_SCL 19
#define T_TP_RST 20
#define T_TP_INT 21
// plain board pins
#define P_SCK 7
#define P_MOSI 6
#define P_CS 14
#define P_DC 15
#define P_RST 21
#define P_BL 22

#define PIN_SD_CS 4
#define PIN_BOOT 9
#define TOUCH_ADDR 0x63
#define RADIO_CH 1

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;
Preferences prefs;
bool touchBoard = false;
bool onDeck = false;

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static inline uint16_t hex(uint32_t c) { return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF); }
#define C_BG hex(0xF7F9FA)
#define C_CARD 0xFFFF
#define C_INK hex(0x16202B)
#define C_SOFT hex(0x56646F)
#define C_ORANGE hex(0xE8842A)

// ---------- touch ----------
volatile bool touchIrq = false;
bool touchDown = false;
int touchX = 0, touchY = 0;
uint32_t lastTouchMs = 0, lastTouchPoll = 0;
void IRAM_ATTR onTouchIrq() { touchIrq = true; }

void touchInit() {
  pinMode(T_TP_RST, OUTPUT);
  digitalWrite(T_TP_RST, LOW);
  delay(200);
  digitalWrite(T_TP_RST, HIGH);
  delay(300);
  pinMode(T_TP_INT, INPUT_PULLUP);
  attachInterrupt(T_TP_INT, onTouchIrq, FALLING);
}

void touchRead() {
  if (!touchBoard) return;
  uint32_t now = millis();
  if (touchIrq || digitalRead(T_TP_INT) == LOW || now - lastTouchPoll > 25) {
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
  if (touchDown && now - lastTouchMs > 150) touchDown = false;
}

// ---------- which board is this ----------
bool i2cAnswers(uint8_t addr) { Wire.beginTransmission(addr); return Wire.endTransmission() == 0; }
uint8_t i2cReadReg(uint8_t addr, uint8_t reg) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom((uint16_t)addr, (size_t)1, true) != 1) return 0;
  return Wire.read();
}
// The touch board is only picked when its motion sensor answers with its real chip id.
void detectBoard() {
  pinMode(T_SDA, INPUT_PULLUP);
  pinMode(T_SCL, INPUT_PULLUP);
  delay(5);
  if (digitalRead(T_SDA) != HIGH || digitalRead(T_SCL) != HIGH) return;
  Wire.begin(T_SDA, T_SCL);
  Wire.setClock(100000);
  bool floating = i2cAnswers(0x10) || i2cAnswers(0x77);
  if (floating || (i2cReadReg(0x6B, 0x00) != 0x05 && i2cReadReg(0x6A, 0x00) != 0x05)) { Wire.end(); return; }
  touchBoard = true;
  Wire.setClock(400000);
}

void screenInit() {
  // the memory card shares the screen's wires, so keep it off the bus
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  if (touchBoard) {
    bus = new Arduino_ESP32SPI(T_DC, T_CS, T_SCK, T_MOSI, GFX_NOT_DEFINED);
    panel = new Arduino_ST7789(bus, T_RST, 0, false, SW, SH, 34, 0, 34, 0);
    panel->begin(40000000);
    jd9853Init(bus);
    panel->setRotation(0);
  } else {
    bus = new Arduino_ESP32SPI(P_DC, P_CS, P_SCK, P_MOSI, GFX_NOT_DEFINED);
    panel = new Arduino_ST7789(bus, P_RST, 0, true, SW, SH, 34, 0, 34, 0);
    panel->begin(40000000);
  }
  int bl = touchBoard ? T_BL : P_BL;
  pinMode(bl, OUTPUT);
  digitalWrite(bl, HIGH);
  cv = new Arduino_Canvas(SW, SH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
}

// ---------- radio ----------
uint32_t myId = 0;
bool radioOk = false;
static const uint8_t EVERYONE[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
#define QLEN 16
Pkt inbox[QLEN];
volatile uint8_t inHead = 0, inTail = 0;

void onAir(const esp_now_recv_info_t *info, const uint8_t *d, int len) {
  if (len < 8 || len > (int)sizeof(inbox[0].d) || d[0] != 'T' || d[1] != 'B' || d[2] != '1') return;
  uint8_t next = (inHead + 1) % QLEN;
  if (next == inTail) return;
  inbox[inHead].len = len;
  inbox[inHead].at = millis();
  memcpy(inbox[inHead].d, d, len);
  inHead = next;
}
void radioInit() {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  myId = ((uint32_t)mac[3] << 16) | (mac[4] << 8) | mac[5];
  if (myId == 0) myId = 1;
  esp_event_loop_create_default();
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  if (esp_wifi_init(&cfg) != ESP_OK) return;
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  esp_wifi_set_mode(WIFI_MODE_STA);
  if (esp_wifi_start() != ESP_OK) return;
  esp_wifi_set_ps(WIFI_PS_NONE);
  esp_wifi_set_channel(RADIO_CH, WIFI_SECOND_CHAN_NONE);
  if (esp_now_init() != ESP_OK) return;
  esp_now_register_recv_cb(onAir);
  esp_now_peer_info_t peer;
  memset(&peer, 0, sizeof(peer));
  memcpy(peer.peer_addr, EVERYONE, 6);
  peer.channel = 0;
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  radioOk = esp_now_add_peer(&peer) == ESP_OK;
}
void airSend(const void *d, int n) { if (radioOk) esp_now_send(EVERYONE, (const uint8_t *)d, n); }

// ---------- the terminal ----------
#define TC 28                    // letters across
#define TR 17                    // lines down
#define BAR 18
enum { K_INK, K_SOFT, K_PROMPT, K_CMD };
char txt[TR][TC];
uint8_t ink[TR][TC];
int cx = 0, cy = 0;
uint8_t skin = 0, pinned = 0;
char cmd[64];
const Say *say = nullptr;
int typed = 0, lastSay = -1, promptRow = 0;
bool fresh = true;               // something changed, so draw again

void scrollUp() {
  memmove(txt[0], txt[1], sizeof(txt) - TC);
  memmove(ink[0], ink[1], sizeof(ink) - TC);
  memset(txt[TR - 1], ' ', TC);
  cy--;
  promptRow--;
}
void newLine() { cx = 0; if (++cy >= TR) scrollUp(); }
void put(char c, uint8_t k) {
  if (c == '\n') { newLine(); return; }
  if (cx >= TC) newLine();
  txt[cy][cx] = c;
  ink[cy][cx++] = k;
}
void putAll(const char *s, uint8_t k, bool digits) {
  for (; *s; s++) put(digits && *s == '@' ? '0' + esp_random() % 10 : *s, k);
}
void newCommand() {
  int n = 0, at = -1;
  for (int i = 0; i < NSAY; i++) if ((SAYS[i].skins >> skin & 1) && i != lastSay && esp_random() % ++n == 0) at = i;
  lastSay = at;
  say = &SAYS[at];
  int k = 0;
  for (const char *s = say->cmd; *s && k < (int)sizeof(cmd) - 1; s++) cmd[k++] = *s == '@' ? '0' + esp_random() % 10 : *s;
  cmd[k] = 0;
  typed = 0;
  if (cx > 0) newLine();
  promptRow = cy;
  putAll(SKINS[skin].prompt, K_PROMPT, false);
}
void typeSome(int n) {
  fresh = true;
  if (cmd[typed]) { while (n-- > 0 && cmd[typed]) put(cmd[typed++], K_CMD); return; }
  newLine();
  // the DOS batch file is the one answer with real @ signs in it
  putAll(say->out, K_SOFT, strncmp(say->out, "@ECHO", 5) != 0);
  newCommand();
}
void setSkin(uint8_t s) {
  skin = s;
  memset(txt, ' ', sizeof(txt));
  cx = cy = 0;
  lastSay = -1;
  newCommand();
  fresh = true;
}

// ---------- the beat, and who is leading it ----------
bool leading = false, live = false;
uint32_t leaderId = 0;
uint16_t epoch = 0, beatNo = 0, period = 0;
uint8_t power = 5;
uint32_t beatAt = 0, flashAt = 0, lastState = 0, lastHello = 0, lastIdle = 0;
bool lit = false;

bool quiet() { return !period && (!beatAt || millis() - beatAt > 1200); }
void hit() {
  if (period) power = beatNo % 4 == 0 ? 9 : 5;
  typeSome(3 + power);
  flashAt = millis();
  lit = true;
}
void beatSend() {
  BeatPkt p;
  memcpy(p.tag, "TB1", 3);
  p.type = PK_BEAT;
  p.id = myId;
  p.epoch = epoch;
  p.no = beatNo;
  uint32_t ago = millis() - beatAt;
  p.ago = !beatAt || ago > 60000 ? 60000 : ago;
  p.period = period;
  p.power = power;
  p.live = live;
  airSend(&p, sizeof(p));
  lastState = millis();
}
// nothing answers an ESP-NOW broadcast, so news goes out twice
void beatNews() { beatSend(); beatSend(); }
void takeLead() {
  if (leading) return;
  leading = true;
  epoch++;
  leaderId = myId;
}
// a beat that starts here, from a finger or from the cable
void beatHere(uint32_t at) { takeLead(); beatNo++; beatAt = at ? at : 1; beatNews(); hit(); }

void beatHeard(const BeatPkt &p, uint32_t at) {
  int16_t newer = (int16_t)(p.epoch - epoch);
  bool same = p.id == leaderId;
  if (leading ? !(newer > 0 || (newer == 0 && p.id > myId)) : !(same || newer > 0 || (newer == 0 && p.id > leaderId) || lost())) return;
  if (p.period && (p.period < 200 || p.period > 2500)) return;
  bool changed = !same || leading || p.epoch != epoch;
  leading = false;
  leaderId = p.id;
  epoch = p.epoch;
  if (period != p.period || live != (bool)p.live) fresh = true;
  period = p.period;
  live = p.live;
  int16_t ahead = (int16_t)(beatNo - p.no);
  lastState = millis();
  if (p.ago >= 60000) { beatNo = p.no; beatAt = 0; return; }
  uint32_t was = at - p.ago;
  if (!changed && ahead == 1 && period) { beatAt = was + period; return; }   // this screen got there a hair early
  bool isNew = changed || ahead != 0;
  beatNo = p.no;
  beatAt = was ? was : 1;
  if (isNew && p.ago < 150) { power = min((int)p.power, 9); hit(); }
}
bool lost() { return millis() - lastState > 1500; }

void keepTime() {
  uint32_t now = millis();
  if (period && beatAt) {
    uint32_t late = now - beatAt;
    if ((int32_t)late > 0 && late >= period) {
      uint16_t n = late / period;
      beatNo += n;
      beatAt += (uint32_t)n * period;
      if (leading) beatSend();
      hit();
    }
  }
  // with no beat, one letter at a time, like someone thinking
  if (quiet() && (int32_t)(now - lastIdle) > 260) { lastIdle = now + esp_random() % 260; typeSome(1); }
  if (lit && now - flashAt > 90) { lit = false; fresh = true; }
}

// ---------- the other screens ----------
Peer peers[MAX_PEERS];
int nPeers = 0;
bool isOn(const Peer &p) { return millis() - p.seen < 5000; }
int onCount() { int n = 1; for (int i = 0; i < nPeers; i++) if (isOn(peers[i])) n++; return n; }
void helloSend() {
  HelloPkt h;
  memcpy(h.tag, "TB1", 3);
  h.type = PK_HELLO;
  h.id = myId;
  h.skin = skin;
  h.pinned = pinned;
  airSend(&h, sizeof(h));
  lastHello = millis();
}
// two screens in the same skin: the one that was not picked by hand moves to one nobody is showing
void spreadOut(const HelloPkt &h) {
  if (pinned || h.skin != skin || !(h.pinned || h.id < myId)) return;
  uint16_t used = 0;
  for (int i = 0; i < nPeers; i++) if (isOn(peers[i])) used |= 1 << peers[i].skin;
  for (int s = 0; s < NSKIN; s++) if (!(used >> s & 1)) { setSkin(s); helloSend(); return; }
}
void pickSkin(int d) {
  setSkin((skin + d + NSKIN) % NSKIN);
  pinned = 1;
  prefs.putUChar("skin", skin);
  helloSend();
}
void hear() {
  while (inTail != inHead) {
    Pkt &k = inbox[inTail];
    if (k.d[3] == PK_BEAT && k.len == sizeof(BeatPkt)) {
      BeatPkt p;
      memcpy(&p, k.d, sizeof(p));
      beatHeard(p, k.at);
    } else if (k.d[3] == PK_HELLO && k.len == sizeof(HelloPkt)) {
      HelloPkt h;
      memcpy(&h, k.d, sizeof(h));
      int at = -1;
      for (int i = 0; i < nPeers; i++) if (peers[i].id == h.id) at = i;
      if (at < 0 && nPeers < MAX_PEERS) at = nPeers++;
      if (at < 0) for (int i = 0; i < nPeers; i++) if (at < 0 || peers[i].seen < peers[at].seen) at = i;
      if (h.skin < NSKIN) {
        peers[at].id = h.id;
        peers[at].seen = millis();
        peers[at].skin = h.skin;
        peers[at].pinned = h.pinned;
        spreadOut(h);
      } else if (at == nPeers - 1) nPeers--;
    }
    inTail = (inTail + 1) % QLEN;
  }
}
void talk() {
  uint32_t now = millis();
  if ((int32_t)(now - lastHello) > 1000) { helloSend(); lastHello -= esp_random() % 200; }
  if (leading && now - lastState > 120) beatSend();   // keeps late and restarted screens in step
}

// ---------- the cable ----------
char line[24];
int lineLen = 0;
uint32_t lastHi = 0;
void cablePoll() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') { if (lineLen < (int)sizeof(line) - 1) line[lineLen++] = c; continue; }
    line[lineLen] = 0;
    if (lineLen == 7 && strncmp(line, "TB1 B ", 6) == 0 && line[6] >= '0' && line[6] <= '9') {
      period = 0;
      live = true;
      power = line[6] - '0';
      beatHere(millis());
    }
    lineLen = 0;
  }
  if (millis() - lastHi > 1000) { lastHi = millis(); Serial.print("TB1 HI\n"); }
}

// ---------- drawing ----------
void textAt(const char *s, int x, int y, uint8_t size, uint16_t col) {
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor(x, y);
  cv->print(s);
}
void textC(const char *s, int y, uint8_t size, uint16_t col) { textAt(s, (SW - (int)strlen(s) * 6 * size + size) / 2, y, size, col); }
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, bool hot, uint8_t size = 1) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 6, hot ? C_ORANGE : C_CARD);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 6, C_INK);
  int w = strlen(b.label) * 6 * size - size;
  textAt(b.label, b.x + (b.w - w) / 2, b.y + (b.h - 7 * size) / 2, size, hot ? 0xFFFF : C_INK);
}

enum { PG_SETUP, PG_TERM };
uint8_t page = PG_TERM;
const Btn B_PREV = { 4, 78, 44, 44, "<" }, B_NEXT = { 124, 78, 44, 44, ">" };
const Btn B_SLOW = { 4, 146, 44, 44, "-" }, B_FAST = { 124, 146, 44, 44, "+" };
const Btn B_STOP = { 4, 198, 164, 30, "STOP THE BEAT" }, B_PLAY = { 4, 236, 164, 44, "PLAY" }, B_MENU = { 4, 288, 164, 28, "MENU" };

int bpm() { return period ? (60000 + period / 2) / period : 0; }
void drawSetup() {
  char b[28];
  cv->fillScreen(C_BG);
  textC("TERMBEAT", 8, 3, C_INK);
  int n = onCount();
  snprintf(b, sizeof(b), "%d SCREENS IN SYNC", n);
  textC(n == 1 ? "ONLY THIS DECK IS ON" : b, 40, 1, C_SOFT);
  textC("SKIN", 64, 1, C_SOFT);
  drawBtn(B_PREV, false, 2);
  drawBtn(B_NEXT, false, 2);
  textC(SKINS[skin].name, 96, 1, C_INK);
  textC("BEATS A MINUTE", 132, 1, C_SOFT);
  drawBtn(B_SLOW, false, 2);
  drawBtn(B_FAST, false, 2);
  bool song = live && !quiet();
  snprintf(b, sizeof(b), "%d", bpm());
  textC(song ? "SONG" : period ? b : "--", 158, 3, lit ? C_ORANGE : C_INK);
  drawBtn(B_STOP, false);
  drawBtn(B_PLAY, true, 2);
  if (onDeck) drawBtn(B_MENU, false);
}
void drawTerm() {
  const Skin &s = SKINS[skin];
  uint16_t paper = hex(s.paper), cols[4] = { hex(s.ink), hex(s.soft), hex(s.prompt_), hex(s.ink) }, beat = hex(s.beat);
  cv->fillScreen(paper);
  cv->fillRect(0, 0, SW, BAR, lit ? beat : hex(s.bar));
  uint16_t head = lit ? ((s.beat >> 8 & 0xFF) > 0x60 ? 0x0000 : 0xFFFF) : hex(s.ink);
  cv->fillCircle(9, 8, lit ? 5 : 3, lit ? head : beat);
  textAt("TERMBEAT", 20, 5, 1, head);
  char b[12];
  snprintf(b, sizeof(b), "%d", bpm());
  const char *r = !radioOk ? "NO RADIO" : period ? b : live && !quiet() ? "SONG" : touchBoard ? "TAP A BEAT" : "WAITING";
  textAt(r, SW - 5 - (int)strlen(r) * 6, 5, 1, head);
  cv->setTextSize(1, 2, 0);
  for (int y = 0; y < TR; y++) for (int x = 0; x < TC; x++) {
    if (txt[y][x] == ' ') continue;
    uint8_t k = ink[y][x];
    cv->setTextColor(lit && k == K_PROMPT && y >= promptRow ? beat : cols[k]);
    cv->setCursor(2 + x * 6, BAR + 5 + y * 17);
    cv->write(txt[y][x]);
  }
  int px = cx, py = cy;
  if (px >= TC) px = TC - 1;
  cv->fillRect(2 + px * 6, BAR + 5 + py * 17, 6, 15, lit ? beat : cols[K_PROMPT]);
}

// ---------- Dick Deck ----------
uint32_t bootHeldSince = 0;
void deckInit() {
  const esp_partition_t *fac = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
  const esp_partition_t *run = esp_ota_get_running_partition();
  if (!fac || !run || run == fac) return;
  // a plain screen has no menu to go back to, so it only counts as a deck when it has touch
  if (!touchBoard) return;
  onDeck = true;
  if (esp_ota_get_boot_partition() != fac) esp_ota_set_boot_partition(fac);
}
void toMenu() {
  cv->fillScreen(0xFFFF);
  cv->flush();
  delay(100);
  ESP.restart();
}
void bootPoll() {
  uint32_t now = millis();
  if (digitalRead(PIN_BOOT) == LOW) {
    if (bootHeldSince == 0) bootHeldSince = now ? now : 1;
    else if (onDeck && now - bootHeldSince > 3000) toMenu();
  } else if (bootHeldSince) {
    uint32_t held = now - bootHeldSince;
    bootHeldSince = 0;
    if (held > 30 && held < 800) pickSkin(1);
  }
}

// ---------- fingers ----------
bool wasDown = false, holding = false;
uint32_t downAt = 0, repeatAt = 0, lastTap = 0, setupSince = 0;
int tapGaps = 0, turning = 0;
float gapSum = 0;
uint16_t oldPeriod = 0;
uint32_t oldBeatAt = 0;
bool oldLive = false;

void tapBeat(uint32_t now) {
  uint32_t gap = now - lastTap;
  lastTap = now;
  // a tap far off the last few starts the count again
  if (gap < 250 || gap > 1500 || (tapGaps && fabsf(gap - gapSum / tapGaps) > gapSum / tapGaps * 0.35f)) { tapGaps = 0; gapSum = 0; }
  if (gap >= 250 && gap <= 1500) {
    if (tapGaps == 8) { gapSum -= gapSum / 8; tapGaps = 7; }
    gapSum += gap;
    tapGaps++;
    period = gapSum / tapGaps + 0.5f;
  }
  live = false;
  power = 6;
  // the clock may have hit this same beat a moment ago, so only its timing moves
  if (period && beatAt && now - beatAt < period * 2 / 5) { takeLead(); beatAt = now; beatNews(); return; }
  beatHere(now);
}
void turnTempo(int d) {
  int b = constrain((period ? bpm() : 120 - d) + d, 40, 220);
  live = false;
  period = 60000 / b;
  takeLead();
  if (!beatAt || millis() - beatAt > period) beatAt = millis();
  beatNews();
  fresh = true;
}
void tapSetup(int x, int y) {
  if (inBtn(B_PREV, x, y)) pickSkin(-1);
  else if (inBtn(B_NEXT, x, y)) pickSkin(1);
  else if (inBtn(B_SLOW, x, y)) turnTempo(turning = -1);
  else if (inBtn(B_FAST, x, y)) turnTempo(turning = 1);
  else if (inBtn(B_STOP, x, y)) { takeLead(); period = 0; live = false; beatAt = 0; tapGaps = 0; beatNews(); }
  else if (inBtn(B_PLAY, x, y)) { page = PG_TERM; holding = true; }
  else if (onDeck && inBtn(B_MENU, x, y)) toMenu();
}
void fingers() {
  uint32_t now = millis();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;
  if (page == PG_SETUP) {
    if (touchDown) setupSince = now;
    if (!touchDown) turning = 0;
    if (tap) { downAt = repeatAt = now; fresh = true; tapSetup(touchX, touchY); }
    else if (turning && now - downAt > 500 && now - repeatAt > 90) { repeatAt = now; turnTempo(turning); }
    // left alone, it goes back to being part of the wall
    if (now - setupSince > 12000) { page = PG_TERM; fresh = true; }
    return;
  }
  if (tap) {
    downAt = now;
    holding = false;
    oldPeriod = period; oldBeatAt = beatAt; oldLive = live;
    tapBeat(now);
  } else if (touchDown && !holding && now - downAt > 800) {
    // that was a hold, not a beat, so the timing goes back to how it was
    holding = true;
    period = oldPeriod; live = oldLive;
    if (period) beatAt = oldBeatAt + (now - oldBeatAt) / period * period;
    tapGaps = 0; gapSum = 0; lastTap = 0;
    beatNews();
    page = PG_SETUP;
    setupSince = now;
    fresh = true;
  }
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);      // never wait on a page that is not there
  pinMode(PIN_BOOT, INPUT_PULLUP);
  detectBoard();
  screenInit();
  deckInit();
  if (touchBoard) touchInit();
  prefs.begin("termbeat", false);
  uint8_t s = prefs.getUChar("skin", 255);
  pinned = s < NSKIN;
  setSkin(pinned ? s : 0);
  radioInit();
  if (touchBoard) page = PG_SETUP;
  setupSince = millis();
}

uint32_t lastDraw = 0;
void loop() {
  cablePoll();
  hear();
  touchRead();
  bootPoll();
  if (touchBoard) fingers();
  keepTime();
  talk();
  uint32_t now = millis();
  if (page == PG_SETUP && now - lastDraw > 400) fresh = true;   // counts screens as they come and go
  if (!fresh) { delay(1); return; }
  fresh = false;
  lastDraw = now;
  if (page == PG_SETUP) drawSetup(); else drawTerm();
  cv->flush();
}
