// Sky Stack for the Dick Deck
// SKY STACK EDIT
// A tiny apartment tower built from five screens stacked on top of each other, held sideways.
// Screen one is the roof, screens two to four are apartment floors, screen five is the lobby.
// Shutter doors open on their own and tenants wave, water plants, shake rugs, peek out, or let a cat or a bird out.
// An elevator rides from floor to floor and slips out of sight under each bezel on its way to the next screen.
// Every screen draws the same tall scene from the same clock and shows only its own slice of it, so nothing but
// the clock goes over the air. The screen with the lowest radio id keeps the clock and the rest follow it over ESP-NOW.
// The same program runs on a Dick Deck (touch) and on a plain Waveshare ESP32-C6-LCD-1.47. The board is found at boot.
// Screens pick free floors by themselves. A short press on BOOT moves a screen to the next floor and keeps it there.
// On a deck, tap the screen for its settings. Back to the Dick Deck menu: MENU, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_wifi.h>
#include <esp_event.h>
#include <esp_now.h>
#include <esp_mac.h>
#include "ss_types.h"
#include "jd9853.h"

#define PW 172
#define PH 320
// the scene, sideways: each screen is 320 across and 172 down, with 26 hidden rows under every bezel
#define W 320
#define BH 172
#define GAP 26
#define STEP (BH + GAP)
#define NF 5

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
#define C_BG hex(0xE6F2F7)
#define C_CARD 0xFFFF
#define C_INK hex(0x1D2A33)
#define C_SOFT hex(0x4C5D68)
#define C_BRICK hex(0xB8573F)
#define C_BRICK2 hex(0xA24A35)
#define C_DARKBRICK hex(0x8C3F2E)
#define C_TRIM hex(0xE8DCC4)
#define C_CREAM hex(0xF3EAD6)
#define C_ROOM hex(0xFFE2A6)
#define C_WOOD hex(0xD9A46A)
#define C_SKIN hex(0xF1C79E)
#define C_HAIR hex(0x4A3426)
#define C_DARK hex(0x222222)
#define C_SHAFT hex(0xCFE6EE)
#define C_RAIL hex(0x8AA7B3)
#define C_STEEL hex(0x3B4048)

// ---------- touch ----------
volatile bool touchIrq = false;
bool touchDown = false;
int touchX = 0, touchY = 0;   // sideways coordinates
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
        int px = constrain(PW - 1 - rx, 0, PW - 1);
        int py = constrain(ry, 0, PH - 1);
        // canvas rotation 1: sideways x runs down the upright y, sideways y runs back along the upright x
        touchX = py;
        touchY = PW - 1 - px;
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
    panel = new Arduino_ST7789(bus, T_RST, 0, false, PW, PH, 34, 0, 34, 0);
    panel->begin(40000000);
    jd9853Init(bus);
    panel->setRotation(0);
  } else {
    bus = new Arduino_ESP32SPI(P_DC, P_CS, P_SCK, P_MOSI, GFX_NOT_DEFINED);
    panel = new Arduino_ST7789(bus, P_RST, 0, true, PW, PH, 34, 0, 34, 0);
    panel->begin(40000000);
  }
  int bl = touchBoard ? T_BL : P_BL;
  pinMode(bl, OUTPUT);
  digitalWrite(bl, HIGH);
  cv = new Arduino_Canvas(PW, PH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  cv->setRotation(1);
}

// ---------- floors ----------
uint8_t floorNo = 0, pinned = 0;
uint32_t labelUntil = 0;
const char *FLOOR_NAME[NF] = { "ROOF", "FLOOR 4", "FLOOR 3", "FLOOR 2", "LOBBY" };

// ---------- radio: only the clock and each screen's floor go over the air ----------
uint32_t myId = 0;
bool radioOk = false;
static const uint8_t EVERYONE[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
#define QLEN 16
Pkt inbox[QLEN];
volatile uint8_t inHead = 0, inTail = 0;
Peer peers[MAX_PEERS];
int nPeers = 0;
int32_t offsetMs = 0;
uint32_t lastSend = 0;

void onAir(const esp_now_recv_info_t *info, const uint8_t *d, int len) {
  if (len != (int)sizeof(ClockPkt) || d[0] != 'S' || d[1] != 'S' || d[2] != '1') return;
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

uint32_t sceneMs() { return millis() + offsetMs; }
bool isOn(const Peer &p) { return millis() - p.seen < 4000; }
int onCount() { int n = 1; for (int i = 0; i < nPeers; i++) if (isOn(peers[i])) n++; return n; }
uint32_t lowestId() { uint32_t lo = myId; for (int i = 0; i < nPeers; i++) if (isOn(peers[i]) && peers[i].id < lo) lo = peers[i].id; return lo; }

void clockSend() {
  if (!radioOk) return;
  ClockPkt p;
  memcpy(p.tag, "SS1", 3);
  p.type = PK_CLOCK;
  p.id = myId;
  p.ms = sceneMs();
  p.floor = floorNo;
  p.pinned = pinned;
  esp_now_send(EVERYONE, (const uint8_t *)&p, sizeof(p));
  lastSend = millis();
}
void setFloor(uint8_t f, bool byHand) {
  floorNo = f % NF;
  if (byHand) { pinned = 1; prefs.putUChar("floor", floorNo); }
  labelUntil = millis() + 2500;
  clockSend();
}
// two screens on the same floor: the one that was not set by hand moves to a floor nobody is showing
void spreadOut(const ClockPkt &p) {
  if (pinned || p.floor != floorNo || !(p.pinned || p.id < myId)) return;
  uint8_t used = 0;
  for (int i = 0; i < nPeers; i++) if (isOn(peers[i]) && peers[i].floor < NF) used |= 1 << peers[i].floor;
  for (int f = 0; f < NF; f++) if (!(used >> f & 1)) { setFloor(f, false); return; }
}
void hear() {
  while (inTail != inHead) {
    Pkt &k = inbox[inTail];
    ClockPkt p;
    memcpy(&p, k.d, sizeof(p));
    if (p.type == PK_CLOCK && p.id != myId && p.floor < NF) {
      int at = -1;
      for (int i = 0; i < nPeers; i++) if (peers[i].id == p.id) at = i;
      if (at < 0 && nPeers < MAX_PEERS) at = nPeers++;
      if (at < 0) { at = 0; for (int i = 1; i < nPeers; i++) if (peers[i].seen < peers[at].seen) at = i; }
      peers[at].id = p.id;
      peers[at].seen = millis();
      peers[at].floor = p.floor;
      peers[at].pinned = p.pinned;
      // follow the clock of the lowest id that is on, small steps when close so nothing jumps
      if (p.id < myId && p.id == lowestId()) {
        int32_t want = (int32_t)(p.ms - k.at) + 2;
        int32_t diff = want - offsetMs;
        if (diff > 60 || diff < -60) offsetMs = want;
        else offsetMs += diff / 4;
      }
      spreadOut(p);
    }
    inTail = (inTail + 1) % QLEN;
  }
}
void talk() { if ((int32_t)(millis() - lastSend) > 250) clockSend(); }

// ---------- the scene ----------
// nothing here is random: every part of the scene comes from the clock, so every screen agrees
static inline uint32_t hsh(uint32_t a, uint32_t b) {
  uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA77u;
  h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
  return h;
}
#define FX 28
#define FWID 264
#define SX 228
#define SWID 40
#define ROOF 116
static inline int topOf(int f) { return f * STEP; }

int bandTop = 0;   // where this screen's slice starts in the tall scene
bool clipOn = false;
int clipX0, clipY0, clipX1, clipY1;
void R(int x, int y, int w, int h, uint16_t c) {
  if (w <= 0 || h <= 0) return;
  if (clipOn) {
    int x1 = x + w, y1 = y + h;
    if (x < clipX0) x = clipX0;
    if (y < clipY0) y = clipY0;
    if (x1 > clipX1) x1 = clipX1;
    if (y1 > clipY1) y1 = clipY1;
    w = x1 - x; h = y1 - y;
    if (w <= 0 || h <= 0) return;
  }
  int ly = y - bandTop;
  if (ly >= BH || ly + h <= 0 || x >= W || x + w <= 0) return;
  cv->fillRect(x, ly, w, h, c);
}
void label(const char *s, int x, int y, uint16_t c) {
  int ly = y - bandTop;
  if (ly >= BH || ly + 8 <= 0) return;
  cv->setTextSize(1);
  cv->setTextColor(c);
  cv->setCursor(x, ly);
  cv->print(s);
}
void clip(int x, int y, int w, int h) { clipOn = true; clipX0 = x; clipY0 = y; clipX1 = x + w; clipY1 = y + h; }
void noClip() { clipOn = false; }

void drawSky() {
  const int world = NF * BH + (NF - 1) * GAP;
  for (int ly = 0; ly < BH; ly++) {
    int y = bandTop + ly;
    int r = 0x8F + (0xDF - 0x8F) * y / world, g = 0xD0 + (0xF1 - 0xD0) * y / world, b = 0xEF + (0xF8 - 0xEF) * y / world;
    cv->drawFastHLine(0, ly, W, rgb(r, g, b));
  }
}
const Cloud CLOUDS[5] = { { 30, 0.9f, 20 }, { 180, 1.2f, 70 }, { 240, 0.8f, 300 }, { 60, 1.0f, 500 }, { 250, 1.1f, 700 } };
void drawClouds(float t) {
  for (int i = 0; i < 5; i++) {
    const Cloud &c = CLOUDS[i];
    float s = c.s;
    int x = (int)fmodf(c.x0 + t * 6 * s, W + 100) - 50;
    R(x, c.y + (int)(6 * s), (int)(40 * s), (int)(8 * s), 0xFFFF);
    R(x + (int)(8 * s), c.y, (int)(20 * s), (int)(8 * s), 0xFFFF);
    R(x + (int)(22 * s), c.y + (int)(2 * s), (int)(12 * s), (int)(6 * s), 0xFFFF);
  }
}

const uint32_t SHUTTER[3] = { 0x2F8F83, 0xD0613B, 0x3F6FB5 };
const uint32_t SHIRTS[5] = { 0x3F6FB5, 0x2F8F83, 0xD0613B, 0x7B5BB5, 0xE0A23A };
const uint32_t PETALS[3] = { 0xE84C6A, 0xF5C542, 0xFFFFFF };
#define WIN_W 60
#define WIN_H 66
static inline int winX(int w) { return (w & 1) ? 128 : 44; }
static inline int winY(int w) { return topOf(1 + w / 2) + 46; }

void drawBuilding() {
  const int t4 = topOf(4), bottom = t4 + 146;
  // roof: water tower, antenna, elevator machine room, parapet
  R(56, 82, 3, 36, hex(0x5B4636)); R(84, 82, 3, 36, hex(0x5B4636)); R(56, 98, 31, 2, hex(0x5B4636));
  R(50, 50, 40, 34, hex(0xA07150)); R(50, 58, 40, 2, hex(0x86593C)); R(50, 74, 40, 2, hex(0x86593C));
  for (int i = 0; i < 14; i++) R(70 - i * 22 / 14, 36 + i, i * 44 / 14 + 1, 1, hex(0x7A4D33));
  R(180, 40, 2, 78, hex(0x59606A)); R(174, 58, 14, 2, hex(0x59606A)); R(176, 72, 10, 2, hex(0x59606A));
  R(SX - 6, 92, SWID + 12, 26, hex(0xD9D2C3));
  for (int i = 0; i < 4; i++) R(SX, 98 + i * 5, SWID, 2, hex(0xA9A294));
  R(FX - 4, ROOF, FWID + 8, 8, C_DARKBRICK);
  // the face of the building, brick by brick, only the rows this screen shows
  int y0 = 124;
  if (bandTop > y0) y0 = 124 + (bandTop - 124) / 6 * 6;
  int yEnd = bandTop + BH < bottom ? bandTop + BH : bottom;
  if (y0 < bottom) R(FX, y0, FWID, yEnd - y0, C_BRICK);
  for (int y = y0; y < yEnd; y += 6) {
    int k = (y - 124) / 6;
    R(FX, y, FWID, 1, C_BRICK2);
    for (int v = FX + (k & 1 ? 7 : 0); v < FX + FWID; v += 14) R(v, y, 1, 6, C_BRICK2);
  }
  R(FX - 4, 124, FWID + 8, 8, C_TRIM); R(FX - 4, 132, FWID + 8, 2, C_DARKBRICK);
  R(52, 144, 150, 20, C_CREAM); R(52, 162, 150, 2, C_DARKBRICK);
  label("SKY STACK", 100, 150, C_BRICK);
  // the elevator shaft runs through every screen
  R(SX - 2, 118, 2, bottom - 118, C_TRIM); R(SX + SWID, 118, 2, bottom - 118, C_TRIM);
  R(SX, 118, SWID, bottom - 118, C_SHAFT);
  R(SX + 3, 118, 2, bottom - 118, C_RAIL); R(SX + SWID - 5, 118, 2, bottom - 118, C_RAIL);
  // three apartment floors, two windows each
  for (int f = 1; f <= 3; f++) {
    int T = topOf(f);
    if (T + BH < bandTop || T > bandTop + BH) continue;
    R(FX, T + 140, SX - FX - 2, 3, C_TRIM); R(SX + SWID + 2, T + 140, FX + FWID - SX - SWID - 2, 3, C_TRIM);
    R(SX - 20, T + 118, 14, 14, C_CREAM);
    char n[2] = { (char)('0' + 5 - f), 0 };
    label(n, SX - 15, T + 121, C_DARKBRICK);
    for (int j = 0; j < 2; j++) {
      int wx = j ? 128 : 44, wy = T + 46;
      R(wx - 4, wy - 4, WIN_W + 8, WIN_H + 8, C_TRIM); R(wx, wy, WIN_W, WIN_H, C_ROOM); R(wx, wy + WIN_H - 12, WIN_W, 12, C_WOOD);
      R(wx + 8, wy + 10, 14, 10, hex(0x7AA6C2)); R(wx + 8, wy + 10, 14, 1, C_TRIM); R(wx + 42, wy + 8, 8, 16, hex(0xF2C66D));
      R(wx - 6, wy + WIN_H + 4, WIN_W + 12, 4, C_TRIM); R(wx + 4, wy + WIN_H + 8, WIN_W - 8, 8, hex(0x6B4A2F));
      for (int p = 0; p < 6; p++) { R(wx + 9 + p * 8, wy + WIN_H + 3, 2, 6, hex(0x4F8A3C)); R(wx + 8 + p * 8, wy + WIN_H + 1, 4, 4, hex(PETALS[p % 3])); }
    }
  }
  // the lobby, the sidewalk and the street
  if (t4 + BH >= bandTop && t4 <= bandTop + BH) {
    for (int i = 0; i < 8; i++) R(74 + i * 9, t4 + 58, 9, 14, i & 1 ? 0xFFFF : hex(0xD0613B));
    R(72, t4 + 72, 76, 2, C_DARKBRICK);
    R(78, t4 + 74, 64, 72, C_TRIM); R(80, t4 + 76, 60, 70, C_ROOM); R(80, t4 + 134, 60, 12, C_WOOD);
    R(30, t4 + 82, 42, 50, C_TRIM); R(33, t4 + 85, 36, 44, C_ROOM); R(42, t4 + 116, 18, 13, hex(0x6B4A2F)); R(44, t4 + 98, 14, 18, hex(0x4F8A3C));
    R(154, t4 + 82, 62, 50, C_TRIM); R(157, t4 + 85, 56, 44, C_ROOM); R(164, t4 + 94, 18, 12, hex(0x7AA6C2)); R(192, t4 + 92, 12, 20, hex(0xF2C66D));
    R(SX - 20, t4 + 118, 14, 14, C_CREAM);
    label("L", SX - 15, t4 + 121, C_DARKBRICK);
    R(0, t4 + 146, W, 12, hex(0xD8D4CC)); R(0, t4 + 158, W, 2, hex(0x9A958C)); R(0, t4 + 160, W, 12, hex(0x7D8187));
    for (int v = 6; v < W; v += 28) R(v, t4 + 165, 14, 2, hex(0xF2F2F2));
    R(17, t4 + 96, 3, 50, C_STEEL); R(12, t4 + 90, 13, 6, C_STEEL); R(13, t4 + 96, 11, 2, hex(0xFFE08A));
  }
}

// ---------- windows ----------
enum { A_WAVE, A_CAT, A_PLANT, A_RUG, A_BIRD, A_PEEK };
const uint8_t ACT_PICK[8] = { A_WAVE, A_CAT, A_PLANT, A_RUG, A_BIRD, A_PEEK, A_WAVE, A_CAT };
WinNow winAt(int w, uint32_t T) {
  uint32_t P = 11000 + w * 1300, off = w * 3700;
  uint32_t k = (T + off) / P, u = (T + off) % P;
  uint32_t h = hsh(w + 1, k);
  WinNow s = { 0, 0, 0, ACT_PICK[h & 7], (uint8_t)((h >> 8) % 5), false };
  uint32_t dur = 2600 + (h >> 16) % 1600;
  float full = s.act == A_PEEK ? 0.32f : 1.0f;
  const uint32_t OP = 620, RI = 450;
  uint32_t busy = OP + RI + dur + RI + OP;
  if (u < P - busy) return s;
  uint32_t v = u - (P - busy);
  if (v < OP) { s.o = full * v / OP; return s; }
  v -= OP; s.o = full;
  if (v < RI) { s.a = (float)v / RI; return s; }
  v -= RI; s.a = 1;
  if (v < dur) { s.acting = true; s.t = v / 1000.0f; return s; }
  v -= dur;
  if (v < RI) { s.a = 1 - (float)v / RI; return s; }
  v -= RI; s.a = 0;
  s.o = full * (1 - (float)v / OP);
  return s;
}

void person(int cx, int by, uint16_t shirt, bool wave, float t) {
  R(cx - 9, by - 26, 18, 26, shirt); R(cx - 6, by - 40, 12, 12, C_SKIN); R(cx - 6, by - 42, 12, 4, C_HAIR);
  R(cx - 3, by - 35, 2, 2, C_DARK); R(cx + 2, by - 35, 2, 2, C_DARK);
  if (wave) { int o = (int)lroundf(sinf(t * 10) * 2); R(cx + 9 + o, by - 36, 4, 12, shirt); R(cx + 9 + o, by - 40, 4, 4, C_SKIN); }
  else { R(cx - 12, by - 24, 3, 12, shirt); R(cx + 9, by - 24, 3, 12, shirt); }
}
void drawWindow(int w, uint32_t T, float sec) {
  int wx = winX(w), wy = winY(w);
  if (wy + WIN_H + 30 < bandTop || wy - 20 > bandTop + BH) return;
  WinNow s = winAt(w, T);
  int cx = wx + WIN_W / 2, base = wy + WIN_H + (int)((1 - s.a) * 46);
  uint16_t shirt = hex(SHIRTS[s.shirt]);
  // who comes to the window, seen only through the window
  if (s.act != A_BIRD && s.act != A_PEEK && s.a > 0) {
    clip(wx, wy, WIN_W, WIN_H);
    if (s.act == A_WAVE) person(cx, base, shirt, s.acting, s.t);
    else if (s.act == A_CAT) {
      uint16_t c = hex(0xF0A04B);
      R(cx - 12, base - 14, 24, 14, c); R(cx - 8, base - 24, 16, 12, c); R(cx - 8, base - 28, 4, 4, c); R(cx + 4, base - 28, 4, 4, c);
      R(cx - 5, base - 20, 3, 3, hex(0x2E7D32)); R(cx + 2, base - 20, 3, 3, hex(0x2E7D32));
      R(cx + 12, base - 20 + (int)lroundf(sinf(sec * 6) * 3), 3, 12, c);
    } else if (s.act == A_PLANT) {
      person(cx - 6, base, shirt, false, 0);
      R(cx + 6, base - 26, 12, 8, hex(0x6AA0B8)); R(cx + 18, base - 24, 6, 2, hex(0x6AA0B8));
    } else if (s.act == A_RUG) {
      person(cx, base, shirt, false, 0);
      int o = s.acting ? (int)lroundf(sinf(s.t * 22) * 2) : 0;
      R(cx - 20 + o, base - 22, 40, 14, hex(0xC94A5A)); R(cx - 16 + o, base - 18, 32, 2, C_CREAM); R(cx - 16 + o, base - 13, 32, 2, C_CREAM);
    }
    noClip();
  }
  // water drops and rug dust land outside the window
  if (s.acting && s.act == A_PLANT)
    for (int d = 0; d < 3; d++) { float p = fmodf(s.t * 2 + d / 3.0f, 1); R(cx + 22, wy + WIN_H - 6 + (int)(p * 14), 2, 3, hex(0x5FA8D3)); }
  if (s.acting && s.act == A_RUG)
    for (int d = 0; d < 4; d++) { float p = fmodf(s.t * 1.5f + d / 4.0f, 1); if (p < 0.8f) R(cx - 24 - (int)(p * 16), wy + WIN_H - 10 + d * 3, 2, 2, hex(0xA08C78)); }
  // the shutter doors
  uint16_t col = hex(SHUTTER[w / 2]);
  int v = (int)(WIN_W / 2 * (1 - s.o * 0.9f));
  if (v < 2) v = 2;
  R(wx, wy, v, WIN_H, col); R(wx + WIN_W - v, wy, v, WIN_H, col);
  if (v > 8) {
    uint16_t slat = rgb(((col >> 11) & 0x1F) * 6, ((col >> 5) & 0x3F) * 3, (col & 0x1F) * 6);
    for (int k = 0; k < 6; k++) { R(wx + 3, wy + 6 + k * 10, v - 6, 2, slat); R(wx + WIN_W - v + 3, wy + 6 + k * 10, v - 6, 2, slat); }
    R(wx + v - 4, wy + WIN_H / 2, 2, 4, hex(0xF5C542)); R(wx + WIN_W - v + 2, wy + WIN_H / 2, 2, 4, hex(0xF5C542));
  }
  if (s.act == A_PEEK && s.o > 0.2f) {
    int hgt = ((T / 770) % 4 == 0) ? 1 : 3;
    R(cx - 5, wy + 30, 3, hgt, C_DARK); R(cx + 2, wy + 30, 3, hgt, C_DARK);
  }
  // a bird flies out and away, across the screens
  if (s.acting && s.act == A_BIRD) {
    int bx = cx + (int)(s.t * 70), by = wy + 30 - (int)(s.t * 26), f = (int)(s.t * 8) & 1;
    R(bx - 2, by, 5, 3, C_STEEL); R(bx - 6, by - (f ? 3 : -1), 4, 2, C_STEEL); R(bx + 3, by - (f ? 3 : -1), 4, 2, C_STEEL);
  }
}

// ---------- the elevator ----------
#define LIFT_SEG 13000
static inline uint8_t stopBase(uint32_t k) { return 1 + hsh(77, k) % 4; }
static inline uint8_t stopAt(uint32_t k) { uint8_t b = stopBase(k), p = stopBase(k - 1); return b == p ? (b % 4) + 1 : b; }
void drawLift(uint32_t T) {
  uint32_t k = T / LIFT_SEG, u = T % LIFT_SEG;
  int yf = topOf(stopAt(k - 1)) + 116, yt = topOf(stopAt(k)) + 116;
  int dist = abs(yt - yf);
  uint32_t travel = (uint32_t)dist * 1000 / 62;
  int y = (travel && u < travel) ? yf + (int)((int64_t)(yt - yf) * u / travel) : yt;
  R(SX + SWID / 2 - 1, 118, 1, y - 118, hex(0x555555));
  R(SX + 4, y, SWID - 8, 30, hex(0xF0C24B)); R(SX + 4, y, SWID - 8, 2, hex(0xC99A2E)); R(SX + 8, y + 6, SWID - 16, 16, hex(0xFFF4D1));
  if (hsh(78, k) % 10 < 7) { R(SX + SWID / 2 - 3, y + 9, 6, 6, C_SKIN); R(SX + SWID / 2 - 5, y + 15, 10, 7, hex(0x3F6FB5)); }
}

// ---------- roof pigeons ----------
void drawPigeons(uint32_t T) {
  for (int p = 0; p < 3; p++) {
    uint32_t P = 24000 + p * 3000, u = (T + p * 5000) % P;
    float hx = 110 + p * 36, hy = ROOF, x, y;
    bool fly = true;
    float landX = -10, landY = 40, d = sqrtf((hx - landX) * (hx - landX) + (hy - landY) * (hy - landY));
    uint32_t landDur = (uint32_t)(d / 44 * 1000), landAt = P - landDur;
    if (u < 15000) { x = hx; y = hy; fly = false; }
    else if (u < 20000) { float s = (u - 15000) / 1000.0f; x = hx + 46 * s; y = hy - 30 * s; }
    else if (u < landAt) continue;
    else { float f = (float)(u - landAt) / landDur; x = landX + (hx - landX) * f; y = landY + (hy - landY) * f; }
    int ix = (int)x, iy = (int)y, flap = (T / 100) & 1;
    R(ix - 4, iy - 5, 8, 5, hex(0x8D929A)); R(ix + 3, iy - 8, 4, 4, hex(0x6C7179)); R(ix + 7, iy - 7, 2, 1, hex(0xE0A23A));
    if (fly) R(ix - 6, iy - (flap ? 9 : 4), 6, 2, hex(0xA7ACB3));
  }
  R(179, 37, 4, 4, (T / 600) & 1 ? hex(0xFF3B30) : hex(0x7A2A26));
}

// ---------- the lobby, people walking, a car ----------
void walker(int x, int y, uint16_t shirt) {
  int b = (x >> 2) & 1;
  R(x - 4, y - 16, 8, 10, shirt); R(x - 3, y - 22, 6, 6, C_SKIN); R(x - 3, y - 23, 6, 2, C_HAIR);
  R(x - 3, y - 6, 3, 6 - (b ? 2 : 0), C_STEEL); R(x, y - 6, 3, 6 - (b ? 0 : 2), C_STEEL);
}
void drawStreet(uint32_t T) {
  const int t4 = topOf(4);
  if (t4 + BH < bandTop || t4 > bandTop + BH) return;
  // lobby doors open every so often and someone walks out
  const uint32_t DP = 14000, doff = 2000;
  uint32_t k = (T + doff) / DP, u = (T + doff) % DP;
  float o = 0;
  if (u >= 10000 && u < 10700) o = (u - 10000) / 700.0f;
  else if (u >= 10700 && u < 12700) o = 1;
  else if (u >= 12700 && u < 13400) o = 1 - (u - 12700) / 700.0f;
  int lv = (int)(30 * (1 - o * 0.92f));
  R(80, t4 + 76, lv, 70, hex(0xA9D3DF)); R(140 - lv, t4 + 76, lv, 70, hex(0xA9D3DF));
  if (lv > 4) { R(80 + lv - 2, t4 + 76, 2, 70, C_TRIM); R(140 - lv, t4 + 76, 2, 70, C_TRIM); }
  for (int back = 0; back < 2; back++) {
    uint32_t kk = k - back;
    int32_t s = (int32_t)u - 10700 + (back ? (int32_t)DP : 0);
    if (s < 0) continue;
    uint32_t h = hsh(5, kk);
    int dir = h & 1 ? 1 : -1, sp = 18 + (h >> 4) % 8;
    int x = 110 + dir * sp * s / 1000;
    if (x > -12 && x < W + 12) walker(x, t4 + 154, hex(SHIRTS[(h >> 8) % 5]));
  }
  // people walking by
  const uint32_t PP = 9000;
  uint32_t pk = T / PP, pu = T % PP;
  for (int back = 0; back < 2; back++) {
    uint32_t kk = pk - back;
    uint32_t h = hsh(7, kk);
    if (h % 3 == 0) continue;
    int32_t s = pu + (back ? PP : 0);
    int dir = (h >> 3) & 1 ? 1 : -1, sp = 16 + (h >> 5) % 8;
    int x = dir > 0 ? -8 + sp * s / 1000 : W + 8 - sp * s / 1000;
    if (x > -12 && x < W + 12) walker(x, t4 + 156, hex(SHIRTS[(h >> 9) % 5]));
  }
  // a car now and then
  const uint32_t CP = 16000;
  uint32_t ck = T / CP, cu = T % CP, h = hsh(9, ck);
  if (h % 3) {
    int dir = (h >> 2) & 1 ? 1 : -1;
    int x = dir > 0 ? -40 + (int)(70 * cu / 1000) : W + 40 - (int)(70 * cu / 1000);
    if (x > -50 && x < W + 50) {
      const uint32_t CARS[4] = { 0x3F6FB5, 0xE0A23A, 0x2F8F83, 0xFFFFFF };
      uint16_t c = hex(CARS[(h >> 4) & 3]);
      R(x - 17, t4 + 161, 34, 7, c); R(x - 9, t4 + 156, 18, 6, c); R(x - 7, t4 + 157, 14, 4, C_SHAFT);
      R(x - 13, t4 + 167, 6, 4, C_DARK); R(x + 7, t4 + 167, 6, 4, C_DARK);
    }
  }
}

void drawScene() {
  uint32_t T = sceneMs();
  float sec = (T % 3600000) / 1000.0f;
  bandTop = topOf(floorNo);
  drawSky();
  drawClouds(sec);
  drawBuilding();
  for (int w = 0; w < 6; w++) drawWindow(w, T, sec);
  drawLift(T);
  drawStreet(T);
  drawPigeons(T);
  if ((int32_t)(labelUntil - millis()) > 0) {
    cv->fillRoundRect(6, 6, 84, 20, 6, 0xFFFF);
    cv->drawRoundRect(6, 6, 84, 20, 6, C_INK);
    cv->setTextSize(1);
    cv->setTextColor(C_INK);
    cv->setCursor(14, 12);
    cv->print(FLOOR_NAME[floorNo]);
  }
}

// ---------- settings page on a deck ----------
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void textAt(const char *s, int x, int y, uint8_t size, uint16_t col) { cv->setTextSize(size); cv->setTextColor(col); cv->setCursor(x, y); cv->print(s); }
void textC(const char *s, int y, uint8_t size, uint16_t col) { textAt(s, (W - (int)strlen(s) * 6 * size + size) / 2, y, size, col); }
void drawBtn(const Btn &b, bool hot, uint8_t size = 1) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 6, hot ? C_BRICK : C_CARD);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 6, C_INK);
  int w = strlen(b.label) * 6 * size - size;
  textAt(b.label, b.x + (b.w - w) / 2, b.y + (b.h - 7 * size) / 2, size, hot ? 0xFFFF : C_INK);
}
enum { PG_SCENE, PG_SETUP };
uint8_t page = PG_SCENE;
const Btn B_PREV = { 8, 70, 52, 44, "<" }, B_NEXT = { 260, 70, 52, 44, ">" };
const Btn B_PLAY = { 8, 124, 200, 40, "PLAY" }, B_MENU = { 216, 124, 96, 40, "MENU" }, B_PLAYW = { 8, 124, 304, 40, "PLAY" };
void drawSetup() {
  char b[28];
  cv->fillScreen(C_BG);
  textC("SKY STACK", 8, 3, C_BRICK);
  int n = onCount();
  snprintf(b, sizeof(b), "%d SCREENS IN STEP", n);
  textC(!radioOk ? "NO RADIO" : n == 1 ? "ONLY THIS SCREEN IS ON" : b, 38, 1, C_SOFT);
  textC("THIS SCREEN IS", 56, 1, C_SOFT);
  drawBtn(B_PREV, false, 2);
  drawBtn(B_NEXT, false, 2);
  textC(FLOOR_NAME[floorNo], 86, 2, C_INK);
  if (onDeck) { drawBtn(B_PLAY, true, 2); drawBtn(B_MENU, false, 2); } else drawBtn(B_PLAYW, true, 2);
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
    if (held > 30 && held < 800) setFloor(floorNo + 1, true);
  }
}

bool wasDown = false;
uint32_t setupSince = 0;
void fingers() {
  uint32_t now = millis();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;
  if (page == PG_SCENE) {
    if (tap) { page = PG_SETUP; setupSince = now; }
    return;
  }
  if (touchDown) setupSince = now;
  if (tap) {
    int x = touchX, y = touchY;
    if (inBtn(B_PREV, x, y)) setFloor(floorNo + NF - 1, true);
    else if (inBtn(B_NEXT, x, y)) setFloor(floorNo + 1, true);
    else if (onDeck && inBtn(B_MENU, x, y)) toMenu();
    else if (inBtn(onDeck ? B_PLAY : B_PLAYW, x, y)) page = PG_SCENE;
  }
  // left alone, it goes back to being part of the tower
  if (now - setupSince > 12000) page = PG_SCENE;
}

void setup() {
  Serial.begin(115200);
  Serial.setTxTimeoutMs(0);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  detectBoard();
  screenInit();
  deckInit();
  if (touchBoard) touchInit();
  prefs.begin("skystack", false);
  uint8_t f = prefs.getUChar("floor", 255);
  pinned = f < NF;
  floorNo = pinned ? f : 0;
  radioInit();
  labelUntil = millis() + 3000;
}

uint32_t lastDraw = 0;
void loop() {
  hear();
  touchRead();
  bootPoll();
  if (touchBoard) fingers();
  talk();
  uint32_t now = millis();
  if (now - lastDraw < 33) { delay(1); return; }
  lastDraw = now;
  if (page == PG_SETUP) drawSetup(); else drawScene();
  cv->flush();
}
