// Madness Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Port of the browser game sudosilo/welcome-to-the-madness, a teriyaki kitchen rush.
// Order tickets arrive across the top: noodles, a protein and veggies per bowl.
// Tap an empty grill to start the next item an order needs. Tap again when the ring reaches green to pull it;
// the first part of the green is a perfect pull that grows the combo. Tap too early and it is tossed raw,
// wait too long and it burns (tap to scrape). A bowl serves itself when complete.
// PURPLE EDIT: some orders want a soda. Hold the soda bar to pour and let go in the green; past the rim it spills.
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
enum { NOODLES, CHICKEN, STEAK, SALMON, TOFU, VEGGIES, NFOOD, SODA = NFOOD };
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

// PURPLE EDIT: soda fountain and kitchen effects
const uint32_t FLAVORS[3] = { 0x6B2E1A, 0xF08A24, 0x7B3FB0 };
const uint32_t SKINS[6] = { 0xF1C9A5, 0xD9A27A, 0xB57A52, 0x8C5A3C, 0xF3D6C0, 0x6E4630 };
#define POUR_SECONDS 1.9f
#define SODA_OK 0.62f
#define SODA_GREEN 0.78f
#define SODA_LATE 0.92f
#define NPUFF 26
Puff puffs[NPUFF];
float sodaFill = 0;
uint8_t sodaFlavor = 0;
bool sodaPour = false;
int spillT = 0;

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
#define GRILL_Y (TICKET_Y + MAXORD * (TICKET_H + 3) - 2)
#define SODA_X 6
#define SODA_Y 272
#define SODA_W (SW - 12)
#define SODA_H 35
void grillRect(int i, int &x, int &y, int &w, int &h) {
  int pad = 6;
  w = (SW - pad * 3) / 2;
  h = (SODA_Y - GRILL_Y - pad * 3) / 2;
  x = pad + (i % 2) * (w + pad);
  y = GRILL_Y + pad + (i / 2) * (h + pad);
}

void newShift() {
  score = 0; served = 0; level = 1; hearts = 3; combo = 0; tagIdx = 0; frameN = 0; newRank = -1;
  nextOrderIn = 1.2f;
  for (int i = 0; i < MAXORD; i++) orders[i].live = false;
  for (int i = 0; i < 4; i++) grills[i] = { G_EMPTY, 0, -1, 0, 0 };
  for (int i = 0; i < 6; i++) floats[i].life = 0;
  for (int i = 0; i < NPUFF; i++) puffs[i].life = 0;
  sodaFill = 0; sodaPour = false; spillT = 0;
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
  o.skin = esp_random() % 6;
  o.flavor = esp_random() % 3;
  if (served > 0 && frand(0, 1) < 0.5f) o.needs[o.nNeeds++] = SODA;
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
      if (o.needs[j] == SODA || (o.got & (1 << j))) continue;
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

// PURPLE EDIT: kind 0 steam, 1 smoke, 2 spark
void puff(float x, float y, uint8_t kind) {
  int k = 0;
  for (int i = 0; i < NPUFF; i++) if (puffs[i].life < puffs[k].life) k = i;
  Puff &p = puffs[k];
  p.x = x; p.y = y; p.vx = frand(-0.25f, 0.25f); p.vy = -frand(0.4f, 0.8f); p.kind = kind;
  p.life = p.full = 26 + esp_random() % 14;
}
void sparks(int x, int y) {
  static const int8_t D[8][2] = { { 3, 0 }, { 2, 2 }, { 0, 3 }, { -2, 2 }, { -3, 0 }, { -2, -2 }, { 0, -3 }, { 2, -2 } };
  for (int i = 0; i < 8; i++) {
    puff(x, y, 2);
    for (int k = 0; k < NPUFF; k++) if (puffs[k].kind == 2 && puffs[k].life == puffs[k].full && puffs[k].x == x && puffs[k].y == y && puffs[k].full != 16) {
      puffs[k].vx = D[i][0]; puffs[k].vy = D[i][1]; puffs[k].life = puffs[k].full = 16; break;
    }
  }
}

// ---------- soda ----------
int sodaOrder(int &slot) {
  int best = -1;
  for (int i = 0; i < MAXORD; i++) {
    if (!orders[i].live) continue;
    for (int j = 0; j < orders[i].nNeeds; j++)
      if (orders[i].needs[j] == SODA && !(orders[i].got & (1 << j)) && (best < 0 || orders[i].patience < orders[best].patience)) { best = i; slot = j; }
  }
  return best;
}
void sodaPress() {
  int slot, o = sodaOrder(slot);
  if (o < 0) { say("NO SODA ORDERED YET"); return; }
  if (sodaFill <= 0) sodaFlavor = orders[o].flavor;
  sodaPour = true;
}
void sodaRelease() {
  sodaPour = false;
  if (sodaFill < SODA_OK) { say("HOLD TO KEEP POURING"); return; }
  int slot, o = sodaOrder(slot);
  if (o < 0) { say("NOBODY WANTS IT NOW"); return; }
  bool perfect = sodaFill >= SODA_GREEN && sodaFill < SODA_LATE;
  orders[o].got |= (1 << slot);
  combo = perfect ? combo + 1 : 0;
  int pts = (int)roundf((perfect ? 50 : 25) * mult());
  score += pts;
  char t[16]; snprintf(t, sizeof(t), "%s+%d", perfect ? "PERFECT " : "", pts);
  floater(SODA_X + 50, SODA_Y - 6, perfect ? C_GREEN : C_INK, t);
  if (perfect) sparks(SODA_X + 20, SODA_Y + 16);
  sodaFill = 0;
  serveIfDone(o);
}
void sodaUpdate(float dt) {
  if (spillT > 0) spillT--;
  if (!sodaPour) return;
  sodaFill += dt / POUR_SECONDS;
  if (sodaFill >= 1) { sodaFill = 0; sodaPour = false; spillT = 45; combo = 0; say("SODA ALL OVER THE FLOOR"); }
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
  if (perfect) sparks(x + w / 2, y + h / 2 - 5);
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
    int x, y, w, h; grillRect(i, x, y, w, h);
    for (int k = 0; k < 5; k++) puff(x + w / 2 + frand(-14, 14), y + h / 2, 1);
    g = { G_EMPTY, 0, -1, 0, 0 };
  }
}

void update(float dt) {
  frameN++;
  if (toastT > 0) toastT--;
  for (int i = 0; i < 6; i++) if (floats[i].life > 0) { floats[i].life--; floats[i].y -= 0.5f; }
  for (int i = 0; i < NPUFF; i++) if (puffs[i].life > 0) { puffs[i].life--; puffs[i].x += puffs[i].vx; puffs[i].y += puffs[i].vy; }
  sodaUpdate(dt);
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
      if ((frameN + i * 5) % 14 == 0) { int x, y, w, h; grillRect(i, x, y, w, h); puff(x + w / 2 + frand(-12, 12), y + h / 2 - 10, 0); }
      const Food &f = FOODS[g.food];
      if (g.t >= f.cook + f.window) { g.status = G_BURNT; combo = 0; char t[28]; snprintf(t, sizeof(t), "%s BURNT", f.name); say(t); }
      else if (g.t >= f.cook) g.status = G_READY;
    } else if (g.status == G_BURNT && (frameN + i * 5) % 9 == 0) { int x, y, w, h; grillRect(i, x, y, w, h); puff(x + w / 2 + frand(-12, 12), y + h / 2 - 8, 1); }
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

// ---------- PURPLE EDIT: food art ----------
// d is how cooked, b is how burnt, s is half the width. gFade washes a picture out toward the ticket paper.
float gFade = 0;
uint32_t mix32(uint32_t a, uint32_t b, float t) {
  // whole number math, the C6 has no float unit
  int k = constrain((int)(t * 256), 0, 256), j = 256 - k;
  return ((((a & 0xFF00FF) * j + (b & 0xFF00FF) * k) >> 8) & 0xFF00FF) | ((((a >> 8 & 0xFF) * j + (b >> 8 & 0xFF) * k) & 0xFF00));
}
uint16_t tint(uint32_t raw, uint32_t cooked, float d, float b) {
  uint32_t c = b > 0 ? mix32(cooked, BURNT, b * 0.9f) : mix32(raw, cooked, d);
  return hex(gFade > 0 ? mix32(c, 0xFFFFFF, gFade) : c);
}
void thick(int x0, int y0, int x1, int y1, int w, uint16_t c) {
  bool flat = abs(x1 - x0) > abs(y1 - y0);
  for (int k = 0; k < w; k++) {
    int o = k - w / 2;
    if (flat) cv->drawLine(x0, y0 + o, x1, y1 + o, c); else cv->drawLine(x0 + o, y0, x1 + o, y1, c);
  }
}
void cube(int x, int y, int a, uint16_t top, uint16_t left, uint16_t right) {
  int q = max(1, a / 2);
  cv->fillTriangle(x - a, y, x, y + q, x - a, y + a, left);
  cv->fillTriangle(x, y + q, x, y + q + a, x - a, y + a, left);
  cv->fillTriangle(x + a, y, x, y + q, x + a, y + a, right);
  cv->fillTriangle(x, y + q, x, y + q + a, x + a, y + a, right);
  cv->fillTriangle(x - a, y, x + a, y, x, y - q, top);
  cv->fillTriangle(x - a, y, x + a, y, x, y + q, top);
}
void drawSoda(int cx, int cy, int s, uint32_t flavor, float fill) {
  // cup tapers toward the bottom; fill runs 0 to 1
  int top = cy - s + 2, bot = cy + s, half = max(3, s * 5 / 8);
  for (int y = top; y <= bot; y++) {
    int hw = half - (y - top) * half / (4 * (bot - top));
    bool wet = (bot - y) < fill * (bot - top);
    cv->drawFastHLine(cx - hw, y, hw * 2 + 1, wet ? tint(flavor, flavor, 0, 0) : tint(0xF4F8F8, 0xF4F8F8, 0, 0));
    cv->drawPixel(cx - hw, y, tint(0x6F777E, 0x6F777E, 0, 0));
    cv->drawPixel(cx + hw, y, tint(0x6F777E, 0x6F777E, 0, 0));
    if (wet && hw > 3) cv->drawPixel(cx - hw + 2, y, tint(mix32(flavor, 0xFFFFFF, 0.45f), 0, 0, 0));
  }
}
void sodaLid(int cx, int cy, int s) {
  int top = cy - s + 2, half = max(3, s * 5 / 8);
  cv->fillRect(cx - half - 1, top - 1, half * 2 + 3, 2, tint(0xC7361F, 0xC7361F, 0, 0));
  cv->drawLine(cx + 1, top - 1, cx + 3, top - 4, tint(0xC7361F, 0xC7361F, 0, 0));
}

void drawFood(int cx, int cy, int food, float d, float b, int s) {
  bool big = s >= 10;
  auto U = [&](int v) { return v * s / 16; };
  switch (food) {
    case NOODLES: {
      cv->fillEllipse(cx, cy + U(2), U(16), U(11), tint(0xD8C486, 0x9A6426, d, b));
      static const int8_t N[9][6] = { { -14, 3, -4, -9, 6, 4 }, { -12, 7, 0, -4, 12, 6 }, { -8, -7, 3, 2, 13, -4 }, { -15, -1, -6, 9, 4, 9 }, { -5, -9, 6, -10, 12, 1 },
        { -10, 1, 0, 8, 11, 9 }, { -13, -4, -2, -1, 5, -9 }, { -3, 10, 7, 1, 14, 3 }, { -7, 5, 1, -7, 9, -7 } };
      for (int k = 0; k < (big ? 9 : 5); k++) {
        uint16_t c = k % 3 == 0 ? tint(0xFFF3C8, 0xE8B860, d, b) : tint(0xF1DDA0, 0xCE9240, d, b);
        thick(cx + U(N[k][0]), cy + U(N[k][1]), cx + U(N[k][2]), cy + U(N[k][3]), big ? 2 : 1, c);
        thick(cx + U(N[k][2]), cy + U(N[k][3]), cx + U(N[k][4]), cy + U(N[k][5]), big ? 2 : 1, c);
      }
      if (big) for (int k = 0; k < 6; k++) cv->fillRect(cx + U(N[k][2] + 3), cy + U(N[k][5]), 2, 2, tint(0x6DBE5A, 0x2F8038, d, b));
      break;
    }
    case CHICKEN: {
      static const int8_t P[4][4] = { { -8, -5, 8, 6 }, { 7, -7, 8, 5 }, { -6, 6, 8, 5 }, { 8, 5, 7, 6 } };
      for (int k = 0; k < 4; k++) {
        int x = cx + U(P[k][0]), y = cy + U(P[k][1]), rx = U(P[k][2]), ry = U(P[k][3]);
        cv->fillEllipse(x, y + 1, rx, ry, tint(0xD9A090, 0x7C3F16, d, b));
        cv->fillEllipse(x, y, max(1, rx - 1), max(1, ry - 1), tint(0xF6CDBB, 0xC47A34, d, b));
        if (big) cv->drawFastHLine(x - rx / 2, y - ry / 2, rx / 2 + 1, tint(0xFFE6DA, 0xF0BC70, d, b));
      }
      if (big && d > 0.8f && b <= 0) for (int k = 0; k < 4; k++) { cv->fillRect(cx + U(P[k][0]) + 1, cy + U(P[k][1]) + 1, 2, 1, hex(0xFFF3D0)); cv->fillRect(cx + U(P[k][0]) - 3, cy + U(P[k][1]) + 2, 1, 2, hex(0xFFF3D0)); }
      break;
    }
    case STEAK: {
      uint16_t fat = tint(0xFBEFE4, 0xE2B983, d, b), meat = tint(0xC93B42, 0x74381F, d, b);
      cv->fillEllipse(cx - U(3), cy, U(13), U(11), fat);
      cv->fillEllipse(cx + U(8), cy + U(3), U(8), U(8), fat);
      cv->fillEllipse(cx - U(3), cy, max(2, U(13) - 2), max(2, U(11) - 2), meat);
      cv->fillEllipse(cx + U(8), cy + U(3), max(1, U(8) - 2), max(1, U(8) - 2), meat);
      if (big && d < 0.5f && b <= 0) { cv->drawLine(cx - U(9), cy - U(3), cx - U(2), cy + U(1), hex(0xE88A88)); cv->drawLine(cx - U(4), cy + U(5), cx + U(4), cy + U(2), hex(0xE88A88)); }
      if (d > 0.45f || b > 0) for (int k = 0; k < 3; k++) thick(cx + U(-12 + k * 8), cy + U(5), cx + U(-6 + k * 8), cy - U(6), big ? 2 : 1, tint(0x74381F, 0x33180E, min(1.0f, (d - 0.45f) * 2.5f), b));
      break;
    }
    case SALMON: {
      cv->fillRoundRect(cx - U(15), cy - U(7), U(30), U(17), U(5), tint(0x8E989E, 0x4E5558, d, b));
      cv->fillRoundRect(cx - U(15), cy - U(9), U(30), U(15), U(5), tint(0xFA8460, 0xE39A6C, d, b));
      for (int k = -1; k <= 2; k++) {
        int x = cx + U(k * 8 - 6);
        cv->drawLine(x, cy - U(8), x + U(4), cy - U(2), tint(0xFFD8C8, 0xF9DDC0, d, b));
        cv->drawLine(x + U(4), cy - U(2), x, cy + U(4), tint(0xFFD8C8, 0xF9DDC0, d, b));
      }
      if (big && d > 0.7f) cv->drawFastHLine(cx - U(12), cy - U(8), U(24), tint(0xE39A6C, 0xA85A2A, 1, b));
      break;
    }
    case TOFU: {
      uint16_t t = tint(0xFFFBEF, 0xF0C468, d, b), l = tint(0xE9E1CB, 0xC98A34, d, b), r = tint(0xD3CAB0, 0x9C6420, d, b);
      int a = max(3, U(8));
      cube(cx, cy - U(7), a, t, l, r);
      cube(cx - U(8), cy + U(2), a, t, l, r);
      cube(cx + U(8), cy + U(2), a, t, l, r);
      if (big && d > 0.6f && b <= 0) { cv->drawLine(cx - U(11), cy + U(1), cx - U(6), cy + U(3), hex(0x9C6420)); cv->drawLine(cx + U(5), cy + U(1), cx + U(10), cy + U(3), hex(0x9C6420)); }
      break;
    }
    case VEGGIES: {
      uint16_t stem = tint(0xB6DC9A, 0x8FB370, d, b), leaf = tint(0x55B865, 0x2B7A3A, d, b), lite = tint(0x86D890, 0x4FA35C, d, b);
      cv->fillRect(cx - U(6), cy, max(2, U(6)), U(11), stem);
      cv->fillCircle(cx - U(9), cy - U(2), U(6), leaf); cv->fillCircle(cx + U(3), cy - U(2), U(6), leaf); cv->fillCircle(cx - U(3), cy - U(8), U(6), leaf);
      cv->fillCircle(cx - U(5), cy - U(9), max(1, U(2)), lite);
      if (big) cv->fillCircle(cx - U(10), cy - U(4), U(2), lite);
      cv->fillCircle(cx + U(10), cy + U(7), U(5), tint(0xFF9C3A, 0xDE7418, d, b));
      if (big) { cv->drawCircle(cx + U(10), cy + U(7), U(3), tint(0xFFC98A, 0xF4A85C, d, b)); cv->fillCircle(cx + U(12), cy - U(5), U(4), tint(0xFF9C3A, 0xDE7418, d, b)); cv->drawCircle(cx + U(12), cy - U(5), U(2), tint(0xFFC98A, 0xF4A85C, d, b)); }
      break;
    }
  }
}

void face(int x, int y, uint32_t skin, float p) {
  if (p < 0.3f) x += (frameN / 2) % 2 ? 1 : -1;
  cv->fillCircle(x, y, 9, C_INK);
  cv->fillCircle(x, y, 8, p < 0.3f ? hex(mix32(skin, 0xD8301C, 0.35f)) : hex(skin));
  cv->fillRect(x - 4, y - 3, 2, 3, C_INK); cv->fillRect(x + 3, y - 3, 2, 3, C_INK);
  if (p > 0.6f) { cv->drawFastHLine(x - 2, y + 4, 5, C_INK); cv->drawPixel(x - 3, y + 3, C_INK); cv->drawPixel(x + 3, y + 3, C_INK); }
  else if (p > 0.3f) cv->drawFastHLine(x - 3, y + 4, 7, C_INK);
  else {
    cv->drawFastHLine(x - 2, y + 3, 5, C_INK); cv->drawPixel(x - 3, y + 4, C_INK); cv->drawPixel(x + 3, y + 4, C_INK);
    cv->drawLine(x - 5, y - 6, x - 2, y - 4, C_INK); cv->drawLine(x + 5, y - 6, x + 2, y - 4, C_INK);
  }
}

// see-through puff: a checkerboard of dots, sparser as it fades
void cloud(int cx, int cy, int r, int step, uint16_t c) {
  for (int y = -r; y <= r; y++) for (int x = -r; x <= r; x++)
    if (x * x + y * y <= r * r && ((cx + x) + (cy + y) * (step == 2 ? 1 : 2)) % step == 0) cv->drawPixel(cx + x, cy + y, c);
}
void drawPuffs() {
  for (int i = 0; i < NPUFF; i++) {
    Puff &p = puffs[i];
    if (p.life <= 0) continue;
    int age = p.full - p.life;
    if (p.kind == 2) { int r = p.life > 8 ? 2 : 1; cv->fillRect((int)p.x - r / 2, (int)p.y - r / 2, r + 1, r + 1, C_GOLD); }
    else cloud((int)p.x, (int)p.y, 2 + age / 8, p.life > p.full / 2 ? 2 : 3, p.kind ? hex(0x4A403B) : C_PAPER);
  }
}
void flame(int x, int base, int hgt) {
  cv->fillTriangle(x - 4, base, x + 4, base, x, base - hgt, hex(0xF07A1E));
  cv->fillTriangle(x - 2, base, x + 2, base, x, base - hgt / 2, hex(0xFFD867));
}

void drawSodaBar() {
  int slot, o = sodaOrder(slot);
  bool on = o >= 0 || sodaFill > 0;
  int x = SODA_X, y = SODA_Y, w = SODA_W, h = SODA_H;
  cv->fillRoundRect(x, y, w, h, 7, on ? hex(0xF7FAFA) : hex(0xD5DCDA));
  cv->drawRoundRect(x, y, w, h, 7, sodaPour ? C_GREEN : (on ? hex(0x2F6FD0) : hex(0x959DA4)));
  if (on && !sodaPour && (frameN / 12) % 2) cv->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 6, hex(0x2F6FD0));
  uint32_t fl = FLAVORS[sodaFill > 0 || o < 0 ? sodaFlavor : orders[o].flavor];
  // fountain head and cup
  cv->fillRect(x + 9, y + 2, 24, 4, hex(0x6F777E));
  cv->fillRect(x + 18, y + 5, 6, 3, hex(0x4A5157));
  if (sodaPour) cv->fillRect(x + 19 + (frameN % 2), y + 8, 3, 22, hex(fl));
  drawSoda(x + 21, y + 20, 11, fl, sodaFill);
  if (sodaPour) cv->fillRect(x + 20, y + 8, 2, 4, hex(fl));
  if (spillT > 0) for (int k = 0; k < 9; k++) cv->fillCircle(x + 6 + k * 4, y + h - 3 - (k * 7 + spillT) % 5, 2, hex(fl));
  // pour gauge
  int gx = x + 46, gy = y + 18, gw = w - 54, gh = 10;
  cv->fillRect(gx, gy, gw, gh, hex(0xE1E7E5));
  cv->fillRect(gx + (int)(gw * SODA_OK), gy, (int)(gw * (1 - SODA_OK)), gh, hex(0xF6D898));
  cv->fillRect(gx + (int)(gw * SODA_GREEN), gy, (int)(gw * (SODA_LATE - SODA_GREEN)), gh, hex(0x7FC495));
  cv->fillRect(gx, gy + 2, (int)(gw * sodaFill), gh - 4, hex(fl));
  if (sodaFill > 0) cv->drawFastVLine(gx + (int)(gw * sodaFill), gy - 2, gh + 4, C_INK);
  cv->drawRect(gx - 1, gy - 1, gw + 2, gh + 2, C_INK);
  cv->setTextSize(1);
  cv->setTextColor(on ? C_INK : C_MUTED);
  cv->setCursor(gx, y + 6);
  cv->print(sodaPour ? "LET GO IN GREEN" : (on ? "HOLD FOR SODA" : "SODA FOUNTAIN"));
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
    // PURPLE EDIT: a face with a mood, and a picture of everything in the order
    face(19, y + 13, SKINS[o.skin], p);
    cv->setTextSize(1);
    cv->setTextColor(C_INK);
    cv->setCursor(32, y + 2);
    cv->print(o.nameIdx == 255 ? "MADNESS BOWL" : ORDER_NAMES[o.nameIdx]);
    for (int j = 0; j < o.nNeeds; j++) {
      bool got = o.got & (1 << j);
      int x = 41 + j * 27, iy = y + 18;
      gFade = got ? 0 : 0.45f;
      if (o.needs[j] == SODA) { drawSoda(x, iy, 7, FLAVORS[o.flavor], 0.85f); sodaLid(x, iy, 7); }
      else drawFood(x, iy, o.needs[j], 1, 0, 9);
      gFade = 0;
      if (got) { cv->fillCircle(x + 9, iy + 2, 4, C_GREEN); cv->drawLine(x + 7, iy + 2, x + 8, iy + 4, C_PAPER); cv->drawLine(x + 8, iy + 4, x + 11, iy, C_PAPER); }
    }
    cv->fillRect(8, y + TICKET_H - 4, (int)((SW - 16) * p), 3, p < 0.3f ? C_RED : (p < 0.6f ? C_GOLD : C_GREEN));
  }
  // grills
  for (int i = 0; i < 4; i++) {
    int x, y, w, h; grillRect(i, x, y, w, h);
    Grill &g = grills[i];
    if (g.shake > 0) x += (frameN % 2) ? 2 : -2;
    // PURPLE EDIT: brushed steel, a grate, and flames under anything cooking
    bool hot = g.status == G_COOKING || g.status == G_READY;
    if (g.status == G_READY && (frameN / 6) % 2) cv->fillRoundRect(x - 3, y - 3, w + 6, h + 6, 10, hex(0x9BD6AC));
    cv->fillRoundRect(x, y, w, h, 8, g.status == G_BURNT ? hex(0x4A403B) : (g.status == G_READY ? hex(0xD9EDDF) : hex(0xBCC4CA)));
    if (g.status == G_EMPTY || g.status == G_COOKING) for (int k = 0; k < h / 3; k += 3) cv->drawFastHLine(x + 5, y + 4 + k, w - 10, hex(mix32(0xE6EBEE, 0xBCC4CA, k * 3.0f / h)));
    for (int k = x + 9; k < x + w - 4; k += 9) cv->drawFastVLine(k, y + 3, h - 6, g.status == G_BURNT ? hex(0x322A26) : (hot && ((k + frameN / 4) % 3) ? hex(0xE8A56A) : hex(0x98A1A8)));
    cv->drawRoundRect(x, y, w, h, 8, g.status == G_READY ? C_GREEN : (g.status == G_BURNT ? C_INK : hex(0x6F777E)));
    if (g.status == G_READY) cv->drawRoundRect(x + 1, y + 1, w - 2, h - 2, 7, C_GREEN);
    int cx = x + w / 2, cy = y + h / 2 - 5;
    if (g.status == G_EMPTY) {
      for (int k = -1; k <= 1; k++) flame(cx + k * 8, cy + 8, (k ? 11 : 16) + (frameN / 4 + k + i) % 3);
      cv->setTextSize(1);
      cv->setTextColor(C_INK);
      cv->setCursor(cx - 33, y + h - 14);
      cv->print("TAP TO COOK");
      continue;
    }
    if (hot) for (int k = 0; k < 7; k++) flame(x + 9 + k * (w - 18) / 6, y + h - 2, 9 + (frameN / 3 + k * 5) % 6);
    const Food &f = FOODS[g.food];
    float total = f.cook + f.window;
    int r = min(w, h) / 2 - 7;
    cv->fillCircle(cx, cy, r, g.status == G_BURNT ? hex(0x3A322E) : hex(0xF2F5F5));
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
    drawFood(cx, cy, g.food, min(1.0f, g.t / f.cook), g.status == G_BURNT ? 1.0f : 0, r * 2 / 3);
    cv->setTextSize(1);
    const char *lab = g.status == G_BURNT ? "SCRAPE" : (g.status == G_READY ? "PULL" : f.name);
    int lw = strlen(lab) * 6;
    cv->fillRoundRect(cx - lw / 2 - 4, y + h - 13, lw + 8, 11, 4, g.status == G_READY ? C_GREEN : (g.status == G_BURNT ? C_RED : C_PAPER));
    cv->setTextColor(g.status == G_COOKING ? C_INK : C_PAPER);
    cv->setCursor(cx - lw / 2, y + h - 11);
    cv->print(lab);
  }
  drawSodaBar();
  drawPuffs();
  for (int i = 0; i < 6; i++) if (floats[i].life > 0) { cv->setTextSize(1); cv->setTextColor(floats[i].c); cv->setCursor((int)floats[i].x, (int)floats[i].y); cv->print(floats[i].t); }
  if (toastT > 0) textC(toast, SH - 10, 1, C_INK);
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
  float cooked = min(1.0f, t / 5.0f), burnt = t > 6.2f ? 1.0f : 0;
  drawFood(SW / 2, 186, STEAK, cooked, burnt, 18);
  drawFood(34, 186, TOFU, cooked, burnt, 16);
  drawSoda(SW - 34, 186, 15, FLAVORS[(frameN / 420) % 3], min(0.88f, t / 5.0f));
  sodaLid(SW - 34, 186, 15);
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 212, 1, C_INK);
  if ((millis() / 500) % 2) textC("TAP TO OPEN THE KITCHEN", 230, 1, C_INK);
  textC("TAP A GRILL TO COOK", 260, 1, C_MUTED);
  textC("TAP AGAIN IN THE GREEN", 274, 1, C_MUTED);
  textC("HOLD THE SODA TO POUR", 288, 1, C_MUTED);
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
    if (tap && touchY >= SODA_Y - 2) sodaPress();
    if (sodaPour && !touchDown) sodaRelease();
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
