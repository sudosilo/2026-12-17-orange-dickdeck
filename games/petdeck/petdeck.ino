// Pet Deck for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// A pocket pixel pet. The pet engine is ported from the Tomatomo skin in sudosilo/kat-chat:
// the same egg, the same forms (blip, child, teen, adult), the same six species and the same
// pixel drawing. In Kat chat the pet grew with messages; here it grows with care.
// Feed it, play with it, clean up after it and turn the lights off so it can sleep.
// Tap the pet to pet it. The pet is saved in the deck's flash and lives on between visits.
// Back to the Dick Deck menu: MENU at the top, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "game_types.h"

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

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;
Preferences prefs;
bool onDeck = false;

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static inline uint16_t hex(uint32_t c) { return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF); }
static uint32_t mixc(uint32_t a, uint32_t b, float t) {
  int r = ((a >> 16) & 255) + (((int)((b >> 16) & 255) - (int)((a >> 16) & 255)) * t);
  int g = ((a >> 8) & 255) + (((int)((b >> 8) & 255) - (int)((a >> 8) & 255)) * t);
  int l = (a & 255) + (((int)(b & 255) - (int)(a & 255)) * t);
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)l;
}

// shell and screen colors from the Tomatomo defaults (ice blue shell, green LCD)
#define SHELL 0x3F86EA
#define LCD_BG 0xC3CDB3
#define LCD_INK 0x1D2A2C
#define C_TEXT hex(0xFFFFFF)
#define C_SOFT hex(0xDFEAFF)
#define C_BTN hex(0xF8FBFF)
#define C_BTNINK hex(0x173F8F)
#define C_BTNSH hex(0x7D98C8)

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


// ---------- the Tomatomo pet engine ----------
enum {
  F_CHEEKS = 1 << 0, F_ANTENNA = 1 << 1, F_FEET = 1 << 2, F_TUFT = 1 << 3, F_EARS = 1 << 4, F_ARMS = 1 << 5,
  F_BELLY = 1 << 6, F_TAIL = 1 << 7, F_HORNS = 1 << 8, F_SPIKES = 1 << 9, F_CROWN = 1 << 10, F_WINGS = 1 << 11,
  F_PATCH = 1 << 12, F_BROW = 1 << 13, F_WHISKERS = 1 << 14, F_BEAK = 1 << 15, F_WAVY = 1 << 16, F_BOLTS = 1 << 17
};

struct FormDef { const char *name; int rx, ry; uint32_t f; };
const FormDef FORMS[] = {
  { "BLIP", 4, 3, F_CHEEKS },
  { "SPROUT", 5, 5, F_ANTENNA | F_FEET }, { "SMUDGE", 5, 4, F_TUFT | F_FEET },
  { "PERKEAR", 6, 6, F_EARS | F_FEET | F_ARMS | F_BELLY }, { "ZIPPET", 6, 5, F_ANTENNA | F_TAIL | F_FEET | F_CHEEKS },
  { "GRUFFHORN", 7, 5, F_HORNS | F_FEET | F_ARMS }, { "SPIKELET", 6, 5, F_SPIKES | F_TAIL | F_FEET },
  { "REGALPUFF", 8, 8, F_CROWN | F_EARS | F_WINGS | F_BELLY | F_ARMS | F_FEET },
  { "MELLOWTAIL", 8, 7, F_EARS | F_TAIL | F_BELLY | F_ARMS | F_FEET | F_CHEEKS },
  { "SKYZIP", 7, 7, F_ANTENNA | F_WINGS | F_ARMS | F_FEET },
  { "CHONKLE", 10, 7, F_CHEEKS | F_FEET | F_BELLY | F_TUFT },
  { "BRAMBLEBACK", 8, 7, F_HORNS | F_TAIL | F_ARMS | F_FEET | F_PATCH },
  { "GRUMBLET", 8, 6, F_SPIKES | F_TAIL | F_FEET | F_PATCH | F_BROW }
};
struct SpeciesDef { const char *name; uint32_t add, rm; int dx, dy; bool sq; };
const SpeciesDef SPECIES[] = {
  { "PUFFBALL", 0, 0, 0, 0, false },
  { "CRITTER", F_EARS | F_WHISKERS, F_HORNS, 0, 0, false },
  { "BIRDIE", F_BEAK | F_WINGS, F_EARS | F_HORNS | F_ARMS | F_CHEEKS, -1, 1, false },
  { "DINO", F_SPIKES | F_TAIL, F_ANTENNA | F_TUFT | F_WINGS, 1, 0, false },
  { "GHOSTIE", F_WAVY, F_FEET | F_TAIL | F_ARMS, 0, 0, false },
  { "ROBO", F_BOLTS | F_ANTENNA, F_EARS | F_TUFT | F_SPIKES | F_HORNS | F_CHEEKS, 0, 0, true }
};
#define NSPECIES 6
const char *PET_NAMES[] = { "BUTTER", "MINT", "SKY", "ROSE", "LILAC", "PEACH", "CORAL", "SNOW" };
const uint32_t PET_COLS[] = { 0xFFD36E, 0x8FD16A, 0x7FD3FF, 0xFFB3C7, 0xB39DDB, 0xFFC98A, 0xFF7A6B, 0xF2F4F8 };
#define NCOLS 8

uint32_t fhash(uint32_t h) { h ^= h >> 16; h *= 0x7feb352d; h ^= h >> 15; h *= 0x846ca68b; h ^= h >> 16; return h; }

PetSave S;

int formIndex() {
  uint32_t n = S.care, h = fhash(S.seed);
  if (n < 10) return 0;
  if (n < 50) return 1 + h % 2;
  if (n < 200) return 3 + (h >> 3) % 4;
  return 7 + (h >> 5) % 6;
}
const char *stageName() { return S.care < 10 ? "BABY" : S.care < 50 ? "CHILD" : S.care < 200 ? "TEEN" : "ADULT"; }
int nextStage() { return S.care < 10 ? 10 : S.care < 50 ? 50 : S.care < 200 ? 200 : 0; }

Form getForm() {
  const FormDef &F = FORMS[formIndex()];
  const SpeciesDef &s = SPECIES[S.species % NSPECIES];
  Form o;
  o.f = (F.f & ~s.rm) | s.add;
  o.rx = max(3, F.rx + s.dx);
  o.ry = F.ry + s.dy;
  o.sq = s.sq;
  return o;
}

// pixel buffer: palette index per pixel, 0 is empty
#define GW 56
#define GH 32
#define PS 3
uint8_t G[GW * GH];
uint8_t PEN = 1, FPEN = 0;
void P(float fx, float fy, bool v = true) {
  int x = (int)roundf(fx), y = (int)roundf(fy);
  if (x < 0 || y < 0 || x >= GW || y >= GH) return;
  G[y * GW + x] = v ? PEN : FPEN;
}
void gclear() { memset(G, 0, sizeof(G)); }
void grect(int x, int y, int w, int h, bool v = true) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) P(x + i, y + j, v); }
void gbox(int x, int y, int w, int h) { for (int i = 0; i < w; i++) { P(x + i, y); P(x + i, y + h - 1); } for (int j = 0; j < h; j++) { P(x, y + j); P(x + w - 1, y + j); } }
void blit(const char *const *rows, int n, int x, int y, uint8_t pen) {
  uint8_t k = PEN; PEN = pen;
  for (int j = 0; j < n; j++) for (int i = 0; rows[j][i]; i++) if (rows[j][i] == '#') P(x + i, y + j);
  PEN = k;
}
void ellipseFill(int cx, int cy, int rx, int ry) {
  for (int y = -ry; y <= ry; y++) {
    int w = (int)roundf(rx * sqrtf(max(0.0f, 1.0f - (float)(y * y) / (float)(ry * ry))));
    for (int x = -w; x <= w; x++) P(cx + x, cy + y, false);
  }
}
void ellipseLine(int cx, int cy, int rx, int ry) {
  int n = (int)ceilf(max(rx, ry) * 8);
  for (int k = 0; k < n; k++) { float a = k / (float)n * 6.2831853f; P(cx + cosf(a) * rx, cy + sinf(a) * ry); }
}

const char *SPR_HEART[] = { ".#.#.", "#####", "#####", ".###.", "..#.." };
const char *SPR_BANG[] = { "#", "#", "#", ".", "#" };
const char *SPR_Q[] = { "##.", "..#", ".#.", "...", ".#." };
const char *SPR_Z[] = { "###", "..#", ".#.", "#..", "###" };
const char *SPR_POOP[] = { "..#..", ".###.", "#####" };
const char *SPR_FOOD[] = { ".###.", "#####", "#####", ".###." };
const char *SPR_BALL[] = { ".##.", "####", "####", ".##." };

enum { E_NORM, E_BLINK, E_SLEEP, E_HAPPY, E_SAD };
enum { M_AUTO, M_SMILE, M_GRIN, M_FROWN, M_OPEN, M_CHEW, M_NONE };

void drawPet(const Form &F, int cx, int by, int face, int fr, int expr, int mouth, bool wave) {
  int rx = F.rx, ry = F.ry, side = face ? face : 1;
  auto has = [&](uint32_t k) { return (F.f & k) != 0; };
  int cy = by - ry - ((has(F_FEET) || has(F_WAVY)) ? 2 : 1), top = cy - ry;
  auto yAt = [&](int dx) { return F.sq ? cy - ry : (int)roundf(cy - ry * sqrtf(max(0.0f, 1.0f - (float)(dx * dx) / (float)(rx * rx)))); };
  PEN = 2;
  if (has(F_TAIL)) {
    const int t[5][2] = { { 0, 2 }, { 1, 2 }, { 2, 1 }, { 2, 0 }, { 1, fr % 2 ? 0 : -1 } };
    for (auto &d : t) P(cx - side * (rx + 1 + d[0]), cy + d[1]);
  }
  if (has(F_WINGS)) {
    int up = fr % 2;
    const int w[6][2] = { { 1, 0 }, { 2, -1 - up }, { 3, -2 - up }, { 3, -1 }, { 2, 0 }, { 1, 1 } };
    for (int s = -1; s <= 1; s += 2) for (auto &d : w) P(cx + s * (rx + d[0]), cy + d[1] - 1);
  }
  FPEN = 3;
  if (F.sq) grect(cx - rx + 1, cy - ry + 1, 2 * rx - 1, 2 * ry - 1, false); else ellipseFill(cx, cy, rx, ry);
  if (has(F_BELLY)) { int brx = max(2, (int)roundf(rx * .45f)), bry = max(1, (int)roundf(ry * .3f)); FPEN = 4; ellipseFill(cx, cy + ry - bry, brx, bry); }
  FPEN = 0; PEN = 2;
  if (F.sq) { for (int i = -rx + 1; i <= rx - 1; i++) { P(cx + i, cy - ry); P(cx + i, cy + ry); } for (int j = -ry + 1; j <= ry - 1; j++) { P(cx - rx, cy + j); P(cx + rx, cy + j); } }
  else ellipseLine(cx, cy, rx, ry);
  if (has(F_FEET)) { int fx = max(1, (int)roundf(rx * .5f)); for (int s = -1; s <= 1; s += 2) { P(cx + s * fx, cy + ry + 1); P(cx + s * (fx + 1), cy + ry + 1); } }
  if (has(F_WAVY)) for (int dx = -rx + 1; dx <= rx - 1; dx++) if ((dx + fr) & 1) P(cx + dx, cy + ry + 1);
  if (has(F_EARS)) {
    int ex = (int)roundf(rx * .55f);
    const int e[5][2] = { { 0, -1 }, { 0, -2 }, { 1, -3 }, { 2, -2 }, { 2, -1 } };
    for (int s = -1; s <= 1; s += 2) { int x = cx + s * ex, b = yAt(ex); for (auto &d : e) P(x + s * d[0], b + d[1]); }
  }
  if (has(F_HORNS)) { int hx = (int)roundf(rx * .45f); for (int s = -1; s <= 1; s += 2) { int x = cx + s * hx, b = yAt(hx); P(x, b - 1); P(x + s, b - 2); P(x + s * 2, b - 3); } }
  if (has(F_ANTENNA)) { P(cx, top - 1); P(cx, top - 2); PEN = 9; grect(cx - 1 + fr % 2, top - 4, 2, 2); PEN = 2; }
  if (has(F_TUFT)) { P(cx, top - 1); P(cx + 1, top - 2); P(cx, top - 3); }
  if (has(F_SPIKES)) for (int dx = -rx + 2; dx <= rx - 2; dx += 3) { int y = yAt(dx); P(cx + dx, y - 1); P(cx + dx, y - 2); }
  if (has(F_CROWN)) { const char *c[] = { "#.#.#", "#####" }; blit(c, 2, cx - 2, top - 3, 19); }
  if (has(F_ARMS)) { bool w = wave && fr % 2; for (int s = -1; s <= 1; s += 2) { P(cx + s * (rx + 1), cy + 1); P(cx + s * (rx + 2), cy + (w ? 0 : 1)); if (w) P(cx + s * (rx + 2), cy - 1); } }
  if (has(F_BOLTS)) { PEN = 8; for (int s = -1; s <= 1; s += 2) { P(cx + s * (rx + 1), cy - 1); P(cx + s * (rx + 1), cy); } PEN = 2; }
  if (has(F_BELLY)) {
    int brx = max(2, (int)roundf(rx * .45f)), bry = max(1, (int)roundf(ry * .3f)), n = brx * 6;
    for (int k = 0; k <= n; k++) { float a = 3.14159f + k / (float)n * 3.14159f; P(cx + cosf(a) * brx, cy + ry + sinf(a) * bry * 2); }
  }
  if (has(F_PATCH)) { int x0 = cx - side * (int)roundf(rx * .55f); P(x0, cy - 1); P(x0 - side, cy); P(x0, cy + 1); P(x0 + side, cy + 2); }
  int sh = face * (rx > 5 ? 1 : 0), edx = max(2, (int)roundf(rx * .42f)), ey = cy - (int)roundf(ry * .25f);
  for (int s = -1; s <= 1; s += 2) {
    int x = cx + sh + s * edx; PEN = 1;
    if (expr == E_BLINK) { P(x - 1, ey + 1); P(x, ey + 1); }
    else if (expr == E_SLEEP) { P(x - 1, ey + 1); P(x, ey + 1); P(x + 1, ey + 1); }
    else if (expr == E_HAPPY) { P(x - 1, ey + 1); P(x, ey); P(x + 1, ey + 1); }
    else if (expr == E_SAD) { P(x, ey + 1); P(x - s, ey - 1); P(x + s, ey); }
    else { P(x, ey); P(x, ey + 1); }
    if (has(F_BROW) && expr != E_SLEEP) { P(x - s, ey - 1); P(x + s, ey - 2); }
    if (has(F_CHEEKS)) { PEN = 5; P(cx + sh + s * (edx + 1), ey + 2); }
    if (has(F_WHISKERS)) { PEN = 1; P(cx + s * (rx + 1), ey + 1); P(cx + s * (rx + 2), ey + 1); P(cx + s * (rx + 1), ey + 3); P(cx + s * (rx + 2), ey + 4); }
  }
  int mx = cx + sh, my = ey + (ry >= 5 ? 3 : 2);
  int m = mouth;
  if (m == M_AUTO) m = expr == E_HAPPY ? M_GRIN : expr == E_SAD ? M_FROWN : expr == E_SLEEP ? M_NONE : M_SMILE;
  if (has(F_BEAK)) {
    PEN = 20;
    if (m == M_OPEN || m == M_GRIN) { P(mx - 1, my); P(mx, my); P(mx + 1, my); P(mx - 1, my + 2); P(mx, my + 2); P(mx + 1, my + 2); }
    else { P(mx - 1, my); P(mx, my); P(mx + 1, my); P(mx, my + 1); }
    return;
  }
  PEN = 1;
  if (m == M_SMILE) { P(mx - 1, my); P(mx, my + 1); P(mx + 1, my); }
  else if (m == M_GRIN) { P(mx - 2, my); P(mx - 1, my + 1); P(mx, my + 1); P(mx + 1, my + 1); P(mx + 2, my); }
  else if (m == M_FROWN) { P(mx - 1, my + 1); P(mx, my); P(mx + 1, my + 1); }
  else if (m == M_OPEN) gbox(mx - 1, my, 3, 3);
  else if (m == M_CHEW) { P(mx - 1, my + 1); P(mx, my + 1); P(mx + 1, my + 1); }
}

void drawEgg(int cx, int by, int wob, int cracks) {
  int c = cx + wob, cy = by - 8;
  FPEN = 4; ellipseFill(c, cy, 5, 7); FPEN = 0; PEN = 1; ellipseLine(c, cy, 5, 7);
  PEN = 21; for (int i = -4; i <= 4; i++) P(c + i, cy + ((i & 1) ? 0 : 1));
  P(c - 2, cy - 4); P(c + 2, cy - 3); P(c, cy + 4); PEN = 1;
  if (cracks > 1) { P(c - 1, cy - 6); P(c, cy - 5); }
  if (cracks > 2) { P(c + 1, cy - 4); P(c + 2, cy - 5); }
  if (cracks > 3) { P(c - 3, cy - 2); P(c - 2, cy - 1); P(c - 3, cy); }
}

// paint the buffer onto the screen, grid style with ghost pixels like the LCD skin
void paintLcd(int ox, int oy, uint32_t fill, bool dim) {
  uint32_t bg = dim ? mixc(LCD_BG, 0x000000, .3f) : LCD_BG;
  uint16_t pal[22];
  for (int i = 0; i < 22; i++) pal[i] = hex(LCD_INK);
  pal[2] = hex(mixc(fill, 0x000000, .58f)); pal[3] = hex(fill); pal[4] = hex(mixc(fill, 0xFFFFFF, .55f));
  pal[5] = hex(0xFF8FB1); pal[8] = hex(0x8C939E); pal[9] = hex(0xE8384F); pal[19] = hex(0xF2B707); pal[20] = hex(0xFF9A2E); pal[21] = hex(0x2A6FDB);
  uint16_t ghost = hex(mixc(bg, LCD_INK, .08f));
  cv->fillRect(ox, oy, GW * PS, GH * PS, hex(bg));
  for (int j = 0; j < GH; j++) for (int i = 0; i < GW; i++) {
    uint8_t k = G[j * GW + i];
    if (k) cv->fillRect(ox + i * PS, oy + j * PS, PS - 1, PS - 1, pal[k]);
    else cv->fillRect(ox + i * PS, oy + j * PS, PS - 1, PS - 1, ghost);
  }
}

// ---------- care ----------
#define SAVE_MAGIC 0x50455444
uint32_t frameN = 0, lastSecond = 0, lastSave = 0;
int petX = 28, face = 1;
int evtKind = 0; uint32_t evtUntil = 0;   // 1 eat, 2 play, 3 pet, 4 clean, 5 no
int eggTaps = 0;
const char *msg = ""; uint32_t msgUntil = 0;
enum { EV_NONE, EV_EAT, EV_PLAY, EV_PET, EV_CLEAN, EV_NO };

void say(const char *m) { msg = m; msgUntil = millis() + 2200; }
void event(int k, uint32_t ms) { evtKind = k; evtUntil = millis() + ms; }

void newPet() {
  memset(&S, 0, sizeof(S));
  S.magic = SAVE_MAGIC;
  S.seed = esp_random();
  S.species = (fhash(S.seed) >> 9) % NSPECIES;
  S.color = (fhash(S.seed) >> 4) % NCOLS;
  S.hunger = 80; S.happy = 80; S.clean = 100; S.energy = 100;
  S.poopIn = 300;
  eggTaps = 0;
}
void savePet() { prefs.putBytes("pet", &S, sizeof(S)); lastSave = millis(); }
void loadPet() {
  if (prefs.getBytesLength("pet") == sizeof(S)) prefs.getBytes("pet", &S, sizeof(S));
  if (S.magic != SAVE_MAGIC) newPet();
}

void careTick() {   // once a second while the deck is on
  if (!S.hatched) return;
  S.aliveSec++;
  bool asleep = S.lights == 0;
  S.hunger = max(0.0f, S.hunger - (asleep ? 0.012f : 0.028f));
  S.happy = max(0.0f, S.happy - (asleep ? 0.008f : 0.033f) - (S.hunger < 20 ? 0.03f : 0) - S.poops * 0.02f);
  if (asleep) S.energy = min(100.0f, S.energy + 0.35f);
  else S.energy = max(0.0f, S.energy - 0.022f);
  S.clean = max(0.0f, 100.0f - S.poops * 34.0f);
  if (!asleep) {
    if (S.poopIn > 0) S.poopIn--;
    else if (S.poops < 3) { S.poops++; S.poopIn = 420 + esp_random() % 480; }
  }
}

void doFeed() {
  if (S.lights == 0) { say("SHHH, SLEEPING"); return; }
  if (S.hunger >= 95) { event(EV_NO, 1400); say("NOT HUNGRY"); return; }
  S.hunger = min(100.0f, S.hunger + 25); S.happy = min(100.0f, S.happy + 3);
  if (S.poopIn > 120) S.poopIn -= 60;
  S.care++; event(EV_EAT, 2600); say("YUM"); savePet();
}
void doPlay() {
  if (S.lights == 0) { say("SHHH, SLEEPING"); return; }
  if (S.energy < 10) { event(EV_NO, 1400); say("TOO TIRED"); return; }
  S.happy = min(100.0f, S.happy + 20); S.energy = max(0.0f, S.energy - 8); S.hunger = max(0.0f, S.hunger - 3);
  S.care++; event(EV_PLAY, 2600); say("WHEE"); savePet();
}
void doClean() {
  if (S.poops == 0) { say("ALREADY CLEAN"); return; }
  S.poops = 0; S.clean = 100; S.happy = min(100.0f, S.happy + 5);
  S.care++; event(EV_CLEAN, 1600); say("SPARKLING"); savePet();
}
void doLights() { S.lights = !S.lights; say(S.lights ? "GOOD MORNING" : "GOOD NIGHT"); savePet(); }
uint32_t lastPetMs = 0;
void doPet() {
  if (S.lights == 0) return;
  event(EV_PET, 1600);
  if (millis() - lastPetMs > 4000) { S.happy = min(100.0f, S.happy + 3); lastPetMs = millis(); }
}

// ---------- drawing ----------
#define LCD_X 2
#define LCD_Y 40
Btn bMenu = { 112, 6, 54, 20 };
Btn bFeed = { 8, 214, 76, 30 }, bPlay = { 88, 214, 76, 30 };
Btn bClean = { 8, 250, 76, 30 }, bLight = { 88, 250, 76, 30 };
Btn bColor = { 8, 288, 76, 24 }, bKind = { 88, 288, 76, 24 };

bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s, bool small = false) {
  cv->fillRoundRect(b.x, b.y + 3, b.w, b.h, 10, C_BTNSH);
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 10, C_BTN);
  int w = strlen(s) * 6;
  cv->setTextSize(1);
  cv->setTextColor(C_BTNINK);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}
void bar(int y, const char *label, float v) {
  cv->setTextSize(1);
  cv->setTextColor(C_TEXT);
  cv->setCursor(10, y);
  cv->print(label);
  int x = 62, w = SW - 72;
  cv->fillRoundRect(x, y - 1, w, 10, 4, hex(0x1C58C0));
  int f = (int)(w * v / 100.0f);
  uint16_t c = v < 25 ? hex(0xFF8A8A) : v < 50 ? hex(0xFFD98A) : hex(0xC8F5B0);
  if (f > 2) cv->fillRoundRect(x, y - 1, f, 10, 4, c);
}

void drawShell() {
  // vertical gradient like the clear shell
  for (int y = 0; y < SH; y++) {
    float t = y / (float)SH;
    uint32_t c = t < .46f ? mixc(mixc(SHELL, 0xFFFFFF, .45f), SHELL, t / .46f) : mixc(SHELL, mixc(SHELL, 0x000000, .32f), (t - .46f) / .54f);
    cv->drawFastHLine(0, y, SW, hex(c));
  }
}

void drawScene() {
  frameN++;
  gclear(); PEN = 1; FPEN = 0;
  uint32_t now = millis();
  bool ev = evtUntil > now;
  int slow = frameN / 4;
  if (!S.hatched) {
    int wob = (frameN % 12 < 2) ? ((frameN % 2) ? 1 : -1) : 0;
    if (eggTaps > 0 && frameN % 6 < 3) wob = (frameN % 2) ? 1 : -1;
    drawEgg(28, 30, wob, eggTaps);
    return;
  }
  Form F = getForm();
  bool sleeping = S.lights == 0;
  int pad = F.rx + 3 + ((F.f & F_TAIL) ? 3 : 0) + ((F.f & (F_WINGS | F_WHISKERS)) ? 3 : 0);
  if (frameN % 4 == 0 && !sleeping && !(ev && evtKind == EV_EAT)) {
    uint32_t r = esp_random() % 100;
    if (r < 15) face = -face;
    else if (r < 65) petX += face;
    if (petX < pad) { petX = pad; face = 1; }
    if (petX > GW - pad - 8) { petX = GW - pad - 8; face = -1; }
  }
  int expr = E_NORM, mouth = M_AUTO, hop = 0; bool wave = false;
  bool hungry = S.hunger < 25, gloomy = S.happy < 25 || S.poops >= 2;
  if (sleeping) expr = E_SLEEP;
  else if (ev) {
    if (evtKind == EV_EAT) { expr = E_HAPPY; mouth = frameN % 4 < 2 ? M_OPEN : M_CHEW; }
    else if (evtKind == EV_PLAY) { expr = E_HAPPY; hop = frameN % 4 < 2 ? 3 : 0; wave = true; }
    else if (evtKind == EV_PET || evtKind == EV_CLEAN) { expr = E_HAPPY; wave = true; hop = evtKind == EV_PET && frameN % 4 < 2 ? 1 : 0; }
    else if (evtKind == EV_NO) { expr = E_SAD; face = (frameN % 4 < 2) ? 1 : -1; }
  }
  else if (hungry || gloomy) expr = E_SAD;
  else if (frameN % 31 < 2) expr = E_BLINK;
  int by = 30;
  drawPet(F, petX, by - hop, sleeping ? 0 : face, slow, expr, mouth, wave);
  // poops along the floor on the right
  for (int i = 0; i < S.poops; i++) blit(SPR_POOP, 3, GW - 7 - i * 6, by - 3, 1);
  if (ev && evtKind == EV_EAT && frameN % 8 < 6) blit(SPR_FOOD, 4, max(0, petX - F.rx - 7), by - 5, 20);
  if (ev && evtKind == EV_PLAY) { int bx = petX + face * (F.rx + 4); blit(SPR_BALL, 4, constrain(bx, 0, GW - 4), by - 6 - (frameN % 8 < 4 ? 5 : 0), 9); }
  int topY = by - hop - F.ry * 2 - 3, ix = min(GW - 5, petX + F.rx + 3);
  if (sleeping) blit(SPR_Z, 5, ix, max(0, topY + 2 - slow % 3), 21);
  else if (ev && (evtKind == EV_PET || evtKind == EV_PLAY || evtKind == EV_EAT || evtKind == EV_CLEAN)) blit(SPR_HEART, 5, ix, max(0, topY + 2 - slow % 3), 9);
  else if (ev && evtKind == EV_NO) blit(SPR_Q, 5, ix, max(0, topY), 21);
  else if (hungry) blit(SPR_BANG, 5, ix, max(0, topY), 21);
}

void drawAll() {
  drawShell();
  cv->setTextSize(1);
  cv->setTextColor(C_TEXT);
  cv->setCursor(10, 8);
  cv->print("PET DECK");
  if (onDeck) drawBtn(bMenu, "MENU");
  cv->setTextColor(C_SOFT);
  cv->setCursor(10, 20);
  if (S.hatched) { cv->print(PET_NAMES[S.color]); cv->print(" "); cv->print(FORMS[formIndex()].name); }
  else cv->print("A NEW EGG");
  // bezel and LCD
  cv->fillRoundRect(LCD_X - 1, LCD_Y - 6, GW * PS + 4, GH * PS + 12, 8, hex(0x274A7E));
  drawScene();
  paintLcd(LCD_X + 1, LCD_Y, PET_COLS[S.color], S.lights == 0 && S.hatched);
  int y = LCD_Y + GH * PS + 10;
  if (!S.hatched) {
    textC("TAP THE EGG", y + 10, 1, C_TEXT);
    textC("TO HATCH IT", y + 24, 1, C_TEXT);
    char b[24]; snprintf(b, sizeof(b), "%s", SPECIES[S.species].name);
    textC(b, y + 44, 1, C_SOFT);
    drawBtn(bColor, "COLOR");
    drawBtn(bKind, "SPECIES");
    return;
  }
  if (millis() < msgUntil) { textC(msg, y, 1, C_TEXT); }
  else {
    char b[32];
    int nx = nextStage();
    if (nx) snprintf(b, sizeof(b), "%s  CARE %lu/%d", stageName(), (unsigned long)S.care, nx);
    else snprintf(b, sizeof(b), "%s  CARE %lu", stageName(), (unsigned long)S.care);
    textC(b, y, 1, C_SOFT);
  }
  bar(y + 14, "FOOD", S.hunger);
  bar(y + 28, "FUN", S.happy);
  bar(y + 42, "CLEAN", S.clean);
  bar(y + 56, "ENERGY", S.energy);
  drawBtn(bFeed, "FEED");
  drawBtn(bPlay, "PLAY");
  drawBtn(bClean, "CLEAN");
  drawBtn(bLight, S.lights ? "LIGHTS OFF" : "LIGHTS ON");
  drawBtn(bColor, "COLOR");
  drawBtn(bKind, "SPECIES");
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
  prefs.begin("petdeck", false);
  loadPet();
  if (S.hatched && S.lights == 0) say("STILL SLEEPING");
  lastSecond = millis();
}

bool wasDown = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 140) {   // the pet ticks at the same pace as in Kat chat
    touchRead();
    deckPoll();
    if (touchDown && !wasDown) {
      wasDown = true;
      int x = touchX, y = touchY;
      if (onDeck && inBtn(bMenu, x, y)) { savePet(); toMenu(); }
      bool onLcd = y >= LCD_Y && y < LCD_Y + GH * PS;
      if (!S.hatched) {
        if (onLcd) { eggTaps++; if (eggTaps >= 5) { S.hatched = 1; S.lights = 1; petX = 28; say("IT HATCHED"); event(EV_PET, 2000); savePet(); } }
        else if (inBtn(bColor, x, y)) { S.color = (S.color + 1) % NCOLS; savePet(); }
        else if (inBtn(bKind, x, y)) { S.species = (S.species + 1) % NSPECIES; savePet(); }
      } else {
        if (onLcd) doPet();
        else if (inBtn(bFeed, x, y)) doFeed();
        else if (inBtn(bPlay, x, y)) doPlay();
        else if (inBtn(bClean, x, y)) doClean();
        else if (inBtn(bLight, x, y)) doLights();
        else if (inBtn(bColor, x, y)) { S.color = (S.color + 1) % NCOLS; savePet(); }
        else if (inBtn(bKind, x, y)) { S.species = (S.species + 1) % NSPECIES; savePet(); }
      }
    } else if (!touchDown) wasDown = false;
    delay(5);
    return;
  }
  lastFrame = now;
  while (now - lastSecond >= 1000) { lastSecond += 1000; careTick(); }
  if (now - lastSave > 30000) savePet();
  drawAll();
  cv->flush();
}
