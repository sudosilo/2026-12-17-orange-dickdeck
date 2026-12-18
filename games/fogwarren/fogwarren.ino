// FogWarren Mini for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Port of the browser game sudosilo/fogwarren-vx.
// Walk a maze hidden in fog to the checkered flag. Mines throw you back along your trail,
// pitfalls drop you somewhere else, flares light up the whole maze, color warps change the
// colors and the hidden picture, and a compass points at the exit for a while.
// Numbers on the floor count the mines next to that tile, like the old desktop puzzle game.
// Walls and floors are tinted by a hidden picture that shows in full when you escape.
// Move: touch and hold on the maze toward where you want to go, or turn on tilt.
// Score: size base plus a time bonus, minus 250 per blast and 100 per fall.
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
static uint32_t mixc(uint32_t a, uint32_t b, float t) {
  t = constrain(t, 0.0f, 1.0f);
  int r = ((a >> 16) & 255) + (((int)((b >> 16) & 255) - (int)((a >> 16) & 255)) * t);
  int g = ((a >> 8) & 255) + (((int)((b >> 8) & 255) - (int)((a >> 8) & 255)) * t);
  int l = (a & 255) + (((int)(b & 255) - (int)(a & 255)) * t);
  return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)l;
}
static uint32_t shadec(uint32_t c, float amt) { return amt >= 0 ? mixc(c, 0xFFFFFF, amt) : mixc(c, 0x000000, -amt); }

#define C_BG hex(0xF2F2EE)
#define C_INK hex(0x000000)
#define C_PANEL hex(0xC0C0C0)
#define C_DARK hex(0x808080)
#define C_TITLE hex(0x000080)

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


// ---------- IMU ----------
bool hasImu = false;
uint8_t imuAddr = 0x6B;
void imuWrite(uint8_t reg, uint8_t val) {
  Wire.beginTransmission(imuAddr);
  Wire.write(reg);
  Wire.write(val);
  Wire.endTransmission();
}
uint8_t imuReadReg(uint8_t addr, uint8_t reg, bool &ok) {
  ok = false;
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return 0;
  if (Wire.requestFrom((uint16_t)addr, (size_t)1, true) != 1) return 0;
  ok = true;
  return Wire.read();
}
void imuInit() {
  bool ok;
  for (uint8_t a : { (uint8_t)0x6B, (uint8_t)0x6A }) {
    if (imuReadReg(a, 0x00, ok) == 0x05 && ok) { hasImu = true; imuAddr = a; break; }
  }
  if (!hasImu) return;
  imuWrite(0x60, 0xB0);
  delay(30);
  imuWrite(0x02, 0x40);
  imuWrite(0x03, 0x05);
  imuWrite(0x08, 0x01);
  delay(20);
}
float accX = 0, accY = 0;
void imuRead() {
  if (!hasImu) return;
  Wire.beginTransmission(imuAddr);
  Wire.write(0x35);
  if (Wire.endTransmission(false) != 0) return;
  if (Wire.requestFrom((uint16_t)imuAddr, (size_t)4, true) != 4) return;
  uint8_t b[4];
  for (int i = 0; i < 4; i++) b[i] = Wire.read();
  float fx = (int16_t)(b[0] | (b[1] << 8)) / 16384.0f;
  float fy = (int16_t)(b[2] | (b[3] << 8)) / 16384.0f;
  accX += (fx - accX) * 0.35f;
  accY += (fy - accY) * 0.35f;
}

uint8_t ctrlMode = 0;   // 0 tilt steer, 1 touch steer
uint8_t tiltAxis = 0;
uint8_t tiltFlip = 0;
float tiltZero = 0;
float tiltRaw() { return tiltAxis == 0 ? accX : accY; }
float tiltValue() { float t = tiltRaw() - tiltZero; return tiltFlip ? -t : t; }

// ---------- palettes and hidden pictures, from the browser version ----------
const Pal PALS[] = {
  { "CLASSIC", 0xC0C0C0, 0xF2F2EE, 0x008080, 0x007070, 0x1084D0 },
  { "VAPOR", 0xFF9ED8, 0xFFF3FB, 0x8A6CFF, 0x7A5CF0, 0x1084D0 },
  { "CGA", 0x55FFFF, 0xFFFFFF, 0xFF55FF, 0xE645E6, 0x0040C0 },
  { "POCKET", 0x9BBC0F, 0xE6F8D6, 0x4F7A28, 0x466F22, 0x1084D0 },
  { "BLUEPRINT", 0x5B8FE0, 0xEAF2FF, 0x2A62B8, 0x2458AA, 0x003C9E },
  { "SANDSTONE", 0xDBA46C, 0xFCF2E4, 0xC27532, 0xB26A2C, 0x1084D0 }
};
#define NPALS 6
const char *SCENE_NAMES[] = { "MESA SUNSET", "SYNTH SUN", "OPEN SEA", "BLOOM" };
#define NSCENES 4
const uint32_t NUMC[9] = { 0, 0x0000FF, 0x008000, 0xFF0000, 0x000080, 0x800000, 0x008080, 0x000000, 0x808080 };

uint32_t grad3(float t, uint32_t a, float ta, uint32_t b, float tb, uint32_t c) {
  if (t <= ta) return a;
  if (t < tb) return mixc(a, b, (t - ta) / (tb - ta));
  return mixc(b, c, (t - tb) / (1 - tb));
}
float ridge(float u, const float *xs, const float *ys, int n) {
  for (int i = 1; i < n; i++) if (u <= xs[i]) return ys[i - 1] + (ys[i] - ys[i - 1]) * (u - xs[i - 1]) / max(0.0001f, xs[i] - xs[i - 1]);
  return ys[n - 1];
}
uint32_t picRGB(int scene, float u, float v) {
  if (scene == 0) {   // mesa sunset
    uint32_t c;
    float t = v / 0.74f;
    if (t < 0.45f) c = mixc(0x3A4FB0, 0xD65A8A, t / 0.45f);
    else if (t < 0.8f) c = mixc(0xD65A8A, 0xFF9F45, (t - 0.45f) / 0.35f);
    else c = mixc(0xFF9F45, 0xFFD27A, (t - 0.8f) / 0.2f);
    float du = u - 0.645f, dv = v - 0.586f;
    if (du * du + dv * dv < 0.0156f) c = 0xFFF3B0;
    static const float x1[] = { 0, .117f, .156f, .332f, .375f, .586f, .629f, .82f, .863f, 1 };
    static const float y1[] = { .586f, .586f, .504f, .504f, .586f, .605f, .484f, .484f, .596f, .586f };
    static const float x2[] = { 0, .078f, .117f, .293f, .344f, .508f, .551f, .707f, .75f, 1 };
    static const float y2[] = { .674f, .674f, .566f, .566f, .68f, .688f, .621f, .621f, .688f, .68f };
    if (v > ridge(u, x1, y1, 10)) c = 0xA04C6C;
    if (v > ridge(u, x2, y2, 10)) c = 0x702C48;
    if (v > 0.762f) c = mixc(0xB8603A, 0x7A3A20, (v - 0.762f) / 0.238f);
    return c;
  }
  if (scene == 1) {   // synth sun over a grid
    if (v < 0.586f) {
      uint32_t c = grad3(v / 0.586f, 0x2A0A5E, 0, 0xFF3D8B, 0.6f, 0xFFB35C);
      float du = u - 0.5f, dv = v - 0.488f;
      if (du * du + dv * dv < 0.0665f) {
        bool gap = false;
        for (int i = 0; i < 8; i++) { float y0 = (196 + i * 13) / 512.0f, h = (2 + i * 1.3f) / 512.0f; if (v >= y0 && v < y0 + h) gap = true; }
        if (!gap) c = mixc(0xFFF27A, 0xFF4F8B, (v - 0.215f) / 0.37f);
      }
      static const float ax[] = { 0, .137f, .254f, .371f, .45f }, ay[] = { .488f, .42f, .512f, .453f, .586f };
      static const float bx[] = { .625f, .742f, .859f, 1 }, by[] = { .586f, .498f, .4f, .469f };
      if (u < 0.45f && v > ridge(u, ax, ay, 5)) c = 0x3C1466;
      if (u > 0.625f && v > ridge(u, bx, by, 4)) c = 0x3C1466;
      return c;
    }
    float d = (v - 0.586f) / 0.414f;
    uint32_t c = 0x2B0F4F;
    float lines = fmodf(1.0f / max(0.02f, d) * 2.0f, 1.0f);
    if (lines < 0.12f) c = 0xFF3D8B;
    float gx = (u - 0.5f) / max(0.05f, d) * 6.0f;
    if (fabsf(gx - roundf(gx)) < 0.08f / max(0.3f, d)) c = 0xFF3D8B;
    return c;
  }
  if (scene == 2) {   // open sea
    if (v < 0.586f) {
      uint32_t c = mixc(0x4FA8FF, 0xE2F4FF, v / 0.586f);
      float du = u - 0.234f, dv = v - 0.215f;
      if (du * du + dv * dv < 0.0088f) c = 0xFFF7C2;
      float e[6][4] = { { .586f, .156f, .117f, .039f }, { .684f, .137f, .078f, .043f }, { .508f, .18f, .086f, .029f }, { .82f, .313f, .098f, .031f }, { .898f, .297f, .07f, .035f }, { .156f, .39f, .09f, .027f } };
      for (auto &q : e) { float a = (u - q[0]) / q[2], b = (v - q[1]) / q[3]; if (a * a + b * b < 1) c = 0xFFFFFF; }
      return c;
    }
    uint32_t c = mixc(0x1A78D6, 0x0B3F8F, (v - 0.586f) / 0.414f);
    float wy = fmodf(v * 512 - 312 + sinf(u * 512 / 22 + v * 30) * 3, 17);
    if (wy >= 0 && wy < 2) c = mixc(c, 0xFFFFFF, 0.4f);
    if (u > 0.586f && u < 0.781f && v > 0.645f && v < 0.684f) c = 0xC0392B;
    return c;
  }
  // bloom
  float du = u - 0.5f, dv = v - 0.5f, r = sqrtf(du * du + dv * dv), a = atan2f(dv, du);
  uint32_t c = grad3(min(1.0f, r / 0.7f), 0xFFF6CC, 0, 0xFFC27A, 0.6f, 0xFF7F50);
  float pet = fabsf(sinf(a * 7));
  if (r > 0.1f && r < 0.24f + 0.08f * pet) c = (int)((a + 3.1416f) / 6.2832f * 14) % 2 ? 0xFF4F7B : 0xFF6A90;
  float pet2 = fabsf(sinf(a * 5 + 0.3f));
  if (r > 0.08f && r < 0.15f + 0.04f * pet2) c = 0xFFA6C4;
  if (r < 0.1f) { c = 0x6B3A10; if (fmodf(r * 120 + a * 3, 2.4f) < 0.6f) c = 0xF2C14E; }
  return c;
}

// ---------- maze ----------
#define MAXW 103
#define MAXN (MAXW * MAXW)
const int SIZE_R[3] = { 19, 35, 51 };
const char *SIZE_NAME[3] = { "SMALL", "BIG", "HUGE" };
const uint32_t SIZE_BASE[3] = { 1000, 3000, 6000 };
const int SIZE_PAR[3] = { 60, 180, 360 };

int W, H, N, startI, goalI;
uint8_t g[MAXN], kind[MAXN], seen[MAXN], visited[MAXN], crater[MAXN], vis[MAXN];
int16_t d0[MAXN], dG[MAXN], safeD[MAXN];
int16_t q[MAXN];
uint16_t tileCol[MAXN];   // wall or floor tinted by the hidden picture
uint8_t blockMap[MAXN];

uint32_t rngState = 1;
uint32_t rnd() { rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5; return rngState; }
float rndf() { return (rnd() & 0xFFFFFF) / 16777216.0f; }

void genMaze(int rw, int rh) {
  W = rw * 2 + 1; H = rh * 2 + 1; N = W * H;
  memset(g, 0, N);
  static uint8_t vcell[(MAXW / 2) * (MAXW / 2)];
  memset(vcell, 0, rw * rh);
  // iterative depth-first carve, the stack reuses the queue buffer
  int sp = 0; q[sp++] = 0; vcell[0] = 1; g[W + 1] = 1;
  const int D[4][2] = { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } };
  while (sp) {
    int cur = q[sp - 1], cx = cur % rw, cy = cur / rw, opts[4], no = 0;
    for (int k = 0; k < 4; k++) { int nx = cx + D[k][0], ny = cy + D[k][1]; if (nx >= 0 && ny >= 0 && nx < rw && ny < rh && !vcell[ny * rw + nx]) opts[no++] = k; }
    if (!no) { sp--; continue; }
    int k = opts[(int)(rndf() * no)], nx = cx + D[k][0], ny = cy + D[k][1];
    vcell[ny * rw + nx] = 1;
    g[(cy * 2 + 1 + D[k][1]) * W + (cx * 2 + 1 + D[k][0])] = 1;
    g[(ny * 2 + 1) * W + (nx * 2 + 1)] = 1;
    q[sp++] = ny * rw + nx;
  }
  // knock out some dead ends so there are loops
  for (int y = 0; y < rh; y++) for (int x = 0; x < rw; x++) {
    int gx = x * 2 + 1, gy = y * 2 + 1, n = 0, walls[4], nw = 0;
    for (int k = 0; k < 4; k++) { int wx = gx + D[k][0], wy = gy + D[k][1]; if (g[wy * W + wx]) n++; else if (wx > 0 && wy > 0 && wx < W - 1 && wy < H - 1) walls[nw++] = wy * W + wx; }
    if (n == 1 && nw && rndf() < 0.3f) g[walls[(int)(rndf() * nw)]] = 1;
  }
}
void bfs(int16_t *d, int src, const uint8_t *block, int target) {
  for (int i = 0; i < N; i++) d[i] = -1;
  int h = 0, t = 0; q[t++] = src; d[src] = 0;
  while (h < t) {
    int c = q[h++]; if (c == target) break;
    int nb[4] = { c - 1, c + 1, c - W, c + W };
    for (int k = 0; k < 4; k++) { int n = nb[k]; if (n < 0 || n >= N || !g[n] || d[n] >= 0 || (block && block[n])) continue; d[n] = d[c] + 1; q[t++] = n; }
  }
}

// ---------- game state ----------
int sizeIdx = 0, palIdx = 0, sceneIdx = 0;
int px, py; float fx, fy; uint32_t moveT = 0, moveDur = 0;
int histBuf[64], histN = 0, histHead = 0;
uint32_t steps = 0, blasts = 0, falls = 0, compass = 0;
uint32_t startMs = 0, elapsedMs = 0; bool started = false, won = false;
uint32_t flareUntil = 0, lockUntil = 0, winT = 0, warpT = 0;
int faceX = 1, faceY = 0;
float camX, camY;
uint8_t state = 0;   // 0 title, 1 play, 2 reveal, 3 results
int newRank = -1; uint32_t lastScore = 0, lastBonus = 0, lastPen = 0;
char toastBuf[44]; uint32_t toastUntil = 0;
Particle parts[40]; int nParts = 0;
uint32_t shakeUntil = 0;
int pendingThrow = 0, pendingFall = -1; uint32_t pendingAt = 0;

void toast(const char *m) { strncpy(toastBuf, m, sizeof(toastBuf) - 1); toastBuf[sizeof(toastBuf) - 1] = 0; toastUntil = millis() + 2400; }

void buildColors() {
  const Pal &p = PALS[palIdx];
  for (int i = 0; i < N; i++) {
    uint32_t ic = picRGB(sceneIdx, (i % W + 0.5f) / W, (i / W + 0.5f) / H);
    tileCol[i] = hex(g[i] ? mixc(p.floor, ic, 0.22f) : mixc(p.wall, ic, 0.17f));
  }
}
int hintAt(int i) {
  if (!g[i]) return 0;
  int n = 0;
  for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { if (!dx && !dy) continue; int j = i + dy * W + dx; if (j >= 0 && j < N && kind[j] == 1) n++; }
  return n;
}
bool los(int x0, int y0, int x1, int y1) {
  int n = max(abs(x1 - x0), abs(y1 - y0)) * 3;
  for (int s = 1; s < n; s++) {
    float t = s / (float)n; int x = (int)roundf(x0 + (x1 - x0) * t), y = (int)roundf(y0 + (y1 - y0) * t);
    if (x == x1 && y == y1) return true;
    if (!g[y * W + x]) return false;
  }
  return true;
}
#define RADIUS 6
void computeVis() {
  for (int dy = -RADIUS - 1; dy <= RADIUS + 1; dy++) for (int dx = -RADIUS - 1; dx <= RADIUS + 1; dx++) {
    int x = px + dx, y = py + dy; if (x < 0 || y < 0 || x >= W || y >= H) continue;
    vis[y * W + x] = 0;
  }
  // clear any stale marks from a jump
  static int lastPX = -1, lastPY = -1;
  if (lastPX >= 0 && (abs(lastPX - px) > 1 || abs(lastPY - py) > 1)) memset(vis, 0, N);
  lastPX = px; lastPY = py;
  for (int dy = -RADIUS; dy <= RADIUS; dy++) for (int dx = -RADIUS; dx <= RADIUS; dx++) {
    if (dx * dx + dy * dy > RADIUS * RADIUS + RADIUS) continue;
    int x = px + dx, y = py + dy; if (x < 0 || y < 0 || x >= W || y >= H) continue;
    if (!los(px, py, x, y)) continue;
    int i = y * W + x; vis[i] = 1; seen[i] = 1;
  }
}
void setPos(int x, int y, uint32_t dur) {
  float t = moveDur ? constrain((millis() - moveT) / (float)moveDur, 0.0f, 1.0f) : 1, e = 1 - (1 - t) * (1 - t);
  fx = fx + (px - fx) * e; fy = fy + (py - fy) * e;
  px = x; py = y; moveT = millis(); moveDur = dur;
  computeVis();
}

void newGame() {
  rngState = esp_random() | 1;
  int rs = SIZE_R[sizeIdx];
  genMaze(rs, rs);
  startI = W + 1;
  bfs(d0, startI, nullptr, -1);
  goalI = startI; int best = -1;
  for (int i = 0; i < N; i++) if (d0[i] > best) { best = d0[i]; goalI = i; }
  bfs(dG, goalI, nullptr, -1);
  memset(kind, 0, N); memset(blockMap, 0, N);
  // shuffled floor order: walk a random stride through every tile
  int rooms = rs * rs;
  uint32_t stride = 7919, off = rnd() % N;
  uint32_t fi = 0;
  auto nextFloor = [&](int &out) -> bool {
    while (fi < (uint32_t)N) { int j = (off + fi * stride) % N; fi++; if (g[j]) { out = j; return true; } }
    return false;
  };
  auto placeBlocking = [&](int k, int n) {
    int c = 0, j;
    while (c < n && nextFloor(j)) {
      if (kind[j] || d0[j] < 9 || dG[j] < 5) continue;
      blockMap[j] = 1;
      bfs(safeD, startI, blockMap, goalI);
      if (safeD[goalI] >= 0) { kind[j] = k; c++; } else blockMap[j] = 0;
    }
  };
  auto placeFree = [&](int k, int n) {
    int c = 0, j;
    while (c < n && nextFloor(j)) { if (kind[j] || d0[j] < 6 || dG[j] < 4) continue; kind[j] = k; c++; }
  };
  placeBlocking(2, (int)roundf(rooms * .007f) + 1);
  placeBlocking(1, (int)roundf(rooms * .03f));
  placeFree(3, (int)roundf(rooms * .005f) + 1);
  placeFree(4, (int)roundf(rooms * .004f) + 1);
  placeFree(5, (int)roundf(rooms * .003f) + 1);
  bfs(safeD, startI, blockMap, -1);
  memset(seen, 0, N); memset(visited, 0, N); memset(crater, 0, N); memset(vis, 0, N);
  palIdx = 0; sceneIdx = rnd() % NSCENES;
  buildColors();
  px = py = 1; fx = fy = 1; moveDur = 0;
  camX = px; camY = py;
  histN = 0; steps = blasts = falls = compass = 0;
  started = false; won = false; elapsedMs = 0;
  flareUntil = lockUntil = 0; nParts = 0; pendingThrow = 0; pendingFall = -1;
  visited[startI] = 1;
  computeVis();
}

void pushHist(int i) { histBuf[histHead] = i; histHead = (histHead + 1) % 64; if (histN < 64) histN++; }

void explode(int i) {
  kind[i] = 0; crater[i] = 1; blasts++;
  uint16_t cols[5] = { hex(0xFF4400), hex(0xFF9900), hex(0xFFE066), hex(0x666666), hex(0x999999) };
  nParts = 0;
  for (int k = 0; k < 40; k++) { float a = rndf() * 6.283f, sp = 2 + rndf() * 8; parts[nParts++] = { (float)(i % W) + .5f, (float)(i / W) + .5f, cosf(a) * sp, sinf(a) * sp, 0.5f + rndf() * 0.7f, cols[k % 5] }; }
  shakeUntil = millis() + 400; lockUntil = millis() + 900;
  pendingThrow = 1; pendingAt = millis() + 420;
  toast("KABOOM. THROWN BACK");
}
void fall(int i) {
  falls++; lockUntil = millis() + 950;
  pendingFall = i; pendingAt = millis() + 560;
  toast("PITFALL. YOU DROPPED");
}
void win() {
  won = true; winT = millis();
  uint32_t t = elapsedMs / 1000;
  int bonus = max(0, SIZE_PAR[sizeIdx] - (int)t) * 10;
  int pen = blasts * 250 + falls * 100;
  lastBonus = bonus; lastPen = pen;
  lastScore = max(1, (int)SIZE_BASE[sizeIdx] + bonus - pen);
  newRank = scores.add(lastScore);
  memset(seen, 1, N);
  state = 2;
}
void tryMove(int dx, int dy) {
  if (won || millis() < lockUntil) return;
  faceX = dx; faceY = dy;
  int nx = px + dx, ny = py + dy, i = ny * W + nx;
  if (nx < 0 || ny < 0 || nx >= W || ny >= H || !g[i]) return;
  if (!started) { started = true; startMs = millis(); }
  pushHist(py * W + px);
  setPos(nx, ny, 85);
  steps++; visited[i] = 1;
  if (compass > 0) compass--;
  int k = kind[i];
  if (i == goalI) win();
  else if (k == 1) explode(i);
  else if (k == 2) fall(i);
  else if (k == 3) { kind[i] = 0; flareUntil = millis() + 2700; lockUntil = millis() + 2700; toast("FLARE. THE MAZE LIGHTS UP"); }
  else if (k == 4) { kind[i] = 0; palIdx = (palIdx + 1) % NPALS; sceneIdx = (sceneIdx + 1) % NSCENES; buildColors(); warpT = millis(); toast("COLOR WARP"); }
  else if (k == 5) { kind[i] = 0; compass += 60; toast("COMPASS. POINTS AT THE EXIT"); }
}
void pendingStep() {
  if (!pendingThrow && pendingFall < 0) return;
  if (millis() < pendingAt) return;
  if (pendingThrow) {
    pendingThrow = 0;
    int n = min(10, histN);
    if (n > 0) {
      int idx = (histHead - n + 64) % 64, j = histBuf[idx];
      histHead = idx; histN -= n;
      setPos(j % W, j / W, 340);
    }
  }
  if (pendingFall >= 0) {
    int i = pendingFall; pendingFall = -1;
    int x0 = i % W, y0 = i / W, dest = -1, minD = max(14, W / 4);
    for (int t = 0; t < 800; t++) {
      int j = rnd() % N;
      if (!g[j] || kind[j] || j == goalI || safeD[j] < 0 || dG[j] < 12) continue;
      if (abs(j % W - x0) + abs(j / W - y0) < minD) continue;
      dest = j; break;
    }
    if (dest < 0) dest = startI;
    px = dest % W; py = dest / W; fx = px; fy = py; moveDur = 0; histN = 0; visited[dest] = 1;
    shakeUntil = millis() + 250;
    computeVis();
  }
}

// ---------- drawing ----------
#define TS 12
#define VIEW_Y 22
#define VIEW_H 252
Btn bMenu = { 112, 4, 56, 20 };
Btn bSize = { 16, 196, 140, 24 }, bCtrl = { 16, 224, 140, 24 }, bAxis = { 16, 252, 68, 20 }, bFlip = { 88, 252, 68, 20 };
Btn bGo = { 16, 280, 140, 30 };

bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void bevel(int x, int y, int w, int h, bool in) {
  cv->fillRect(x, y, w, h, C_PANEL);
  cv->drawFastHLine(x, y, w, in ? C_DARK : 0xFFFF); cv->drawFastVLine(x, y, h, in ? C_DARK : 0xFFFF);
  cv->drawFastHLine(x, y + h - 1, w, in ? 0xFFFF : C_INK); cv->drawFastVLine(x + w - 1, y, h, in ? 0xFFFF : C_INK);
}
void drawBtn(const Btn &b, const char *s) {
  bevel(b.x, b.y, b.w, b.h, false);
  int w = strlen(s) * 6;
  cv->setTextSize(1);
  cv->setTextColor(C_INK);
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
void textAt(const char *s, int x, int y, uint16_t col) { cv->setTextSize(1); cv->setTextColor(col); cv->setCursor(x, y); cv->print(s); }

void drawFlag(int x, int y) {
  cv->fillRect(x + 3, y + 1, 1, TS - 2, C_INK);
  for (int a = 0; a < 3; a++) for (int b = 0; b < 2; b++) cv->fillRect(x + 4 + a * 2, y + 1 + b * 2, 2, 2, (a + b) % 2 ? C_INK : 0xFFFF);
  cv->drawRect(x + 4, y + 1, 6, 4, C_INK);
}
void drawItem(int k, int x, int y) {
  if (k == 1) { cv->fillCircle(x + 6, y + 6, 3, C_INK); cv->drawFastHLine(x + 1, y + 6, 10, C_INK); cv->drawFastVLine(x + 6, y + 1, 10, C_INK); cv->fillRect(x + 5, y + 5, 1, 1, 0xFFFF); }
  else if (k == 2) { cv->fillCircle(x + 6, y + 6, 4, C_INK); cv->drawCircle(x + 6, y + 6, 5, C_DARK); }
  else if (k == 3) { cv->fillTriangle(x + 6, y + 1, x + 3, y + 10, x + 9, y + 10, hex(0xFF5000)); cv->fillCircle(x + 6, y + 3, 2, hex(0xFFE066)); }
  else if (k == 4) { cv->fillTriangle(x + 6, y + 1, x + 1, y + 10, x + 11, y + 10, hex(0xFF55FF)); cv->drawTriangle(x + 6, y + 1, x + 1, y + 10, x + 11, y + 10, C_INK); }
  else if (k == 5) { cv->fillCircle(x + 6, y + 6, 4, 0xFFFF); cv->drawCircle(x + 6, y + 6, 4, C_INK); cv->fillTriangle(x + 6, y + 2, x + 5, y + 6, x + 7, y + 6, hex(0xE00000)); }
}

void drawMaze() {
  const Pal &p = PALS[palIdx];
  uint32_t now = millis();
  float t = moveDur ? constrain((now - moveT) / (float)moveDur, 0.0f, 1.0f) : 1, e = 1 - (1 - t) * (1 - t);
  float rx = fx + (px - fx) * e, ry = fy + (py - fy) * e;
  if (t >= 1) { fx = px; fy = py; }
  camX += (rx - camX) * 0.25f; camY += (ry - camY) * 0.25f;
  int sx = 0, sy = 0;
  if (now < shakeUntil) { sx = (int)(rnd() % 7) - 3; sy = (int)(rnd() % 7) - 3; }
  float ox = SW / 2.0f - (camX + 0.5f) * TS + sx, oy = VIEW_Y + VIEW_H / 2.0f - (camY + 0.5f) * TS + sy;
  bool flare = now < flareUntil;
  uint16_t fog = hex(p.fog), fogDot = hex(p.fogDot), trail = hex(p.trail);
  int x0 = max(0, (int)floorf(-ox / TS)), x1 = min(W - 1, (int)ceilf((SW - ox) / TS));
  int y0 = max(0, (int)floorf((VIEW_Y - oy) / TS)), y1 = min(H - 1, (int)ceilf((VIEW_Y + VIEW_H - oy) / TS));
  cv->fillRect(0, VIEW_Y, SW, VIEW_H, fog);
  for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
    int i = y * W + x, X = (int)(ox + x * TS), Y = (int)(oy + y * TS);
    if (Y + TS <= VIEW_Y || Y >= VIEW_Y + VIEW_H) continue;
    bool v = vis[i] || flare;
    if (!seen[i] && !flare) { cv->drawPixel(X + 1, Y + 1, fogDot); cv->drawPixel(X + 7, Y + 7, fogDot); continue; }
    uint16_t c = tileCol[i];
    cv->fillRect(X, Y, TS, TS, c);
    if (!g[i]) {
      cv->drawFastHLine(X, Y, TS, 0xFFFF); cv->drawFastVLine(X, Y, TS, 0xFFFF);
      cv->drawFastHLine(X, Y + TS - 1, TS, C_DARK); cv->drawFastVLine(X + TS - 1, Y, TS, C_DARK);
    } else {
      if (crater[i]) { cv->fillCircle(X + 6, Y + 6, 4, C_DARK); }
      if (visited[i]) cv->fillRect(X + 5, Y + 5, 2, 2, trail);
      if (v) {
        int k = kind[i];
        if (k) drawItem(k, X, Y);
        else if (i != goalI) { int h = hintAt(i); if (h && !(x == px && y == py)) { char b[2] = { (char)('0' + h), 0 }; textAt(b, X + 3, Y + 2, hex(NUMC[h])); } }
      }
      if (i == goalI) drawFlag(X, Y);
    }
    if (!v) {   // remembered but out of sight: veil it with the fog color
      for (int yy = 0; yy < TS; yy += 2) for (int xx = (yy / 2) % 2; xx < TS; xx += 2) cv->drawPixel(X + xx, Y + yy, fog);
    }
  }
  // player, a little smiley in the desktop puzzle style
  int PX = (int)(ox + rx * TS), PY = (int)(oy + ry * TS);
  cv->fillCircle(PX + 6, PY + 6, 5, hex(0xFFE000));
  cv->drawCircle(PX + 6, PY + 6, 5, C_INK);
  cv->drawPixel(PX + 4, PY + 5, C_INK); cv->drawPixel(PX + 8, PY + 5, C_INK);
  cv->drawFastHLine(PX + 4, PY + 8, 5, C_INK);
  // blast sparks
  for (int k = 0; k < nParts; k++) {
    Particle &q2 = parts[k];
    if (q2.life <= 0) continue;
    cv->fillRect((int)(ox + q2.x * TS), (int)(oy + q2.y * TS), 2, 2, q2.col);
  }
}

void drawHud() {
  bevel(0, 0, SW, VIEW_Y, false);
  char b[40];
  uint32_t s = (started ? (won ? elapsedMs : millis() - startMs) : 0) / 1000;
  snprintf(b, sizeof(b), "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
  bevel(3, 3, 40, 16, true); textAt(b, 7, 7, hex(0xFF0000));
  snprintf(b, sizeof(b), "%lu", (unsigned long)steps);
  bevel(SW - 43, 3, 40, 16, true); textAt(b, SW - 39, 7, hex(0xFF0000));
  // face in the middle like the classic game
  int fxm = SW / 2;
  bevel(fxm - 9, 2, 18, 18, false);
  cv->fillCircle(fxm, 11, 6, hex(0xFFE000)); cv->drawCircle(fxm, 11, 6, C_INK);
  cv->drawPixel(fxm - 2, 9, C_INK); cv->drawPixel(fxm + 2, 9, C_INK);
  if (millis() < lockUntil && !won) cv->drawCircle(fxm, 14, 1, C_INK); else cv->drawFastHLine(fxm - 2, 13, 5, C_INK);
  // bottom strip: mine sense, compass and toasts
  bevel(0, VIEW_Y + VIEW_H, SW, SH - VIEW_Y - VIEW_H, false);
  int y = VIEW_Y + VIEW_H + 4;
  if (millis() < toastUntil) textAt(toastBuf, 4, y, C_INK);
  else {
    int n = 0;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if ((dx || dy) && kind[(py + dy) * W + px + dx] == 1) n++;
    snprintf(b, sizeof(b), "%s  MINES NEAR %d", SIZE_NAME[sizeIdx], n);
    textAt(b, 4, y, n ? hex(0xFF0000) : C_INK);
  }
  int cy = VIEW_Y + VIEW_H + 22;
  if (compass > 0) {
    float a = atan2f((float)(goalI / W - py), (float)(goalI % W - px));
    int cx = 150;
    cv->fillCircle(cx, cy + 8, 9, 0xFFFF); cv->drawCircle(cx, cy + 8, 9, C_INK);
    cv->fillTriangle(cx + cosf(a) * 8, cy + 8 + sinf(a) * 8, cx + cosf(a + 2.5f) * 4, cy + 8 + sinf(a + 2.5f) * 4, cx + cosf(a - 2.5f) * 4, cy + 8 + sinf(a - 2.5f) * 4, hex(0xE00000));
    snprintf(b, sizeof(b), "COMPASS %lu", (unsigned long)compass);
    textAt(b, 4, cy + 4, C_INK);
  } else {
    snprintf(b, sizeof(b), "BLASTS %lu  FALLS %lu", (unsigned long)blasts, (unsigned long)falls);
    textAt(b, 4, cy + 4, C_DARK);
  }
  if (onDeck) textAt("HOLD BOOT 3S: MENU", 4, cy + 18, C_DARK);
}

void drawTitle() {
  cv->fillScreen(hex(0x008080));
  bevel(8, 30, SW - 16, 290 - 30 + 24, false);
  cv->fillRect(11, 33, SW - 22, 14, C_TITLE);
  textAt("FogWarren", 15, 36, 0xFFFF);
  if (onDeck) drawBtn(bMenu, "MENU");
  textC("FOG", 60, 4, C_INK);
  textC("WARREN", 98, 3, C_TITLE);
  char b[32];
  snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best());
  textC(b, 134, 1, C_INK);
  textC("FIND THE FLAG IN THE FOG", 152, 1, C_INK);
  textC("NUMBERS COUNT NEARBY MINES", 166, 1, C_DARK);
  snprintf(b, sizeof(b), "MAZE: %s", SIZE_NAME[sizeIdx]);
  drawBtn(bSize, b);
  drawBtn(bCtrl, ctrlMode == 0 && hasImu ? "TILT ON" : (hasImu ? "TILT OFF" : "TOUCH ONLY"));
  if (hasImu) { drawBtn(bAxis, tiltAxis == 0 ? "AXES" : "SWAPPED"); drawBtn(bFlip, tiltFlip ? "FLIPPED" : "NORMAL"); }
  drawBtn(bGo, "NEW MAZE");
}

void drawReveal() {
  cv->fillScreen(C_BG);
  // the whole maze, revealed, with the hidden picture showing through
  float cell = min((float)(SW - 8) / W, 240.0f / H);
  int ox = (SW - (int)(cell * W)) / 2, oy = 30;
  float p = min(1.0f, (millis() - winT) / 3000.0f);
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    int i = y * W + x;
    uint32_t pic = picRGB(sceneIdx, (x + 0.5f) / W, (y + 0.5f) / H);
    uint32_t base = g[i] ? PALS[palIdx].floor : PALS[palIdx].wall;
    uint16_t c = hex(mixc(mixc(base, pic, g[i] ? 0.22f : 0.17f), pic, p));
    cv->fillRect(ox + (int)(x * cell), oy + (int)(y * cell), (int)ceilf(cell), (int)ceilf(cell), c);
  }
  textC("YOU ESCAPED", 8, 2, C_TITLE);
  textC(SCENE_NAMES[sceneIdx], 280, 1, C_INK);
}

void drawResults() {
  cv->fillScreen(hex(0x008080));
  bevel(8, 30, SW - 16, 270, false);
  cv->fillRect(11, 33, SW - 22, 14, C_TITLE);
  textAt("Escaped", 15, 36, 0xFFFF);
  if (onDeck) drawBtn(bMenu, "MENU");
  char b[40];
  uint32_t s = elapsedMs / 1000;
  snprintf(b, sizeof(b), "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
  textC(b, 56, 2, C_INK);
  snprintf(b, sizeof(b), "%lu", (unsigned long)lastScore);
  textC(b, 80, 3, C_TITLE);
  snprintf(b, sizeof(b), "BASE %lu  TIME +%lu", (unsigned long)SIZE_BASE[sizeIdx], (unsigned long)lastBonus);
  textC(b, 110, 1, C_INK);
  snprintf(b, sizeof(b), "BLASTS AND FALLS -%lu", (unsigned long)lastPen);
  textC(b, 122, 1, C_INK);
  textC(newRank == 0 ? "NEW BEST" : (newRank > 0 ? "NEW HIGH SCORE" : ""), 138, 1, hex(0xFF0000));
  textC("HIGH SCORES", 156, 1, C_DARK);
  for (int i = 0; i < scores.count; i++) {
    textAt(scores.list[i].tag, 22, 172 + i * 16, i == newRank ? hex(0xFF0000) : C_INK);
    snprintf(b, sizeof(b), "%lu", (unsigned long)scores.list[i].score);
    textAt(b, SW - 22 - strlen(b) * 6, 172 + i * 16, i == newRank ? hex(0xFF0000) : C_INK);
  }
  if ((millis() / 500) % 2) textC("TAP FOR THE TITLE", 280, 1, C_INK);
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


float tiltZeroX = 0, tiltZeroY = 0;
uint32_t lastStepMs = 0;
void readMove(bool tap) {
  int dx = 0, dy = 0;
  if (touchDown && touchY >= VIEW_Y && touchY < VIEW_Y + VIEW_H) {
    float PX = SW / 2.0f, PY = VIEW_Y + VIEW_H / 2.0f;
    float ddx = touchX - PX, ddy = touchY - PY;
    if (fabsf(ddx) > 6 || fabsf(ddy) > 6) { if (fabsf(ddx) > fabsf(ddy)) dx = ddx > 0 ? 1 : -1; else dy = ddy > 0 ? 1 : -1; }
  } else if (ctrlMode == 0 && hasImu) {
    float tx = accX - tiltZeroX, ty = accY - tiltZeroY;
    if (tiltFlip) { tx = -tx; ty = -ty; }
    if (tiltAxis == 1) { float t2 = tx; tx = ty; ty = t2; }
    if (fabsf(tx) > 0.18f || fabsf(ty) > 0.18f) { if (fabsf(tx) > fabsf(ty)) dx = tx > 0 ? 1 : -1; else dy = ty > 0 ? 1 : -1; }
  }
  if (!dx && !dy) return;
  uint32_t now = millis();
  if (tap || now - lastStepMs >= 130) { lastStepMs = now; tryMove(dx, dy); }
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
  imuInit();
  prefs.begin("fogwarren", false);
  scores.begin(prefs);
  sizeIdx = prefs.getUChar("size", 0) % 3;
  ctrlMode = hasImu ? prefs.getUChar("ctrl", 1) : 1;
  tiltAxis = prefs.getUChar("axis", 0);
  tiltFlip = prefs.getUChar("flip", 0);
}

bool wasDown = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 20) { delay(1); return; }
  float dt = (now - lastFrame) / 1000.0f;
  lastFrame = now;
  touchRead();
  imuRead();
  deckPoll();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;

  if (state == 0) {
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      else if (inBtn(bSize, touchX, touchY)) { sizeIdx = (sizeIdx + 1) % 3; prefs.putUChar("size", sizeIdx); }
      else if (hasImu && inBtn(bCtrl, touchX, touchY)) { ctrlMode = 1 - ctrlMode; prefs.putUChar("ctrl", ctrlMode); }
      else if (hasImu && inBtn(bAxis, touchX, touchY)) { tiltAxis = 1 - tiltAxis; prefs.putUChar("axis", tiltAxis); }
      else if (hasImu && inBtn(bFlip, touchX, touchY)) { tiltFlip = 1 - tiltFlip; prefs.putUChar("flip", tiltFlip); }
      else if (inBtn(bGo, touchX, touchY)) {
        cv->fillScreen(hex(0x008080)); textC("DIGGING THE WARREN", 150, 1, 0xFFFF); cv->flush();
        newGame(); tiltZeroX = accX; tiltZeroY = accY; state = 1; wasDown = true;
      }
    }
    if (state == 0) drawTitle();
  } else if (state == 1) {
    readMove(tap);
    pendingStep();
    if (started && !won) elapsedMs = now - startMs;
    for (int k = 0; k < nParts; k++) { Particle &q2 = parts[k]; if (q2.life <= 0) continue; q2.x += q2.vx * dt; q2.y += q2.vy * dt; q2.vx *= 0.9f; q2.vy *= 0.9f; q2.life -= dt; }
    if (state == 1) { drawMaze(); drawHud(); }
  } else if (state == 2) {
    drawReveal();
    if (now - winT > 4400 || (tap && now - winT > 800)) state = 3;
  } else {
    if (tap) {
      if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
      state = 0;
    }
    drawResults();
  }
  cv->flush();
}
