// Road Sense for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// Clamp the deck to the steering wheel and it sorts what it feels into road classes, live,
// the same idea as the Chassisquiver phone app but run on the deck's own motion sensor.
// The motion sensor is read five hundred times a second in its own task. Gravity is tracked and
// removed, the shake along the gravity line is cut into windows, and each window goes through an FFT.
// Bands: DIPS (slow heave), ROUGH (broken pavement), COARSE (chip seal and tire buzz), BUZZ (engine
// and fine buzz). A narrow steady peak is read as the engine. Sharp single spikes count as HITS.
// TRIP starts and stops a scored drive, SENS sets how hard the deck has to shake for each class,
// and finished trips go into the deck's saved top five scores.
// Back to the Dick Deck menu: MENU, RESET, or hold BOOT for three seconds.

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

#define C_BG hex(0xEEF4FB)
#define C_CARD 0xFFFF
#define C_INK hex(0x1D2433)
#define C_SOFT hex(0x6B7A90)
#define C_LINE hex(0xC9D6E8)
#define C_BLUE hex(0x2F7DE1)
#define C_BLUE2 hex(0x1B5FBF)
#define C_RED hex(0xE0453B)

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

// ---------- motion sensor ----------
// QMI8658A accelerometer, plus or minus four g, internal rate near one thousand, read every two milliseconds
#define FS 500.0f
#define ACC_LSB 8192.0f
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
  imuWrite(0x60, 0xB0);  // soft reset
  delay(30);
  imuWrite(0x02, 0x40);  // address auto increment
  imuWrite(0x03, 0x13);  // accel plus or minus four g, fast rate
  imuWrite(0x08, 0x01);  // accel on
  delay(20);
}
bool imuSample(float &x, float &y, float &z) {
  Wire.beginTransmission(imuAddr);
  Wire.write(0x35);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((uint16_t)imuAddr, (size_t)6, true) != 6) return false;
  uint8_t b[6];
  for (int i = 0; i < 6; i++) b[i] = Wire.read();
  x = (int16_t)(b[0] | (b[1] << 8)) / ACC_LSB;
  y = (int16_t)(b[2] | (b[3] << 8)) / ACC_LSB;
  z = (int16_t)(b[4] | (b[5] << 8)) / ACC_LSB;
  return true;
}

// sampling task: removes gravity, keeps the shake along the gravity line in a ring, counts hits
#define RING 2048
float ring[RING];
volatile uint32_t ringHead = 0;
volatile uint32_t hitCount = 0;
volatile uint32_t lastHitMs = 0;
volatile float hitG = 0.45f;
float gx = 0, gy = 0, gz = 1;

void sampleTask(void *) {
  float x, y, z;
  for (int i = 0; i < 40; i++) {
    if (imuSample(x, y, z)) { gx = x; gy = y; gz = z; }
    vTaskDelay(2);
  }
  float msq = 0.0004f;
  TickType_t wake = xTaskGetTickCount();
  for (;;) {
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(2));
    if (!imuSample(x, y, z)) continue;
    gx += (x - gx) * 0.002f;
    gy += (y - gy) * 0.002f;
    gz += (z - gz) * 0.002f;
    float gm = sqrtf(gx * gx + gy * gy + gz * gz);
    if (gm < 0.2f) gm = 1;
    float dv = ((x - gx) * gx + (y - gy) * gy + (z - gz) * gz) / gm;
    ring[ringHead % RING] = dv;
    ringHead = ringHead + 1;
    float a = fabsf(dv);
    uint32_t now = millis();
    if (a > hitG && a > 5.0f * sqrtf(msq) && now - lastHitMs > 400) { hitCount = hitCount + 1; lastHitMs = now; }
    msq += (dv * dv - msq) * 0.004f;
  }
}

// ---------- analysis ----------
#define NFFT 512
#define HOP 256
float fre[NFFT], fim[NFFT], win[NFFT], twc[NFFT / 2], tws[NFFT / 2];
uint32_t lastAnalyzed = 0;

void fftInit() {
  for (int i = 0; i < NFFT; i++) win[i] = 0.5f - 0.5f * cosf(2 * PI * i / (NFFT - 1));
  for (int i = 0; i < NFFT / 2; i++) { twc[i] = cosf(2 * PI * i / NFFT); tws[i] = -sinf(2 * PI * i / NFFT); }
}
void fft() {
  for (int i = 1, j = 0; i < NFFT; i++) {
    int bit = NFFT >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { float t = fre[i]; fre[i] = fre[j]; fre[j] = t; t = fim[i]; fim[i] = fim[j]; fim[j] = t; }
  }
  for (int len = 2; len <= NFFT; len <<= 1) {
    int step = NFFT / len;
    for (int i = 0; i < NFFT; i += len)
      for (int k = 0; k < len / 2; k++) {
        float wr = twc[k * step], wi = tws[k * step];
        int a = i + k, b = i + k + len / 2;
        float xr = fre[b] * wr - fim[b] * wi, xi = fre[b] * wi + fim[b] * wr;
        fre[b] = fre[a] - xr; fim[b] = fim[a] - xi;
        fre[a] += xr; fim[a] += xi;
      }
  }
}

enum { CL_WAIT, CL_STILL, CL_IDLE, CL_SMOOTH, CL_DIPS, CL_ROUGH, CL_COARSE, CL_BAD, NCLASS };
const char *CL_NAME[NCLASS] = { "WAIT", "STILL", "IDLE", "SMOOTH", "DIPS", "ROUGH", "COARSE", "BAD ROAD" };
const char *CL_SUB[NCLASS] = { "WARMING UP", "NOT MOVING", "ENGINE RUNNING", "GOOD PAVEMENT", "SLOW HEAVE", "BROKEN PAVEMENT", "CHIP SEAL BUZZ", "HOLD ON" };
uint16_t clColor(uint8_t c) {
  switch (c) {
    case CL_STILL: return hex(0x9AA6B8);
    case CL_IDLE: return hex(0x8A5CC8);
    case CL_SMOOTH: return hex(0x2E9E5B);
    case CL_DIPS: return hex(0x1E9AA8);
    case CL_ROUGH: return hex(0xE88A1E);
    case CL_COARSE: return hex(0xB8862B);
    case CL_BAD: return C_RED;
    default: return C_BLUE;
  }
}

// bands in g: dips, rough, coarse, buzz
const float BAND_LO[4] = { 1.0f, 5.0f, 20.0f, 60.0f };
const float BAND_HI[4] = { 5.0f, 20.0f, 60.0f, 240.0f };
const char *BAND_NAME[4] = { "DIPS", "ROUGH", "COARSE", "BUZZ" };
float band[4] = { 0, 0, 0, 0 };
float bandShow[4] = { 0, 0, 0, 0 };
float winRms = 0;
float engineHz = 0, lastTonalHz = 0;
bool tonal = false;
uint8_t cls = CL_WAIT;

uint8_t sens = 1;  // 0 low, 1 medium, 2 high
const char *SENS_NAME[3] = { "LOW", "MED", "HIGH" };
float sensMul() { return sens == 0 ? 2.0f : (sens == 1 ? 1.0f : 0.5f); }
void applySens() { hitG = 0.45f * sensMul(); }

#define NHIST 160
HistCol hist[NHIST];
int histN = 0;
uint32_t hitsSeen = 0;

// trip
bool tripOn = false;
uint32_t tripStartMs = 0, tripHits0 = 0, tripMs = 0;
float tripPenalty = 0;
int tripWindows = 0;
int lastTripScore = -1, lastRank = -1;
uint32_t resultUntil = 0;

int tripScore() {
  if (tripWindows == 0) return 100;
  float s = 100.0f * (1.0f - tripPenalty / tripWindows) - 2.0f * (hitCount - tripHits0);
  return constrain((int)lroundf(s), 0, 100);
}

void analyze() {
  uint32_t head = ringHead;
  if (head < NFFT || head - lastAnalyzed < HOP) return;
  lastAnalyzed = head;
  float mean = 0;
  for (int i = 0; i < NFFT; i++) { fre[i] = ring[(head - NFFT + i) % RING]; mean += fre[i]; }
  mean /= NFFT;
  for (int i = 0; i < NFFT; i++) { fre[i] = (fre[i] - mean) * win[i]; fim[i] = 0; }
  fft();
  // band rms in g, Hann window power is three eighths
  const float binHz = FS / NFFT;
  const float norm = 2.0f / ((float)NFFT * NFFT * 0.375f);
  float tot = 0;
  for (int b = 0; b < 4; b++) {
    int k0 = max(1, (int)(BAND_LO[b] / binHz)), k1 = min(NFFT / 2 - 1, (int)(BAND_HI[b] / binHz));
    float p = 0;
    for (int k = k0; k < k1; k++) p += fre[k] * fre[k] + fim[k] * fim[k];
    band[b] = sqrtf(p * norm);
    tot += p * norm;
  }
  winRms = sqrtf(tot);
  // engine: a narrow peak standing far above its neighbors between twelve and one hundred fifty hertz
  int ka = (int)(12.0f / binHz), kb = (int)(150.0f / binHz);
  float best = 0, sum = 0;
  int bk = ka;
  for (int k = ka; k <= kb; k++) {
    float p = fre[k] * fre[k] + fim[k] * fim[k];
    sum += p;
    if (p > best) { best = p; bk = k; }
  }
  float avg = (sum - best) / (kb - ka);
  float hz = bk * binHz;
  bool peaky = avg > 0 && best > 14.0f * avg && sqrtf(best * norm) > 0.004f;
  tonal = peaky && fabsf(hz - lastTonalHz) < 3.0f;
  lastTonalHz = peaky ? hz : 0;
  if (tonal) engineHz = hz;

  float m = sensMul();
  float body = sqrtf(band[0] * band[0] + band[1] * band[1]);
  float grit = sqrtf(band[2] * band[2] + band[3] * band[3]);
  if (winRms < 0.010f * m) cls = CL_STILL;
  else if (tonal && body < 0.025f * m) cls = CL_IDLE;
  else if (winRms > 0.16f * m) cls = CL_BAD;
  else if (winRms < 0.035f * m) cls = CL_SMOOTH;
  else if (band[0] >= band[1] && band[0] >= grit) cls = CL_DIPS;
  else if (band[1] >= grit) cls = CL_ROUGH;
  else cls = CL_COARSE;

  uint32_t h = hitCount;
  HistCol c = { winRms, cls, (uint8_t)(h != hitsSeen) };
  hitsSeen = h;
  if (histN < NHIST) hist[histN++] = c;
  else { memmove(hist, hist + 1, sizeof(HistCol) * (NHIST - 1)); hist[NHIST - 1] = c; }

  if (tripOn && cls != CL_STILL && cls != CL_IDLE) {
    tripPenalty += constrain(winRms / (0.16f * m), 0.0f, 1.0f);
    tripWindows++;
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
uint8_t fitSize(const char *s, int maxSize, int room) {
  int n = strlen(s);
  for (int sz = maxSize; sz > 1; sz--) if (n * 6 * sz <= room) return sz;
  return 1;
}

Btn bTrip = { 4, 272, 64, 44 };
Btn bSens = { 72, 272, 48, 44 };
Btn bMenu = { 124, 272, 44, 44 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }
void drawBtn(const Btn &b, const char *top, const char *bottom, bool hot) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 7, hot ? C_BLUE : C_CARD);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 7, C_BLUE);
  cv->drawRoundRect(b.x + 1, b.y + 1, b.w - 2, b.h - 2, 6, C_BLUE);
  uint16_t ink = hot ? 0xFFFF : C_INK;
  if (bottom) {
    cv->setTextSize(1); cv->setTextColor(hot ? 0xFFFF : C_SOFT);
    cv->setCursor(b.x + (b.w - (int)strlen(top) * 6) / 2, b.y + 9); cv->print(top);
    cv->setTextSize(2); cv->setTextColor(ink);
    cv->setCursor(b.x + (b.w - (int)strlen(bottom) * 12) / 2, b.y + 22); cv->print(bottom);
  } else {
    cv->setTextSize(2); cv->setTextColor(ink);
    cv->setCursor(b.x + (b.w - (int)strlen(top) * 12) / 2, b.y + 15); cv->print(top);
  }
}

float barLen(float g) { return constrain(sqrtf(g / 0.25f), 0.0f, 1.0f); }

void drawScreen() {
  uint32_t now = millis();
  cv->fillScreen(C_BG);
  char b[32];

  // class block
  bool hitFlash = now - lastHitMs < 600 && lastHitMs != 0;
  bool showResult = !tripOn && lastTripScore >= 0 && now < resultUntil;
  uint16_t blk = !hasImu ? C_SOFT : (showResult ? C_BLUE : (hitFlash ? C_RED : clColor(cls)));
  cv->fillRoundRect(4, 4, SW - 8, 100, 10, blk);
  cv->drawRoundRect(4, 4, SW - 8, 100, 10, C_INK);
  if (!hasImu) {
    textC("NO MOTION", 30, 2, 0xFFFF);
    textC("SENSOR FOUND", 54, 2, 0xFFFF);
  } else if (showResult) {
    textC("TRIP SCORE", 14, 1, 0xFFFF);
    snprintf(b, sizeof(b), "%d", lastTripScore);
    textC(b, 30, 5, 0xFFFF);
    if (lastRank == 0) textC("NEW BEST", 82, 1, 0xFFFF);
    else { snprintf(b, sizeof(b), "BEST %lu", (unsigned long)scores.best()); textC(b, 82, 1, 0xFFFF); }
  } else {
    const char *nm = hitFlash ? "HIT" : CL_NAME[cls];
    uint8_t sz = fitSize(nm, 4, SW - 20);
    textC(nm, 40 - sz * 4 + 8, sz, 0xFFFF);
    if (hitFlash) textC("POTHOLE OR JOINT", 80, 1, 0xFFFF);
    else if (cls == CL_IDLE || (tonal && cls != CL_STILL)) {
      snprintf(b, sizeof(b), "ENGINE %d HZ", (int)lroundf(engineHz));
      textC(b, 80, 1, 0xFFFF);
    } else textC(CL_SUB[cls], 80, 1, 0xFFFF);
  }

  // band bars
  for (int i = 0; i < 4; i++) {
    bandShow[i] += (band[i] - bandShow[i]) * 0.35f;
    int y = 112 + i * 16;
    cv->setTextSize(1); cv->setTextColor(C_INK);
    cv->setCursor(6, y + 3); cv->print(BAND_NAME[i]);
    cv->fillRoundRect(50, y, SW - 56, 12, 4, C_CARD);
    cv->drawRoundRect(50, y, SW - 56, 12, 4, C_LINE);
    int w = (int)((SW - 58) * barLen(bandShow[i]));
    if (w > 2) cv->fillRoundRect(51, y + 1, w, 10, 3, i == 3 ? C_BLUE : clColor(i == 0 ? CL_DIPS : (i == 1 ? CL_ROUGH : CL_COARSE)));
  }

  // history strip, newest on the right
  const int hx = 6, hy = 180, hw = NHIST, hh = 58;
  cv->fillRect(hx, hy, hw, hh, C_CARD);
  cv->drawRect(hx - 1, hy - 1, hw + 2, hh + 2, C_INK);
  int x0 = hx + hw - histN;
  for (int i = 0; i < histN; i++) {
    int h = (int)(hh * barLen(hist[i].rms));
    if (h < 1) h = 1;
    cv->drawFastVLine(x0 + i, hy + hh - h, h, clColor(hist[i].cls));
    if (hist[i].hit) cv->drawFastVLine(x0 + i, hy, 6, C_RED);
  }
  cv->drawFastHLine(hx, hy + hh - (int)(hh * barLen(0.035f * sensMul())), hw, C_LINE);

  // trip line
  if (tripOn) tripMs = now - tripStartMs;
  cv->setTextSize(2);
  cv->setTextColor(C_BLUE2);
  cv->setCursor(6, 246);
  snprintf(b, sizeof(b), "%d", tripOn ? tripScore() : (lastTripScore >= 0 ? lastTripScore : 100));
  cv->print(b);
  cv->setTextSize(1);
  cv->setTextColor(C_SOFT);
  cv->setCursor(6 + strlen(b) * 12 + 4, 253);
  cv->print("SCORE");
  uint32_t hits = tripOn ? hitCount - tripHits0 : hitCount;
  uint32_t s = tripMs / 1000;
  snprintf(b, sizeof(b), "%luH %lu:%02lu", (unsigned long)hits, (unsigned long)(s / 60), (unsigned long)(s % 60));
  cv->setTextColor(C_INK);
  cv->setCursor(SW - 6 - strlen(b) * 6, 253);
  cv->print(b);

  drawBtn(bTrip, "TRIP", tripOn ? "STOP" : "GO", tripOn);
  drawBtn(bSens, "SENS", SENS_NAME[sens], false);
  if (onDeck) drawBtn(bMenu, "MENU", nullptr, false);
  cv->flush();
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

void startTrip() {
  tripOn = true;
  tripStartMs = millis();
  tripMs = 0;
  tripHits0 = hitCount;
  tripPenalty = 0;
  tripWindows = 0;
}
void stopTrip() {
  tripOn = false;
  tripMs = millis() - tripStartMs;
  lastTripScore = tripScore();
  lastRank = -1;
  // only a real drive counts for the saved scores
  if (tripMs >= 20000 && tripWindows >= 10) lastRank = scores.add((uint32_t)max(1, lastTripScore));
  resultUntil = millis() + 8000;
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
  prefs.begin("roadsense", false);
  scores.begin(prefs);
  sens = prefs.getUChar("sens", 1);
  if (sens > 2) sens = 1;
  applySens();
  fftInit();
  if (hasImu) xTaskCreate(sampleTask, "rsimu", 4096, nullptr, 5, nullptr);
}

bool wasDown = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (hasImu) analyze();
  if (now - lastFrame < 60) { delay(2); return; }
  lastFrame = now;
  touchRead();
  deckPoll();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;
  if (tap) {
    if (inBtn(bTrip, touchX, touchY) && hasImu) { if (tripOn) stopTrip(); else startTrip(); }
    else if (inBtn(bSens, touchX, touchY)) { sens = (sens + 1) % 3; prefs.putUChar("sens", sens); applySens(); }
    else if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
    else if (touchY < 108) resultUntil = 0;
  }
  drawScreen();
}
