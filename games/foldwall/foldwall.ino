// Fold Wall
// ORANGE PHONE EDIT
// One big sheet of folded paper across a wall of little screens, turned and stretched from any screen with touch.
// The same program runs on both boards. A touch board (Waveshare ESP32-C6-Touch-LCD-1.47, the Dick Deck) steers.
// A plain board (Waveshare ESP32-C6-LCD-1.47) shows its piece. The board type is found at boot.
// The steering deck sends the turn, stretch, size and fold over ESP-NOW with every step it draws, and every
// screen draws its own piece from those numbers, so no pictures go over the air and no router is needed.
// Touching another deck makes that one the steering deck.
// Back to the Dick Deck menu: MENU, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_wifi.h>
#include <esp_event.h>
#include <esp_now.h>
#include <esp_mac.h>
#include "fold_types.h"
#include "jd9853.h"
#include "fold_paper.h"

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
#define C_LINE hex(0xCFD8DE)
#define C_ORANGE hex(0xE8842A)
#define C_BLUE hex(0x0088C2)
#define C_PALE hex(0xD8EEF6)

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
  P.fb = cv->getFramebuffer();
}

// ---------- radio ----------
uint32_t myId = 0;
bool radioOk = false;
static const uint8_t EVERYONE[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
#define QLEN 16
Pkt inbox[QLEN];
volatile uint8_t inHead = 0, inTail = 0;

void onAir(const esp_now_recv_info_t *info, const uint8_t *d, int len) {
  if (len < 8 || len > (int)sizeof(inbox[0].d) || d[0] != 'F' || d[1] != 'W' || d[2] != '1') return;
  uint8_t next = (inHead + 1) % QLEN;
  if (next == inTail) return;
  inbox[inHead].len = len;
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

// ---------- the wall ----------
LayoutPkt wall;                 // which screen hangs in which spot
bool wallDirty = false;
uint32_t wallChangedMs = 0;
Peer peers[MAX_CELLS];
int nPeers = 0;

void wallReset() {
  memset(&wall, 0, sizeof(wall));
  memcpy(wall.tag, "FW1", 3);
  wall.type = PK_LAYOUT;
  wall.cols = wall.rows = 3;
}
int spotOf(uint32_t id) {
  for (int i = 0; i < wall.n; i++) if ((wall.at[i] & 0xFFFFFF) == id) return wall.at[i] >> 24;
  return -1;
}
uint32_t idAt(int spot) {
  for (int i = 0; i < wall.n; i++) if ((int)(wall.at[i] >> 24) == spot) return wall.at[i] & 0xFFFFFF;
  return 0;
}
bool wallSane(const LayoutPkt &w) {
  if (w.cols < 1 || w.rows < 1 || w.cols > 6 || w.rows > 6 || w.n > MAX_CELLS) return false;
  for (int i = 0; i < w.n; i++) if ((w.at[i] >> 24) >= w.cols * w.rows) return false;
  return true;
}
void wallTouched() { wallDirty = true; wallChangedMs = millis(); }
void wallEdited() { wall.rev++; wallTouched(); wallSend(); }
void wallSend() { wall.id = myId; airSend(&wall, sizeof(wall)); }
void wallPut(uint32_t id, int spot) {
  int k = 0;
  for (int i = 0; i < wall.n; i++) if ((wall.at[i] & 0xFFFFFF) != id && (int)(wall.at[i] >> 24) != spot) wall.at[k++] = wall.at[i];
  wall.at[k++] = id | ((uint32_t)spot << 24);
  wall.n = k;
}
void wallTrim(int oldCols) {
  // keep every screen in its own column and row when the wall changes size
  int k = 0;
  for (int i = 0; i < wall.n; i++) {
    int s = wall.at[i] >> 24, c = s % oldCols, r = s / oldCols;
    if (c < wall.cols && r < wall.rows) wall.at[k++] = (wall.at[i] & 0xFFFFFF) | ((uint32_t)(r * wall.cols + c) << 24);
  }
  wall.n = k;
}
void wallKeep() {
  if (!wallDirty || millis() - wallChangedMs < 1500) return;
  wallDirty = false;
  prefs.putBytes("wall", &wall, sizeof(wall));
}
bool isOn(uint32_t id) {
  if (id == myId) return true;
  for (int i = 0; i < nPeers; i++) if (peers[i].id == id) return millis() - peers[i].seen < 5000;
  return false;
}
int onCount() { int n = 1; for (int i = 0; i < nPeers; i++) if (isOn(peers[i].id)) n++; return n; }

// ---------- the paper, and who is steering it ----------
float M[9];
float fold = 0.45f;
int pattern = PAT_MIURA;
uint32_t placeId = 0;            // the screen being hung right now

bool leading = false;
uint32_t leaderId = 0, leaderSeen = 0;
uint16_t epoch = 0, seq = 0;
uint32_t lastState = 0, lastHello = 0, lastWall = 0, bootMs = 0;
bool fresh = true;               // something changed, so draw again

void paperReset() {
  // a little tilt to start with, so the folds catch the light
  static const float FLAT[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };
  memcpy(M, FLAT, sizeof(M));
  tiltM(0.5f, -0.3f);
}
void turnM(const float *R) {
  float N[9];
  for (int r = 0; r < 3; r++) for (int c = 0; c < 3; c++) N[r * 3 + c] = R[r * 3] * M[c] + R[r * 3 + 1] * M[3 + c] + R[r * 3 + 2] * M[6 + c];
  memcpy(M, N, sizeof(M));
}
void tiltM(float ax, float ay) {
  float c = cosf(ay), s = sinf(ay), R[9] = { c, 0, s, 0, 1, 0, -s, 0, c };
  turnM(R);
  c = cosf(ax); s = sinf(ax);
  float Q[9] = { 1, 0, 0, 0, c, -s, 0, s, c };
  turnM(Q);
}
// changes that would crush the paper to dust or turn it edge on are put back
bool paperOk(const float *old, float oldFold, int oldPattern) {
  if (M[0] * M[4] - M[1] * M[3] <= 0) return false;   // never past edge on, the printed side stays in front
  float a = facetArea(M, fold, pattern), big = 0;
  for (int i = 0; i < 9; i++) if (fabsf(M[i]) > big) big = fabsf(M[i]);
  if (a >= 110 && big <= 7) return true;
  float was = facetArea(old, oldFold, oldPattern), wasBig = 0;
  for (int i = 0; i < 9; i++) if (fabsf(old[i]) > wasBig) wasBig = fabsf(old[i]);
  return a >= 110 ? big < wasBig : (a > was && big <= 7);
}
void applyM(const float *R) {
  float old[9];
  memcpy(old, M, sizeof(M));
  turnM(R);
  if (!paperOk(old, fold, pattern)) memcpy(M, old, sizeof(M));
  else fresh = true;
}
void spinBy(float a) { float c = cosf(a), s = sinf(a), R[9] = { c, -s, 0, s, c, 0, 0, 0, 1 }; turnM(R); fresh = true; }
void tiltBy(float ax, float ay) {
  float old[9];
  memcpy(old, M, sizeof(M));
  tiltM(ax, ay);
  if (!paperOk(old, fold, pattern)) memcpy(M, old, sizeof(M));
  else fresh = true;
}
void stretchBy(float sx, float sy) { float R[9] = { sx, 0, 0, 0, sy, 0, 0, 0, 1 }; applyM(R); }
void sizeBy(float k) { float R[9] = { k, 0, 0, 0, k, 0, 0, 0, k }; applyM(R); }
void foldBy(float d) {
  float was = fold;
  fold = constrain(fold + d, 0.0f, 0.92f);
  if (!paperOk(M, was, pattern)) fold = was;
  else fresh = true;
}
void nextPattern() {
  pattern = (pattern + 1) % NPAT;
  paperFold(pattern, fold);
  if (facetArea(M, fold, pattern) < 110) { paperReset(); fold = 0.45f; }
  fresh = true;
}

void stateSend() {
  StatePkt p;
  memset(&p, 0, sizeof(p));
  memcpy(p.tag, "FW1", 3);
  p.type = PK_STATE;
  p.id = myId;
  p.epoch = epoch;
  p.seq = ++seq;
  p.rev = wall.rev;
  p.pattern = pattern;
  p.place = placeId;
  p.fold = fold;
  memcpy(p.m, M, sizeof(M));
  airSend(&p, sizeof(p));
  lastState = millis();
}
void takeLead() {
  if (leading) return;
  leading = true;
  epoch++;
  leaderId = myId;
  placeId = 0;
  fresh = true;
}

// another screen has an older map, so send it this one, at a slightly random moment so screens do not all talk at once
bool wallOwed = false;
void owe() {
  if (wallOwed) return;
  wallOwed = true;
  lastWall = millis() - 1000 + esp_random() % 300;
}

void hear() {
  uint32_t now = millis();
  while (inTail != inHead) {
    Pkt &k = inbox[inTail];
    uint8_t type = k.d[3];
    if (type == PK_STATE && k.len == sizeof(StatePkt)) {
      StatePkt p;
      memcpy(&p, k.d, sizeof(p));
      int16_t newer = (int16_t)(p.epoch - epoch);
      bool lost = !leading && now - leaderSeen > 1500;   // the old steering deck is gone, so follow whoever is talking
      bool take = p.id == leaderId ? !leading : (newer > 0 || (newer == 0 && p.id > leaderId) || lost);
      if (take && p.pattern < NPAT) {
        bool changed = p.id != leaderId || p.seq != seq || p.epoch != epoch;
        leading = false;
        leaderId = p.id;
        epoch = p.epoch;
        seq = p.seq;
        leaderSeen = now;
        if (changed && (memcmp(M, p.m, sizeof(M)) != 0 || fold != p.fold || pattern != p.pattern || placeId != p.place)) fresh = true;
        memcpy(M, p.m, sizeof(M));
        fold = p.fold;
        pattern = p.pattern;
        placeId = p.place;
      }
    } else if (type == PK_LAYOUT && k.len == sizeof(LayoutPkt)) {
      LayoutPkt w;
      memcpy(&w, k.d, sizeof(w));
      int16_t newer = (int16_t)(w.rev - wall.rev);
      if (wallSane(w) && newer >= 0) {
        w.id = wall.id;
        if (memcmp(&w, &wall, sizeof(w)) != 0 && (newer > 0 || !leading)) { wall = w; wallTouched(); fresh = true; }
      } else if (newer < 0) owe();
    } else if (type == PK_HELLO && k.len == sizeof(HelloPkt)) {
      HelloPkt h;
      memcpy(&h, k.d, sizeof(h));
      int at = -1;
      for (int i = 0; i < nPeers; i++) if (peers[i].id == h.id) at = i;
      if (at < 0 && nPeers < MAX_CELLS) at = nPeers++;
      if (at < 0) for (int i = 0; i < nPeers; i++) if (at < 0 || peers[i].seen < peers[at].seen) at = i;
      peers[at].id = h.id;
      peers[at].seen = now;
      peers[at].touch = h.touch;
      if ((int16_t)(h.rev - wall.rev) < 0) owe();
    }
    inTail = (inTail + 1) % QLEN;
  }
}

void talk() {
  uint32_t now = millis();
  if (now - lastHello > 1000) {
    lastHello = now - esp_random() % 200;
    HelloPkt h;
    memcpy(h.tag, "FW1", 3);
    h.type = PK_HELLO;
    h.id = myId;
    h.rev = wall.rev;
    h.touch = touchBoard;
    airSend(&h, sizeof(h));
  }
  if (leading && now - lastState > 120) stateSend();   // keeps late and restarted screens in step
  if ((int32_t)(now - lastWall) > 1000) {
    lastWall = now;
    if (leading || wallOwed) wallSend();
    wallOwed = false;
  }
  // a deck on its own steers itself
  if (touchBoard && !leading && now - bootMs > 1500 && now - leaderSeen > 3000) takeLead();
}

// ---------- words and buttons ----------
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

enum { MO_SPIN, MO_TILT, MO_STRETCH, MO_SIZE, MO_FOLD, NMODE };
uint8_t mode = MO_SPIN;
const Btn MODES[NMODE + 1] = {
  { 3, 234, 54, 40, "SPIN" }, { 59, 234, 54, 40, "TILT" }, { 115, 234, 54, 40, "STRETCH" },
  { 3, 277, 54, 40, "SIZE" }, { 59, 277, 54, 40, "FOLD" }, { 115, 277, 54, 40, "NEXT" }
};
const Btn B_WALL = { 3, 3, 54, 34, "WALL" }, B_RESET = { 59, 3, 54, 34, "RESET" }, B_MENU = { 115, 3, 54, 34, "MENU" };

enum { PG_PAPER, PG_WALL, PG_PLACE };
uint8_t page = PG_PAPER;
bool showBtns = true;
uint32_t btnsUntil = 0;

const Btn B_DONE = { 104, 4, 64, 30, "DONE" }, B_PLACE = { 4, 272, 164, 44, "PLACE SCREENS" };
const Btn B_SKIP = { 4, 272, 80, 44, "SKIP" }, B_STOP = { 88, 272, 80, 44, "DONE" };
const Btn STEP[8] = {
  { 72, 40, 38, 26, "-" }, { 130, 40, 38, 26, "+" }, { 72, 69, 38, 26, "-" }, { 130, 69, 38, 26, "+" },
  { 72, 98, 38, 26, "-" }, { 130, 98, 38, 26, "+" }, { 72, 127, 38, 26, "-" }, { 130, 127, 38, 26, "+" }
};
uint32_t todo[MAX_CELLS + 1];
int nTodo = 0, todoAt = 0;

// where the little map of the wall is drawn
void mapBox(int top, int bottom, int &x, int &y, int &cw, int &ch) {
  int h = bottom - top, w = SW - 12;
  ch = h / wall.rows;
  cw = ch * 172 / 320;
  if (page == PG_PLACE) cw = w / wall.cols;   // wide spots are easier to hit
  if (cw * wall.cols > w) { cw = w / wall.cols; ch = min(ch, cw * 320 / 172); }
  x = (SW - cw * wall.cols) / 2;
  y = top + (h - ch * wall.rows) / 2;
}
void drawMap(int top, int bottom) {
  int x, y, cw, ch;
  mapBox(top, bottom, x, y, cw, ch);
  for (int r = 0; r < wall.rows; r++) for (int c = 0; c < wall.cols; c++) {
    int s = r * wall.cols + c, px = x + c * cw, py = y + r * ch;
    uint32_t id = idAt(s);
    uint16_t col = !id ? C_CARD : (id == myId ? C_ORANGE : (isOn(id) ? C_BLUE : C_PALE));
    cv->fillRoundRect(px + 1, py + 1, cw - 2, ch - 2, 3, col);
    cv->drawRoundRect(px + 1, py + 1, cw - 2, ch - 2, 3, C_INK);
  }
}

void drawWallPage() {
  char b[28];
  cv->fillScreen(C_BG);
  textAt("WALL", 6, 12, 2, C_INK);
  drawBtn(B_DONE, true, 1);
  static const char *const NAME[4] = { "ACROSS", "DOWN", "SIDE GAP", "TALL GAP" };
  uint8_t val[4] = { wall.cols, wall.rows, wall.gapX, wall.gapY };
  for (int i = 0; i < 4; i++) {
    textAt(NAME[i], 6, STEP[i * 2].y + 9, 1, C_INK);
    drawBtn(STEP[i * 2], false, 2);
    drawBtn(STEP[i * 2 + 1], false, 2);
    snprintf(b, sizeof(b), "%d", val[i]);
    textAt(b, 120 - (int)strlen(b) * 3, STEP[i * 2].y + 9, 1, C_INK);
  }
  drawMap(158, 252);
  snprintf(b, sizeof(b), "%d SCREENS ON", onCount());
  if (onCount() == 1) strcpy(b, "ONLY THIS DECK IS ON");
  textC(b, 258, 1, C_SOFT);
  drawBtn(B_PLACE, true, 1);
}
void drawPlacePage() {
  cv->fillScreen(C_BG);
  bool me = placeId == myId;
  textC("TAP THE SPOT OF", 8, 1, C_INK);
  textC(me ? "THIS DECK" : "THE ORANGE ONE", 22, 2, C_ORANGE);
  char b[28];
  snprintf(b, sizeof(b), "%d OF %d", todoAt + 1, nTodo);
  textC(b, 44, 1, C_SOFT);
  drawMap(58, 264);
  drawBtn(B_SKIP, false, 1);
  drawBtn(B_STOP, true, 1);
}

// ---------- drawing ----------
void drawMyPiece() {
  paperFold(pattern, fold);
  cv->fillScreen(C_BG);
  int spot = spotOf(myId);
  hyparRing = min(SW, SH) * 0.075f;
  float ox = SW * 0.5f, oy = SH * 0.5f;
  if (spot >= 0) {
    hyparRing = min(wall.cols * (SW + wall.gapX), wall.rows * (SH + wall.gapY)) * 0.075f;
    ox += ((wall.cols - 1) * 0.5f - spot % wall.cols) * (SW + wall.gapX);
    oy += ((wall.rows - 1) * 0.5f - spot / wall.cols) * (SH + wall.gapY);
  }
  drawPaper(M, ox, oy);
}
void render() {
  if (page == PG_WALL) drawWallPage();
  else if (page == PG_PLACE) drawPlacePage();
  else if (placeId != 0) {
    // the wall is being mapped: one screen lights up, the rest show where they are
    bool me = placeId == myId;
    cv->fillScreen(me ? C_ORANGE : C_BG);
    int spot = spotOf(myId);
    if (me) {
      textC("TAP", 110, 4, 0xFFFF);
      textC("MY SPOT", 152, 3, 0xFFFF);
      textC("ON THE DECK", 190, 2, 0xFFFF);
    } else if (spot >= 0) {
      char b[12];
      snprintf(b, sizeof(b), "%d", spot + 1);
      textC(b, 132, 7, C_BLUE);
    }
  } else {
    drawMyPiece();
    if (touchBoard && showBtns) {
      for (int i = 0; i <= NMODE; i++) drawBtn(MODES[i], i == mode);
      drawBtn(B_WALL, false);
      drawBtn(B_RESET, false);
      if (onDeck) drawBtn(B_MENU, false);
      int w = strlen(PAT_NAME[pattern]) * 6 + 12;
      cv->fillRoundRect((SW - w) / 2, 214, w, 16, 5, C_CARD);
      textC(PAT_NAME[pattern], 218, 1, C_INK);
    }
    if (!touchBoard && !leaderId) {
      cv->fillRect(0, SH - 24, SW, 24, C_CARD);
      textC("LOOKING FOR A DECK", SH - 16, 1, C_INK);
    }
    if (!radioOk) {
      cv->fillRect(0, 40, SW, 18, C_ORANGE);
      textC("RADIO DID NOT START", 45, 1, 0xFFFF);
    }
  }
  cv->flush();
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
  if (wallDirty) prefs.putBytes("wall", &wall, sizeof(wall));
  cv->fillScreen(0xFFFF);
  cv->flush();
  delay(100);
  ESP.restart();
}
void deckPoll() {
  if (!onDeck) return;
  if (digitalRead(PIN_BOOT) == LOW) {
    if (bootHeldSince == 0) bootHeldSince = millis();
    else if (millis() - bootHeldSince > 3000) toMenu();
  } else bootHeldSince = 0;
}

// ---------- fingers ----------
bool wasDown = false, dragging = false, onBtn = false;
int downX = 0, downY = 0, prevX = 0, prevY = 0;
float spinRate = 0;              // keeps turning after a flick
uint32_t prevMs = 0, movedMs = 0;

void startPlacing() {
  nTodo = todoAt = 0;
  todo[nTodo++] = myId;
  for (int i = 0; i < nPeers; i++) if (isOn(peers[i].id)) todo[nTodo++] = peers[i].id;
  placeId = todo[0];
  page = PG_PLACE;
}
void nextPlace() {
  if (++todoAt >= nTodo) { placeId = 0; page = PG_WALL; }
  else placeId = todo[todoAt];
}
void tapWall(int x, int y) {
  if (inBtn(B_DONE, x, y)) { page = PG_PAPER; showBtns = false; return; }
  if (inBtn(B_PLACE, x, y)) { startPlacing(); return; }
  for (int i = 0; i < 8; i++) {
    if (!inBtn(STEP[i], x, y)) continue;
    int d = i & 1 ? 1 : -1, was = wall.cols;
    if (i / 2 == 0) wall.cols = constrain(wall.cols + d, 1, 6);
    if (i / 2 == 1) wall.rows = constrain(wall.rows + d, 1, 6);
    if (i / 2 == 2) wall.gapX = constrain(wall.gapX + d * 4, 0, 200);
    if (i / 2 == 3) wall.gapY = constrain(wall.gapY + d * 4, 0, 200);
    if (i < 4) wallTrim(was);
    wallEdited();
    return;
  }
}
void tapPlace(int x, int y) {
  if (inBtn(B_SKIP, x, y)) { nextPlace(); return; }
  if (inBtn(B_STOP, x, y)) { placeId = 0; page = PG_WALL; return; }
  int mx, my, cw, ch;
  mapBox(58, 264, mx, my, cw, ch);
  if (x < mx || y < my) return;
  int c = (x - mx) / cw, r = (y - my) / ch;
  if (c >= wall.cols || r >= wall.rows) return;
  wallPut(placeId, r * wall.cols + c);
  wallEdited();
  nextPlace();
}
bool tapPaper(int x, int y) {
  if (!showBtns) return false;
  for (int i = 0; i <= NMODE; i++) if (inBtn(MODES[i], x, y)) {
    if (i == NMODE) nextPattern(); else mode = i;
    return true;
  }
  if (inBtn(B_WALL, x, y)) { page = PG_WALL; spinRate = 0; return true; }
  if (inBtn(B_RESET, x, y)) { paperReset(); fold = 0.45f; spinRate = 0; return true; }
  if (onDeck && inBtn(B_MENU, x, y)) toMenu();
  return false;
}

void drag(int dx, int dy, float dt) {
  switch (mode) {
    case MO_SPIN: {
      // the finger runs around the middle of this screen
      float ax = prevX - SW / 2, ay = prevY - SH / 2, bx = touchX - SW / 2, by = touchY - SH / 2;
      if (bx * bx + by * by < 200 || ax * ax + ay * ay < 200) break;
      float a = atan2f(ax * by - ay * bx, ax * bx + ay * by);
      spinBy(a);
      if (dt > 0) spinRate += (constrain(a / dt, -6.0f, 6.0f) - spinRate) * 0.35f;
      break;
    }
    case MO_TILT: tiltBy(dy * -0.011f, 0); tiltBy(0, dx * 0.011f); break;
    case MO_STRETCH: stretchBy(expf(dx * 0.009f), 1); stretchBy(1, expf(dy * -0.006f)); break;
    case MO_SIZE: sizeBy(expf((dx - dy) * 0.006f)); break;
    case MO_FOLD: foldBy((dx - dy) * 0.004f); break;
  }
}

void fingers() {
  uint32_t now = millis();
  float dt = (now - prevMs) / 1000.0f;
  prevMs = now;
  bool tap = touchDown && !wasDown, lift = !touchDown && wasDown;
  wasDown = touchDown;
  if (tap) {
    takeLead();
    fresh = true;
    downX = prevX = touchX;
    downY = prevY = touchY;
    dragging = false;
    movedMs = now;
    btnsUntil = now + 5000;
    if (page == PG_WALL) { tapWall(touchX, touchY); onBtn = true; }
    else if (page == PG_PLACE) { tapPlace(touchX, touchY); onBtn = true; }
    else { onBtn = tapPaper(touchX, touchY); if (!onBtn) spinRate = 0; }
  } else if (touchDown && leading && !onBtn && page == PG_PAPER) {
    btnsUntil = now + 5000;
    if (!dragging && abs(touchX - downX) + abs(touchY - downY) > 7) { dragging = true; prevX = touchX; prevY = touchY; }
    int dx = touchX - prevX, dy = touchY - prevY;
    if (dragging && (dx || dy)) { drag(dx, dy, (now - movedMs) / 1000.0f); movedMs = now; prevX = touchX; prevY = touchY; }
    else if (now - movedMs > 160) spinRate = 0;   // a finger held still stops the turn
  } else if (lift && !onBtn && page == PG_PAPER) {
    if (!dragging) { showBtns = !showBtns; fresh = true; }
    else if (mode != MO_SPIN || fabsf(spinRate) < 0.4f) spinRate = 0;
  }
  if (!touchDown && leading && page == PG_PAPER && spinRate != 0) spinBy(spinRate * min(dt, 0.1f));
  if (showBtns && page == PG_PAPER && now > btnsUntil) { showBtns = false; fresh = true; }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  detectBoard();
  screenInit();
  deckInit();
  if (touchBoard) touchInit();
  prefs.begin("foldwall", false);
  wallReset();
  LayoutPkt w;
  if (prefs.getBytes("wall", &w, sizeof(w)) == sizeof(w) && wallSane(w)) wall = w;
  paperReset();
  paperFold(pattern, fold);
  radioInit();
  bootMs = millis();
  btnsUntil = bootMs + 8000;
}

uint32_t lastDraw = 0;
void loop() {
  hear();
  touchRead();
  deckPoll();
  if (touchBoard) fingers();
  if (!leading) { if (page != PG_PAPER) { page = PG_PAPER; fresh = true; } spinRate = 0; }
  talk();
  wallKeep();
  uint32_t now = millis();
  // the map page counts screens as they come and go
  if (page != PG_PAPER && now - lastDraw > 400) fresh = true;
  if (!fresh) { delay(2); return; }
  fresh = false;
  lastDraw = now;
  if (leading) stateSend();     // everyone draws this step at the same time as this deck
  render();
}
