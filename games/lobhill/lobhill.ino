// Lob Hill Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47), held sideways.
// Two tanks on a dirt hill, you against the computer. Set the angle and power with the
// bar buttons, or touch the sky to point the barrel at your finger, then FIRE.
// The dirt is cut out pixel by pixel. Weapons: SHOT (endless), BIG ONE, DIGGER (tunnels
// through the dirt and goes off underground), TRIPLE (three shells) and DIRT BALL (piles
// dirt on top of whatever it lands on). Tanks drop when the dirt under them is gone.
// Win a round and the next hill is steeper and the computer aims better.
// Back to the Dick Deck menu: MENU on the title or results screen, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include "game_types.h"
#include "deck_scores.h"

#define PW 172
#define PH 320
#define SW 320   // landscape canvas
#define SH 172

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

// ---------- touch (portrait from the chip, turned to landscape here) ----------
volatile bool touchIrq = false;
bool touchDown = false;
int touchX = 0, touchY = 0;   // landscape coordinates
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
        int px = constrain(PW - 1 - rx, 0, PW - 1);
        int py = constrain(ry, 0, PH - 1);
        touchX = py;
        touchY = PW - 1 - px;
        touchDown = true;
        lastTouchMs = now;
      } else if (n == 0) {
        touchDown = false;
      }
    }
  }
  if (touchDown && now - lastTouchMs > 120) touchDown = false;
}

// ---------- field ----------
#define FH 152            // dirt field height, the control bar sits below it
#define HUD 12
#define GRAV 0.12f
#define VMAX 8.0f
#define MAXSHELL 3
#define MAXPART 48

// dirt is one bit per pixel so tunnels and overhangs stay where they are cut
uint8_t dirt[SW * FH / 8];

inline bool isDirt(int x, int y) {
  if (x < 0 || x >= SW || y < 0) return false;
  if (y >= FH) return true;
  int i = y * SW + x;
  return dirt[i >> 3] & (1 << (i & 7));
}
inline void putDirt(int x, int y, bool on) {
  if (x < 0 || x >= SW || y < 0 || y >= FH) return;
  int i = y * SW + x;
  if (on) dirt[i >> 3] |= (1 << (i & 7));
  else dirt[i >> 3] &= ~(1 << (i & 7));
}
void dirtCircle(int cx, int cy, int r, bool on) {
  for (int dy = -r; dy <= r; dy++) {
    int w = (int)sqrtf((float)(r * r - dy * dy));
    for (int dx = -w; dx <= w; dx++) putDirt(cx + dx, cy + dy, on);
  }
}

// weapons: name, blast radius, max damage, starting count (255 is endless)
const char *const W_NAME[NW] = { "SHOT", "BIG ONE", "DIGGER", "TRIPLE", "DIRT BALL" };
const uint8_t W_RAD[NW] = { 10, 18, 10, 8, 16 };
const uint8_t W_DMG[NW] = { 30, 45, 34, 20, 0 };
const uint8_t W_START[NW] = { 255, 3, 4, 2, 2 };
#define W_SHOT 0
#define W_BIG 1
#define W_DIG 2
#define W_TRI 3
#define W_DIRT 4

Tank tanks[2];
Shell shells[MAXSHELL];
Part parts[MAXPART];
Blast blast;
float wind;
int round_, score, newRank = -1;
int turn = 0;             // 0 you, 1 the computer
uint8_t phase = 0;        // 0 aim, 1 flying, 2 settling, 3 computer thinking
int phaseT = 0;
float npcAng, npcPow; int npcW;
uint8_t state = 0;        // 0 title, 1 playing, 2 results, 3 round won
int overT = 0, wonT = 0, wonBonus = 0, shakeT = 0, lastDmg = 0;
uint32_t frameN = 0;

float frand(float a, float b) { return a + (b - a) * (esp_random() & 0xFFFF) / 65535.0f; }
int irand(int a, int b) { return a + (int)(esp_random() % (uint32_t)(b - a + 1)); }

int surfaceAt(int x) { for (int y = HUD + 2; y < FH; y++) if (isDirt(x, y)) return y; return FH; }

void buildDirt() {
  memset(dirt, 0, sizeof(dirt));
  float p1 = frand(0, 6.28f), p2 = frand(0, 6.28f), p3 = frand(0, 6.28f);
  float a = frand(0.012f, 0.022f), b = frand(0.03f, 0.05f);
  float amp = min(38.0f, 18.0f + round_ * 3.0f);
  int h[SW];
  for (int x = 0; x < SW; x++) {
    float v = 104 + amp * sinf(x * a + p1) * 0.7f + 10 * sinf(x * b + p2) + 4 * sinf(x * 0.11f + p3);
    // a hill rises in the middle so shots have to lob over it
    float d = (x - SW / 2) / 50.0f;
    v -= amp * 0.8f * expf(-d * d);
    h[x] = constrain((int)v, 46, FH - 10);
  }
  // flat pads for the two tanks
  for (int t = 0; t < 2; t++) {
    int c = t == 0 ? 30 : SW - 30, s = 0;
    for (int x = c - 8; x <= c + 8; x++) s += h[x];
    s /= 17;
    for (int x = c - 8; x <= c + 8; x++) h[x] = s;
  }
  for (int x = 0; x < SW; x++) for (int y = h[x]; y < FH; y++) putDirt(x, y, true);
}

void placeTank(Tank &t, int x, bool npc) {
  t.x = x; t.npc = npc; t.hp = 100; t.wpn = 0;
  t.y = surfaceAt(x) - 1;
  t.ang = npc ? 135 : 45; t.pow = 60;
  for (int i = 0; i < NW; i++) t.ammo[i] = W_START[i];
}

void newWind() {
  float span = min(5.0f, 1.0f + round_ * 0.5f);
  wind = roundf(frand(-span, span) * 2) / 2.0f;
  if (fabsf(wind) < 0.01f) wind = 0;
}

void startRound() {
  buildDirt();
  placeTank(tanks[0], 30, false);
  placeTank(tanks[1], SW - 30, true);
  for (int i = 0; i < MAXSHELL; i++) shells[i].on = false;
  blast.t = 0;
  turn = 0; phase = 0; phaseT = 0;
  newWind();
}

void newGame() { round_ = 1; score = 0; newRank = -1; startRound(); }
void endGame() { state = 2; overT = 0; newRank = scores.add(score); }

void burst(float x, float y, uint16_t col, int n) {
  for (int i = 0; i < MAXPART && n > 0; i++) if (!parts[i].on) {
    parts[i] = { true, x, y, frand(-2.0f, 2.0f), frand(-2.6f, 0.2f), (uint8_t)(12 + esp_random() % 14), col };
    n--;
  }
}

#define C_SKY hex(0xEAF2FB)
#define C_SKY2 hex(0xD6E6F7)
#define C_DIRT hex(0xC9A46A)
#define C_DIRT2 hex(0x8A6A3A)
#define C_INK hex(0x2E3338)
#define C_SOFT hex(0x6B6F75)
#define C_BLUE hex(0x2A62B0)
#define C_RED hex(0xC8362B)
#define C_FIRE hex(0xF2A230)

void explode(float x, float y, int w, int shooter) {
  int r = W_RAD[w];
  if (w == W_DIRT) { dirtCircle((int)x, (int)y, r, true); burst(x, y, C_DIRT, 10); return; }
  dirtCircle((int)x, (int)y, r, false);
  blast = { x, y, (uint8_t)r, 14 };
  burst(x, y, C_DIRT2, 10);
  burst(x, y, C_FIRE, 6);
  shakeT = max(shakeT, r > 12 ? 10 : 6);
  for (int i = 0; i < 2; i++) {
    Tank &t = tanks[i];
    if (t.hp <= 0) continue;
    float dx = t.x - x, dy = (t.y - 3) - y;
    float d = sqrtf(dx * dx + dy * dy), reach = r + 6;
    if (d < reach) {
      int dmg = (int)roundf(W_DMG[w] * (1 - d / reach));
      if (dmg < 1) continue;
      t.hp = max(0, t.hp - dmg);
      if (shooter == 0 && i == 1) score += dmg;
      lastDmg += dmg;
    }
  }
}

void fireFrom(int who) {
  Tank &t = tanks[who];
  int w = t.wpn;
  if (t.ammo[w] != 255) t.ammo[w]--;
  float a0 = t.ang * DEG_TO_RAD;
  float sx = t.x + cosf(a0) * 8, sy = (t.y - 6) - sinf(a0) * 8;
  int n = w == W_TRI ? 3 : 1;
  for (int k = 0; k < n; k++) {
    float a = (t.ang + (n == 3 ? (k - 1) * 4.0f : 0)) * DEG_TO_RAD;
    float v = t.pow / 100.0f * VMAX;
    shells[k] = { true, sx, sy, cosf(a) * v, -sinf(a) * v, (uint8_t)w, (uint8_t)who, false, 0, 0, 0 };
  }
  // the weapon list moves off an empty slot
  if (t.ammo[w] == 0) t.wpn = W_SHOT;
  lastDmg = 0;
  phase = 1; phaseT = 0;
}

bool hitTank(float x, float y, int skipWho, bool armed) {
  for (int i = 0; i < 2; i++) {
    Tank &t = tanks[i];
    if (t.hp <= 0 || (i == skipWho && !armed)) continue;
    if (fabsf(x - t.x) <= 5 && y >= t.y - 7 && y <= t.y + 1) return true;
  }
  return false;
}

void stepShell(Shell &s) {
  if (s.digging) {
    // the digger keeps going through the dirt, cutting a tunnel, then goes off
    for (int k = 0; k < 2; k++) {
      s.x += s.dx; s.y += s.dy; s.dug += 1;
      dirtCircle((int)s.x, (int)s.y, 3, false);
      if (frameN % 2 == 0) burst(s.x, s.y, C_DIRT2, 1);
      if (hitTank(s.x, s.y, s.who, true) || s.dug >= 72 || s.y >= FH - 2 || s.x < 2 || s.x > SW - 3) {
        explode(s.x, s.y, W_DIG, s.who); s.on = false; return;
      }
    }
    return;
  }
  s.vx += wind * 0.003f;
  s.vy += GRAV;
  float spd = sqrtf(s.vx * s.vx + s.vy * s.vy);
  int steps = (int)ceilf(spd / 1.5f);
  if (steps < 1) steps = 1;
  float sx = s.vx / steps, sy = s.vy / steps;
  for (int k = 0; k < steps; k++) {
    s.x += sx; s.y += sy;
    if (s.x < -4 || s.x > SW + 4) { s.on = false; return; }
    // a shell cannot hit the tank that fired it on the way out of the barrel
    bool armed = s.dug > 10;
    s.dug += 1.5f;
    if (hitTank(s.x, s.y, s.who, armed)) {
      int w = s.kind == W_DIG ? W_SHOT : s.kind;
      explode(s.x, s.y, w, s.who); s.on = false; return;
    }
    if (isDirt((int)s.x, (int)s.y)) {
      if (s.kind == W_DIG) {
        float len = sqrtf(s.vx * s.vx + s.vy * s.vy);
        s.dx = s.vx / len; s.dy = max(s.vy / len, 0.35f);
        len = sqrtf(s.dx * s.dx + s.dy * s.dy);
        s.dx /= len; s.dy /= len;
        s.digging = true; s.dug = 0;
        return;
      }
      explode(s.x, s.y, s.kind, s.who); s.on = false; return;
    }
  }
}

// tanks drop when the dirt under their tracks is gone
bool settleTanks() {
  bool moving = false;
  for (int i = 0; i < 2; i++) {
    Tank &t = tanks[i];
    for (int k = 0; k < 2; k++) {
      bool held = false;
      for (int dx = -4; dx <= 4; dx++) if (isDirt((int)t.x + dx, (int)t.y + 1)) { held = true; break; }
      if (held) break;
      t.y += 1; t.fall++; moving = true;
      if (t.y >= FH - 1) { t.y = FH - 1; break; }
    }
    if (!moving && t.fall > 0) {
      if (t.fall > 8 && t.hp > 0) { int dmg = min(30, (t.fall - 8) / 2); t.hp = max(0, t.hp - dmg); }
      t.fall = 0;
    }
  }
  return moving;
}

// the computer tries a spread of shots in its head and takes the closest, then misses a little
float simLand(float ang, float pow, int *hitWho) {
  Tank &t = tanks[1];
  float a = ang * DEG_TO_RAD, v = pow / 100.0f * VMAX;
  float x = t.x + cosf(a) * 8, y = (t.y - 6) - sinf(a) * 8, vx = cosf(a) * v, vy = -sinf(a) * v;
  float dug = 0;
  *hitWho = -1;
  for (int i = 0; i < 600; i++) {
    vx += wind * 0.003f; vy += GRAV;
    x += vx; y += vy; dug += 1.5f;
    if (x < -4 || x > SW + 4) return 9999;
    Tank &me = tanks[0];
    if (fabsf(x - me.x) <= 5 && y >= me.y - 7 && y <= me.y + 1) { *hitWho = 0; return 0; }
    if (dug > 10 && fabsf(x - t.x) <= 5 && y >= t.y - 7 && y <= t.y + 1) { *hitWho = 1; return 9999; }
    if (isDirt((int)x, (int)y)) return fabsf(x - me.x) + fabsf(y - me.y) * 0.5f;
  }
  return 9999;
}

void npcPlan() {
  float bestD = 1e9, bestA = 135, bestP = 60;
  for (int a = 95; a <= 170; a += 5) for (int p = 25; p <= 100; p += 5) {
    int who;
    float d = simLand(a, p, &who);
    if (d < bestD) { bestD = d; bestA = a; bestP = p; }
  }
  float err = max(1.0f, 7.0f - round_ * 1.2f);
  npcAng = constrain(bestA + frand(-err, err), 91.0f, 179.0f);
  npcPow = constrain(bestP + frand(-err, err) * 1.4f, 10.0f, 100.0f);
  Tank &t = tanks[1];
  // weapon pick: dig at you when you are buried, otherwise mostly the big stuff while it lasts
  int cover = 0;
  for (int y = (int)tanks[0].y - 8; y > HUD; y--) if (isDirt((int)tanks[0].x, y)) cover++;
  npcW = W_SHOT;
  int roll = irand(0, 99);
  if (cover > 6 && t.ammo[W_DIG]) npcW = W_DIG;
  else if (roll < 35 && t.ammo[W_BIG]) npcW = W_BIG;
  else if (roll < 55 && t.ammo[W_TRI]) npcW = W_TRI;
  else if (roll < 68 && t.ammo[W_DIG]) npcW = W_DIG;
  else if (roll < 76 && t.ammo[W_DIRT]) npcW = W_DIRT;
}

void endTurn() {
  if (tanks[0].hp <= 0) { endGame(); return; }
  if (tanks[1].hp <= 0) {
    wonBonus = 200 + tanks[0].hp * 2;
    score += wonBonus;
    state = 3; wonT = 0;
    return;
  }
  turn = 1 - turn;
  newWind();
  if (turn == 1) { phase = 3; phaseT = 0; npcPlan(); }
  else { phase = 0; phaseT = 0; }
}

void update() {
  frameN++;
  if (shakeT > 0) shakeT--;
  if (blast.t > 0) blast.t--;
  phaseT++;
  if (phase == 1) {
    bool any = false;
    for (int i = 0; i < MAXSHELL; i++) if (shells[i].on) { stepShell(shells[i]); any = any || shells[i].on; }
    settleTanks();
    if (!any && blast.t == 0) { phase = 2; phaseT = 0; }
  } else if (phase == 2) {
    if (!settleTanks() && phaseT > 12) endTurn();
  } else if (phase == 3) {
    // the computer swings its barrel over, then fires
    Tank &t = tanks[1];
    if (phaseT > 30) {
      t.ang += constrain(npcAng - t.ang, -2.0f, 2.0f);
      t.pow += (int)constrain(npcPow - t.pow, -2.0f, 2.0f);
      if (fabsf(npcAng - t.ang) < 0.5f && abs((int)npcPow - t.pow) < 2) {
        t.ang = npcAng; t.pow = (int)npcPow; t.wpn = npcW;
        fireFrom(1);
      }
    }
  }
  for (int i = 0; i < MAXPART; i++) if (parts[i].on) {
    Part &p = parts[i];
    p.x += p.vx; p.y += p.vy; p.vy += 0.15f;
    if (--p.life == 0) p.on = false;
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
void textAt(const char *s, int x, int y, uint16_t col) {
  cv->setTextSize(1);
  cv->setTextColor(col);
  cv->setCursor(x, y);
  cv->print(s);
}

void drawDirt(int ox) {
  cv->fillRect(0, 0, SW, 60, C_SKY2);
  cv->fillRect(0, 60, SW, FH - 60, C_SKY);
  int c1 = (int)(frameN / 7) % (SW + 60) - 30;
  cv->fillRoundRect(c1, 30, 28, 8, 4, 0xFFFF);
  // each column is drawn as runs of dirt, with a dark line on every top edge
  for (int x = 0; x < SW; x++) {
    int y = 0;
    while (y < FH) {
      while (y < FH && !isDirt(x, y)) y++;
      if (y >= FH) break;
      int y0 = y;
      while (y < FH && isDirt(x, y)) y++;
      cv->drawFastVLine(x + ox, y0, y - y0, C_DIRT);
      cv->drawPixel(x + ox, y0, C_DIRT2);
    }
  }
}

void drawTank(const Tank &t, uint16_t col, int ox) {
  if (t.hp <= 0) {
    cv->fillRect((int)t.x - 5 + ox, (int)t.y - 3, 10, 4, C_INK);
    return;
  }
  int x = (int)t.x + ox, y = (int)t.y;
  cv->fillRoundRect(x - 5, y - 3, 11, 4, 2, C_INK);
  cv->fillRoundRect(x - 4, y - 6, 9, 4, 2, col);
  float a = t.ang * DEG_TO_RAD;
  cv->drawLine(x, y - 6, x + (int)(cosf(a) * 8), y - 6 - (int)(sinf(a) * 8), C_INK);
}

void drawHpBar(int x, int hp, uint16_t col) {
  cv->drawRect(x, 3, 62, 6, C_INK);
  cv->fillRect(x + 1, 4, hp * 60 / 100, 4, col);
}

void drawHud() {
  cv->fillRect(0, 0, SW, HUD, 0xFFFF);
  cv->drawFastHLine(0, HUD, SW, C_BLUE);
  drawHpBar(2, tanks[0].hp, C_BLUE);
  drawHpBar(SW - 64, tanks[1].hp, C_RED);
  char b[32];
  snprintf(b, sizeof(b), "%d", score);
  textAt(b, 68, 2, C_INK);
  snprintf(b, sizeof(b), "R%d", round_);
  textAt(b, 112, 2, C_SOFT);
  snprintf(b, sizeof(b), "WIND %s%.1f", wind > 0 ? "+" : "", wind);
  textAt(b, 160, 2, C_BLUE);
  int ax = 234, len = (int)(fabsf(wind) * 2) + 2;
  if (wind > 0.01f) { cv->drawFastHLine(ax - len / 2, 6, len, C_BLUE); cv->fillTriangle(ax + len / 2 + 2, 6, ax + len / 2 - 1, 3, ax + len / 2 - 1, 9, C_BLUE); }
  else if (wind < -0.01f) { cv->drawFastHLine(ax - len / 2, 6, len, C_BLUE); cv->fillTriangle(ax - len / 2 - 2, 6, ax - len / 2 + 1, 3, ax - len / 2 + 1, 9, C_BLUE); }
}

// control bar: weapon, angle, power, fire
Btn bW = { 0, FH + 1, 68, 19 }, bAm = { 70, FH + 1, 22, 19 }, bAp = { 128, FH + 1, 22, 19 };
Btn bPm = { 152, FH + 1, 22, 19 }, bPp = { 210, FH + 1, 22, 19 }, bFire = { 236, FH + 1, 84, 19 };
Btn bMenu = { SW - 60, 18, 54, 20 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *s, uint16_t fill, uint16_t ink) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 4, fill);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 4, C_INK);
  int w = strlen(s) * 6;
  cv->setTextSize(1);
  cv->setTextColor(ink);
  cv->setCursor(b.x + (b.w - w) / 2, b.y + (b.h - 8) / 2);
  cv->print(s);
}

void drawBar() {
  cv->fillRect(0, FH, SW, SH - FH, hex(0xF4F2EC));
  Tank &t = tanks[0];
  bool mine = turn == 0 && phase == 0;
  char b[24];
  if (t.ammo[t.wpn] == 255) snprintf(b, sizeof(b), "%s", W_NAME[t.wpn]);
  else snprintf(b, sizeof(b), "%s %d", W_NAME[t.wpn], t.ammo[t.wpn]);
  drawBtn(bW, b, 0xFFFF, C_INK);
  drawBtn(bAm, "<", 0xFFFF, C_INK);
  drawBtn(bAp, ">", 0xFFFF, C_INK);
  drawBtn(bPm, "-", 0xFFFF, C_INK);
  drawBtn(bPp, "+", 0xFFFF, C_INK);
  snprintf(b, sizeof(b), "A%d", (int)roundf(t.ang));
  textAt(b, 96, FH + 7, C_INK);
  snprintf(b, sizeof(b), "P%d", t.pow);
  textAt(b, 178, FH + 7, C_INK);
  drawBtn(bFire, mine ? "FIRE" : (turn == 1 ? "THEIR TURN" : "..."), mine ? C_RED : hex(0xD8D4CA), mine ? 0xFFFF : C_SOFT);
}

void drawGame() {
  int ox = shakeT > 0 ? ((shakeT % 2) ? 2 : -2) : 0;
  drawDirt(ox);
  drawTank(tanks[0], C_BLUE, ox);
  drawTank(tanks[1], C_RED, ox);
  for (int i = 0; i < MAXSHELL; i++) if (shells[i].on) {
    Shell &s = shells[i];
    if (s.digging) cv->fillCircle((int)s.x, (int)s.y, 2, C_FIRE);
    else cv->fillCircle((int)s.x, (int)s.y, 1, C_INK);
  }
  if (blast.t > 0) {
    int r = blast.r * (14 - blast.t + 4) / 14;
    cv->drawCircle((int)blast.x + ox, (int)blast.y, r, C_FIRE);
    if (blast.t > 7) cv->fillCircle((int)blast.x + ox, (int)blast.y, r / 2, C_FIRE);
  }
  for (int i = 0; i < MAXPART; i++) if (parts[i].on) cv->fillRect((int)parts[i].x, (int)parts[i].y, 2, 2, parts[i].col);
  drawHud();
  drawBar();
  if (state == 1 && phase == 3 && phaseT <= 30) textC("THINKING", 22, 1, C_RED);
  if (state == 1 && phase == 0 && round_ == 1 && score == 0 && tanks[1].hp == 100 && (millis() / 500) % 2)
    textC("TOUCH THE SKY TO AIM, THEN FIRE", 22, 1, C_BLUE);
}

void drawTitle() {
  frameN++;
  drawDirt(0);
  tanks[0].ang = 45 + sinf(frameN * 0.04f) * 30;
  tanks[1].ang = 135 - sinf(frameN * 0.05f) * 30;
  drawTank(tanks[0], C_BLUE, 0);
  drawTank(tanks[1], C_RED, 0);
  if (onDeck) drawBtn(bMenu, "MENU", 0xFFFF, C_INK);
  textC("LOB HILL", 26, 3, C_BLUE);
  textC("MINI", 54, 2, C_INK);
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 76, 1, C_INK);
  if ((millis() / 500) % 2) textC("TAP TO PLAY", 90, 1, C_BLUE);
  textC("YOU VS THE COMPUTER, DIGGERS DIG", 160, 1, C_SOFT);
}

void drawWon() {
  drawGame();
  cv->fillRoundRect(70, 40, SW - 140, 64, 10, 0xFFFF);
  cv->drawRoundRect(70, 40, SW - 140, 64, 10, C_INK);
  textC("ROUND", 48, 2, C_INK);
  textC("WON", 68, 2, C_BLUE);
  char b[24];
  snprintf(b, sizeof(b), "BONUS %d", wonBonus);
  textC(b, 90, 1, C_SOFT);
}

void drawResults() {
  drawGame();
  cv->fillRoundRect(40, 16, SW - 80, 132, 10, 0xFFFF);
  cv->drawRoundRect(40, 16, SW - 80, 132, 10, C_INK);
  textC("KNOCKED OUT", 22, 2, C_RED);
  char b[32];
  snprintf(b, sizeof(b), "%d  ROUND %d", score, round_);
  textC(b, 42, 1, C_INK);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 54, 1, C_BLUE);
  textC("HIGH SCORES", 66, 1, C_SOFT);
  cv->drawFastHLine(70, 76, SW - 140, C_SOFT);
  for (int i = 0; i < scores.count; i++) {
    textAt(scores.list[i].tag, 72, 81 + i * 11, i == newRank ? C_BLUE : C_INK);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    textAt(b, SW - 72 - strlen(b) * 6, 81 + i * 11, i == newRank ? C_BLUE : C_INK);
  }
  if (scores.count == 0) textC("NONE YET", 84, 1, C_SOFT);
  if (overT > 40 && (millis() / 500) % 2) textC("TAP TO PLAY AGAIN", 136, 1, C_INK);
  if (onDeck) drawBtn(bMenu, "MENU", 0xFFFF, C_INK);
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
  panel = new Arduino_ST7789(bus, PIN_RST, 0, false, PW, PH, 34, 0, 34, 0);
  panel->begin(40000000);
  jd9853Init();
  panel->setRotation(0);
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);
  cv = new Arduino_Canvas(PW, PH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  cv->setRotation(1);
  deckInit();
  touchInit();
  prefs.begin("lobhill", false);
  scores.begin(prefs);
  newGame();
}

bool wasDown = false;
int holdT = 0;
uint32_t lastFrame = 0;

void humanInput(bool tap) {
  Tank &t = tanks[0];
  if (!(turn == 0 && phase == 0)) return;
  if (!touchDown) { holdT = 0; return; }
  int x = touchX, y = touchY;
  if (y < FH && y > HUD) {
    // touch the sky: the barrel points at the finger, distance sets the power
    float dx = x - t.x, dy = (t.y - 6) - y;
    t.ang = constrain(atan2f(dy, dx) * RAD_TO_DEG, 0.0f, 180.0f);
    t.pow = constrain((int)(sqrtf(dx * dx + dy * dy) / 1.4f), 5, 100);
    return;
  }
  // bar buttons repeat while held
  holdT++;
  bool step = tap || (holdT > 12 && holdT % 3 == 0);
  if (tap && inBtn(bW, x, y)) {
    for (int k = 1; k <= NW; k++) { int w = (t.wpn + k) % NW; if (t.ammo[w] > 0) { t.wpn = w; break; } }
  }
  if (tap && inBtn(bFire, x, y)) { fireFrom(0); return; }
  if (step && inBtn(bAm, x, y)) t.ang = min(180.0f, roundf(t.ang) + 1);
  if (step && inBtn(bAp, x, y)) t.ang = max(0.0f, roundf(t.ang) - 1);
  if (step && inBtn(bPm, x, y)) t.pow = max(5, t.pow - 1);
  if (step && inBtn(bPp, x, y)) t.pow = min(100, t.pow + 1);
}

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(1); return; }
  lastFrame = now;
  touchRead();
  deckPoll();
  bool tap = touchDown && !wasDown;

  if (state == 0) {
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      newGame();
      state = 1;
      wasDown = true;
      return;
    }
    drawTitle();
  } else if (state == 1) {
    humanInput(tap);
    update();
    if (state == 2) drawResults();
    else if (state == 3) drawWon();
    else drawGame();
  } else if (state == 3) {
    wonT++;
    for (int i = 0; i < MAXPART; i++) if (parts[i].on) { Part &p = parts[i]; p.x += p.vx; p.y += p.vy; p.vy += 0.15f; if (--p.life == 0) p.on = false; }
    drawWon();
    if (wonT > 90) { round_++; startRound(); state = 1; }
  } else {
    overT++;
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      if (overT > 40) state = 0;
    }
    drawResults();
  }
  wasDown = touchDown;
  cv->flush();
}
