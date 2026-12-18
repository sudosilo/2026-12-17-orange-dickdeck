// Madness Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Port of the browser game sudosilo/welcome-to-the-madness, a teriyaki kitchen rush.
// Order tickets arrive across the top: noodles, a protein and veggies per bowl.
// Tap an empty grill to start the next item an order needs. Tap again when the ring reaches green to pull it;
// the first part of the green is a perfect pull that grows the combo. Tap too early and it is tossed raw,
// wait too long and it burns (tap to scrape). A bowl serves itself when complete.
// Customers who wait too long walk out; three walkouts end the shift. Levels speed things up.
// Back to the Dick Deck menu: MENU on the title or results screen, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "game_types.h"
#include "deck_scores.h"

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
DeckScores scores;
bool onDeck = false;

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static inline uint16_t hex(uint32_t c) { return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF); }
uint16_t mix(uint32_t a, uint32_t b, float t) {
  t = constrain(t, 0.0f, 1.0f);
  int ar = a >> 16, ag = (a >> 8) & 0xFF, ab = a & 0xFF, br = b >> 16, bg = (b >> 8) & 0xFF, bb = b & 0xFF;
  return rgb(ar + (br - ar) * t, ag + (bg - ag) * t, ab + (bb - ab) * t);
}

// the browser game's kitchen colors
#define C_WALL hex(0xE4EEEA)
#define C_GROUT hex(0xCFDDD7)
#define C_INK hex(0x22201D)
#define C_PAPER 0xFFFF
#define C_RED hex(0xC7361F)
#define C_GREEN hex(0x2E8B4A)
#define C_GOLD hex(0xE59A1C)
#define C_STEEL hex(0xC4CACF)
#define C_MUTED hex(0x8A938F)
const uint32_t TAGS[4] = { 0x2F6FD0, 0x8B4FC9, 0x14958A, 0xD9711C };
#define BURNT 0x2B211C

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


// ---------- foods ----------
enum { NOODLES, CHICKEN, STEAK, SALMON, TOFU, VEGGIES, NFOOD };
struct Food { const char *name; float cook, window; uint32_t raw, cooked; };
const Food FOODS[NFOOD] = {
  { "YAKISOBA", 6.0f, 2.6f, 0xE8D9A0, 0xC98A3A },
  { "CHICKEN", 5.0f, 2.2f, 0xF2C9A0, 0xB86A2A },
  { "STEAK", 7.0f, 2.0f, 0xC8505A, 0x6B3420 },
  { "SALMON", 4.0f, 1.8f, 0xF59A7A, 0xC0603A },
  { "TOFU", 3.5f, 1.8f, 0xF3EEDC, 0xD8A050 },
  { "VEGGIES", 2.5f, 2.2f, 0x8FD19E, 0x3E8F4A },
};
const char *ORDER_NAMES[4] = { "CHICKEN TERIYAKI", "STEAK TERIYAKI", "TERIYAKI SALMON", "SPICY TOFU" };
#define PERFECT 0.45f
enum { G_EMPTY, G_COOKING, G_READY, G_BURNT };

#define MAXORD 3
Order orders[MAXORD];
Grill grills[4];
Floater floats[6];
int score, served, level, hearts, combo, tagIdx, frameN;
float nextOrderIn;
char toast[28];
int toastT = 0;
uint8_t state = 0;   // 0 title, 1 shift, 2 results
int overT = 0, newRank = -1;

float frand(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFF) / 65535.0f; }
float patienceFor() { return max(17.0f, 36 - (level - 1) * 3.2f); }
float spawnGap() { return max(4.8f, 11 - (level - 1) * 1.3f); }
int maxOrders() { return level >= 2 ? 3 : 2; }
float mult() { return 1 + min(combo, 8) * 0.25f; }
void say(const char *t) { strncpy(toast, t, sizeof(toast) - 1); toast[sizeof(toast) - 1] = 0; toastT = 95; }
void floater(int x, int y, uint16_t c, const char *t) {
  int s = 0;
  for (int i = 0; i < 6; i++) if (floats[i].life < floats[s].life) s = i;
  floats[s].x = x; floats[s].y = y; floats[s].c = c; floats[s].life = 60;
  strncpy(floats[s].t, t, sizeof(floats[s].t) - 1); floats[s].t[sizeof(floats[s].t) - 1] = 0;
}

// ---------- layout ----------
#define HUD 22
#define TICKET_Y 24
#define TICKET_H 30
#define GRILL_Y (TICKET_Y + MAXORD * (TICKET_H + 3) + 6)
void grillRect(int i, int &x, int &y, int &w, int &h) {
  int pad = 6;
  w = (SW - pad * 3) / 2;
  h = (SH - GRILL_Y - pad * 3 - 14) / 2;
  x = pad + (i % 2) * (w + pad);
  y = GRILL_Y + pad + (i / 2) * (h + pad);
}

void newShift() {
  score = 0; served = 0; level = 1; hearts = 3; combo = 0; tagIdx = 0; frameN = 0; newRank = -1;
  nextOrderIn = 1.2f;
  for (int i = 0; i < MAXORD; i++) orders[i].live = false;
  for (int i = 0; i < 4; i++) grills[i] = { G_EMPTY, 0, -1, 0, 0 };
  for (int i = 0; i < 6; i++) floats[i].life = 0;
  say("ORDERS INCOMING");
}

void makeOrder(Order &o) {
  int protein = CHICKEN + esp_random() % 4;
  o.live = true;
  o.nNeeds = 0;
  o.needs[o.nNeeds++] = NOODLES;
  o.needs[o.nNeeds++] = protein;
  o.nameIdx = protein - CHICKEN;
  if (level >= 4 && frand(0, 1) < 0.35f) {
    int extra = CHICKEN + esp_random() % 4;
    if (extra != protein) { o.needs[o.nNeeds++] = extra; o.nameIdx = 255; }
  }
  o.needs[o.nNeeds++] = VEGGIES;
  o.got = 0;
  o.maxPatience = o.patience = patienceFor() + (o.nNeeds - 3) * 6;
  o.tag = hex(TAGS[tagIdx++ % 4]);
}

int liveOrders() { int n = 0; for (int i = 0; i < MAXORD; i++) if (orders[i].live) n++; return n; }

// next item an order still needs that no grill is already making
bool nextJob(int &ord, int &food) {
  for (int i = 0; i < MAXORD; i++) {
    Order &o = orders[i];
    if (!o.live) continue;
    for (int j = 0; j < o.nNeeds; j++) {
      if (o.got & (1 << j)) continue;
      bool busy = false;
      for (int g = 0; g < 4; g++) if ((grills[g].status == G_COOKING || grills[g].status == G_READY) && grills[g].order == i && grills[g].food == o.needs[j]) busy = true;
      // two of the same protein in one bowl: count grills already on it
      if (busy) {
        int want = 0, making = 0;
        for (int k = 0; k < o.nNeeds; k++) if (o.needs[k] == o.needs[j] && !(o.got & (1 << k))) want++;
        for (int g = 0; g < 4; g++) if ((grills[g].status == G_COOKING || grills[g].status == G_READY) && grills[g].order == i && grills[g].food == o.needs[j]) making++;
        if (making >= want) continue;
      }
      ord = i; food = o.needs[j];
      return true;
    }
  }
  return false;
}

void serveIfDone(int i) {
  Order &o = orders[i];
  if (!o.live || o.got != (1 << o.nNeeds) - 1) return;
  int bonus = (int)(o.patience / o.maxPatience * 60);
  score += 50 + bonus;
  served++;
  o.live = false;
  char t[28]; snprintf(t, sizeof(t), "SERVED +%d", 50 + bonus); say(t);
  if (served % 5 == 0) { level++; char l[28]; snprintf(l, sizeof(l), "LEVEL %d RUSH", level); say(l); }
}

void deliver(Grill &g, int gi) {
  const Food &f = FOODS[g.food];
  bool perfect = g.t <= f.cook + f.window * PERFECT;
  int target = -1, slot = -1;
  auto findSlot = [&](int oi) {
    Order &o = orders[oi];
    if (!o.live) return -1;
    for (int j = 0; j < o.nNeeds; j++) if (o.needs[j] == g.food && !(o.got & (1 << j))) return j;
    return -1;
  };
  if (g.order >= 0 && (slot = findSlot(g.order)) >= 0) target = g.order;
  else for (int k = 0; k < MAXORD && target < 0; k++) if ((slot = findSlot(k)) >= 0) target = k;
  int x, y, w, h; grillRect(gi, x, y, w, h);
  if (target < 0) { say("NO BOWL NEEDS THAT"); g = { G_EMPTY, 0, -1, 0, 0 }; return; }
  orders[target].got |= (1 << slot);
  combo = perfect ? combo + 1 : 0;
  int pts = (int)roundf((perfect ? 50 : 25) * mult());
  score += pts;
  char t[16]; snprintf(t, sizeof(t), "%s+%d", perfect ? "PERFECT " : "", pts);
  floater(x + 4, y + h / 2, perfect ? C_GREEN : C_INK, t);
  g = { G_EMPTY, 0, -1, 0, 0 };
  serveIfDone(target);
}

void tapGrill(int i) {
  Grill &g = grills[i];
  if (g.status == G_EMPTY) {
    int ord, food;
    if (!nextJob(ord, food)) { say("NOTHING TO COOK YET"); g.shake = 0.3f; return; }
    g = { G_COOKING, (uint8_t)food, (int8_t)ord, 0, 0 };
  } else if (g.status == G_COOKING) {
    char t[28]; snprintf(t, sizeof(t), "RAW %s TOSSED", FOODS[g.food].name); say(t);
    combo = 0;
    g = { G_EMPTY, 0, -1, 0, 0.4f };
  } else if (g.status == G_READY) {
    deliver(g, i);
  } else {
    say("SCRAPED THE GRILL");
    g = { G_EMPTY, 0, -1, 0, 0 };
  }
}

void update(float dt) {
  frameN++;
  if (toastT > 0) toastT--;
  for (int i = 0; i < 6; i++) if (floats[i].life > 0) { floats[i].life--; floats[i].y -= 0.5f; }
  nextOrderIn -= dt;
  if (nextOrderIn <= 0 && liveOrders() < maxOrders()) {
    for (int i = 0; i < MAXORD; i++) if (!orders[i].live) { makeOrder(orders[i]); break; }
    nextOrderIn = spawnGap();
  }
  for (int i = 0; i < MAXORD; i++) {
    Order &o = orders[i];
    if (!o.live) continue;
    o.patience -= dt;
    if (o.patience <= 0) {
      o.live = false;
      hearts--;
      combo = 0;
      say("A CUSTOMER WALKED OUT");
      for (int g = 0; g < 4; g++) if (grills[g].order == i) grills[g].order = -1;
      if (hearts <= 0) { state = 2; overT = 0; newRank = scores.add(score); return; }
    }
  }
  for (int i = 0; i < 4; i++) {
    Grill &g = grills[i];
    if (g.shake > 0) g.shake -= dt;
    if (g.status == G_COOKING || g.status == G_READY) {
      g.t += dt;
      const Food &f = FOODS[g.food];
      if (g.t >= f.cook + f.window) { g.status = G_BURNT; combo = 0; char t[28]; snprintf(t, sizeof(t), "%s BURNT", f.name); say(t); }
      else if (g.t >= f.cook) g.status = G_READY;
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

void heart(int x, int y, uint16_t c) {
  cv->fillCircle(x - 2, y, 2, c); cv->fillCircle(x + 2, y, 2, c);
  cv->fillTriangle(x - 4, y + 1, x + 4, y + 1, x, y + 6, c);
}

void drawFood(int cx, int cy, int food, float d, float b, int s) {
  uint16_t c = b > 0 ? mix(FOODS[food].cooked, BURNT, b) : mix(FOODS[food].raw, FOODS[food].cooked, d);
  switch (food) {
    case NOODLES: for (int k = -2; k <= 2; k++) cv->drawLine(cx - s, cy + k * 3, cx + s, cy + k * 3 + (k % 2 ? 2 : -2), c); break;
    case VEGGIES: cv->fillCircle(cx - s / 2, cy, s / 2, c); cv->fillCircle(cx + s / 2, cy + 2, s / 2, c); cv->fillCircle(cx, cy - s / 2, s / 2, c); break;
    case SALMON: cv->fillRoundRect(cx - s, cy - s / 2, s * 2, s, 4, c); cv->drawLine(cx - s + 3, cy, cx + s - 3, cy, mix(0xFFFFFF, 0xFFFFFF, 0)); break;
    case TOFU: cv->fillRect(cx - s + 2, cy - s / 2, s - 2, s - 2, c); cv->fillRect(cx + 1, cy - s / 2 + 2, s - 2, s - 2, c); break;
    default: cv->fillRoundRect(cx - s, cy - s / 2, s * 2, s, 6, c); for (int k = -1; k <= 1; k++) cv->drawLine(cx + k * 6 - 3, cy - s / 2 + 2, cx + k * 6 + 3, cy + s / 2 - 2, mix(0x000000, 0x000000, 0)); break;
  }
}

void drawGame() {
  cv->fillScreen(C_WALL);
  for (int y = HUD; y < SH; y += 16) cv->drawFastHLine(0, y, SW, C_GROUT);
  // HUD
  cv->fillRect(0, 0, SW, HUD, C_RED);
  char b[32];
  snprintf(b, sizeof(b), "%d", score);
  cv->setTextSize(2);
  cv->setTextColor(C_PAPER);
  cv->setCursor(4, 3);
  cv->print(b);
  if (combo >= 2) {
    snprintf(b, sizeof(b), "x%.2f", mult());
    cv->setTextSize(1);
    cv->setCursor(4 + strlen(b) * 0 + 70, 8);
    cv->print(b);
  }
  for (int i = 0; i < 3; i++) heart(SW - 10 - i * 12, 7, i < hearts ? C_PAPER : hex(0x8F2414));
  // tickets
  for (int i = 0; i < MAXORD; i++) {
    int y = TICKET_Y + i * (TICKET_H + 3);
    Order &o = orders[i];
    if (!o.live) { cv->drawRoundRect(4, y, SW - 8, TICKET_H, 4, C_GROUT); continue; }
    float p = o.patience / o.maxPatience;
    bool warn = p < 0.3f && (frameN / 10) % 2;
    cv->fillRoundRect(4, y, SW - 8, TICKET_H, 4, warn ? hex(0xFCE3DE) : C_PAPER);
    cv->fillRect(4, y, 4, TICKET_H, o.tag);
    cv->setTextSize(1);
    cv->setTextColor(C_INK);
    cv->setCursor(12, y + 3);
    cv->print(o.nameIdx == 255 ? "MADNESS BOWL" : ORDER_NAMES[o.nameIdx]);
    for (int j = 0; j < o.nNeeds; j++) {
      bool got = o.got & (1 << j);
      int x = 12 + j * 38;
      cv->setTextColor(got ? C_GREEN : C_MUTED);
      cv->setCursor(x, y + 14);
      char sn[6]; strncpy(sn, FOODS[o.needs[j]].name, 4); sn[4] = 0;
      cv->print(sn);
      if (got) cv->drawFastHLine(x, y + 18, 24, C_GREEN);
    }
    cv->fillRect(8, y + TICKET_H - 4, (int)((SW - 16) * p), 3, p < 0.3f ? C_RED : (p < 0.6f ? C_GOLD : C_GREEN));
  }
  // grills
  for (int i = 0; i < 4; i++) {
    int x, y, w, h; grillRect(i, x, y, w, h);
    Grill &g = grills[i];
    if (g.shake > 0) x += (frameN % 2) ? 2 : -2;
    uint16_t face = g.status == G_BURNT ? hex(0x4A403B) : (g.status == G_READY ? hex(0xD9EDDF) : C_STEEL);
    cv->fillRoundRect(x, y, w, h, 8, face);
    cv->drawRoundRect(x, y, w, h, 8, g.status == G_READY ? C_GREEN : (g.status == G_BURNT ? C_INK : hex(0x959DA4)));
    for (int k = 1; k < 4; k++) cv->drawFastHLine(x + 6, y + k * h / 4, w - 12, g.status == G_BURNT ? hex(0x3A322E) : hex(0xB3BAC0));
    int cx = x + w / 2, cy = y + h / 2 - 4;
    if (g.status == G_EMPTY) {
      cv->setTextSize(1);
      cv->setTextColor(C_MUTED);
      cv->setCursor(cx - 21, cy - 4);
      cv->print("TAP TO");
      cv->setCursor(cx - 12, cy + 6);
      cv->print("COOK");
      continue;
    }
    const Food &f = FOODS[g.food];
    float total = f.cook + f.window;
    int r = min(w, h) / 2 - 8;
    // doneness ring: gray track, green perfect zone, gold late zone, progress on top
    cv->drawCircle(cx, cy, r, hex(0x9AA3AA));
    float a0 = 270;
    auto seg = [&](float t0, float t1, uint16_t c) {
      float s0 = a0 + t0 / total * 360, s1 = a0 + t1 / total * 360;
      // split at 360 so every arc stays inside one turn
      if (s0 >= 360) { s0 -= 360; s1 -= 360; }
      if (s1 > 360) { cv->fillArc(cx, cy, r, r - 3, s0, 360, c); cv->fillArc(cx, cy, r, r - 3, 0, s1 - 360, c); }
      else cv->fillArc(cx, cy, r, r - 3, s0, s1, c);
    };
    seg(f.cook, f.cook + f.window * PERFECT, hex(0x7FC495));
    seg(f.cook + f.window * PERFECT, total, hex(0xF0C878));
    float tt = min(g.t, total);
    if (tt > 0.02f) seg(0, tt, g.status == G_BURNT ? C_INK : (g.status == G_READY ? (g.t <= f.cook + f.window * PERFECT ? C_GREEN : C_GOLD) : C_GOLD));
    drawFood(cx, cy, g.food, min(1.0f, g.t / f.cook), g.status == G_BURNT ? 1.0f : 0, r / 2);
    cv->setTextSize(1);
    cv->setTextColor(g.status == G_BURNT ? C_PAPER : C_INK);
    const char *lab = g.status == G_BURNT ? "SCRAPE" : (g.status == G_READY ? "PULL" : f.name);
    cv->setCursor(cx - strlen(lab) * 3, y + h - 12);
    cv->print(lab);
  }
  for (int i = 0; i < 6; i++) if (floats[i].life > 0) { cv->setTextSize(1); cv->setTextColor(floats[i].c); cv->setCursor((int)floats[i].x, (int)floats[i].y); cv->print(floats[i].t); }
  if (toastT > 0) textC(toast, SH - 11, 1, C_INK);
}

Btn bMenu = { 112, 28, 56, 22 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 5, C_PAPER);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 5, C_INK);
  int w = strlen(s) * 6;
  cv->setTextSize(1);
  cv->setTextColor(C_INK);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}

void drawTitle() {
  frameN++;
  cv->fillScreen(C_WALL);
  for (int y = 0; y < SH; y += 16) cv->drawFastHLine(0, y, SW, C_GROUT);
  cv->fillRect(0, 0, SW, 22, C_RED);
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("WELCOME TO THE", 70, 1, C_INK);
  textC("MAD", 86, 5, C_RED);
  textC("NESS", 128, 4, C_INK);
  float t = fmodf(frameN / 60.0f, 7.0f);
  drawFood(SW / 2, 186, STEAK, min(1.0f, t / 5.0f), t > 6.2f ? 1.0f : 0, 16);
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 212, 1, C_INK);
  if ((millis() / 500) % 2) textC("TAP TO OPEN THE KITCHEN", 230, 1, C_INK);
  textC("TAP A GRILL TO COOK", 260, 1, C_MUTED);
  textC("TAP AGAIN IN THE GREEN", 274, 1, C_MUTED);
}

void drawResults() {
  drawGame();
  cv->fillRoundRect(10, 40, SW - 20, 236, 10, C_PAPER);
  cv->drawRoundRect(10, 40, SW - 20, 236, 10, C_RED);
  textC("SHIFT OVER", 52, 2, C_RED);
  char b[32];
  snprintf(b, sizeof(b), "%d", score);
  textC(b, 76, 2, C_INK);
  snprintf(b, sizeof(b), "%d BOWLS SERVED", served);
  textC(b, 96, 1, C_MUTED);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 108, 1, C_GREEN);
  textC("HIGH SCORES", 124, 1, C_MUTED);
  cv->drawFastHLine(24, 135, SW - 48, C_GROUT);
  for (int i = 0; i < scores.count; i++) {
    cv->setTextSize(1);
    cv->setTextColor(i == newRank ? C_GREEN : C_INK);
    cv->setCursor(22, 142 + i * 16);
    cv->print(scores.list[i].tag);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    cv->setCursor(SW - 22 - strlen(b) * 6, 142 + i * 16);
    cv->print(b);
  }
  if (scores.count == 0) textC("NONE YET", 146, 1, C_MUTED);
  if (overT > 40 && (millis() / 500) % 2) textC("TAP FOR ANOTHER SHIFT", 250, 1, C_INK);
  if (onDeck) drawBtn(bMenu, "MENU");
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
  prefs.begin("madness", false);
  scores.begin(prefs);
  newShift();
}

bool wasDown = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(1); return; }
  float dt = min(0.05f, (now - lastFrame) / 1000.0f);
  lastFrame = now;
  touchRead();
  deckPoll();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;

  if (state == 0) {
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      newShift();
      state = 1;
    }
    drawTitle();
  } else if (state == 1) {
    if (tap) for (int i = 0; i < 4; i++) { int x, y, w, h; grillRect(i, x, y, w, h); if (touchX >= x && touchX < x + w && touchY >= y && touchY < y + h) tapGrill(i); }
    update(dt);
    drawGame();
  } else {
    overT++;
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      if (overT > 40) state = 0;
    }
    drawResults();
  }
  cv->flush();
}
