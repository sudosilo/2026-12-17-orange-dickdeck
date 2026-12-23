// ORANGE PHONE EDIT
// Browser stand-in for the Arduino ESP32 core. Dick Deck games compile against this instead of the real board files.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include <math.h>
#include <string>
#include <vector>
#include <list>
#include <algorithm>
#include <type_traits>

// ---------- what the page provides ----------
#define HALFN(n) __attribute__((import_module("deck"), import_name(#n))) n
extern "C" {
void HALFN(hal_delay)(double ms);        // the only call that can put a task to sleep
double HALFN(hal_now)();
void HALFN(hal_spend)(double ms);        // time the real board would be busy
void HALFN(hal_restart)();
uint32_t HALFN(hal_random)();
void HALFN(hal_present)(const uint16_t *screen);
void HALFN(hal_light)(int level);
void HALFN(hal_touch)(uint8_t *fourteen);
void HALFN(hal_imu)(float *xyz);
int HALFN(hal_pin)(int pin);
void HALFN(hal_task)(void (*fn)(void *), void *arg);
void HALFN(hal_serial_out)(const uint8_t *d, int n);
int HALFN(hal_serial_in)(int take);
int HALFN(hal_nvs_get)(const char *ns, const char *key, void *out, int cap);   // length, or -1
void HALFN(hal_nvs_set)(const char *ns, const char *key, const void *d, int n); // n below 0 removes
void HALFN(hal_flash_read)(uint32_t at, void *out, uint32_t n);
void HALFN(hal_flash_write)(uint32_t at, const void *d, uint32_t n);
void HALFN(hal_flash_erase)(uint32_t at, uint32_t n);
int HALFN(hal_boot_get)(int running);    // slot number, or -1 for the menu
void HALFN(hal_boot_set)(int slot);
int HALFN(hal_sd)(int op, const char *a, const char *b, void *d, int n);
int HALFN(hal_bulbs)(int op, int r, int g, int b);
void HALFN(hal_air_out)(const uint8_t *d, int n);  // ESP-NOW, heard by other decks the page is running
int HALFN(hal_air_in)(uint8_t *d, int cap);         // length, or 0
uint32_t HALFN(hal_chip_id)();
}

#define ARDUINO 10819
#define PROGMEM
#define PGM_P const char *
#define PSTR(s) (s)
#define F(s) (s)
#define pgm_read_byte(a) (*(const uint8_t *)(a))
#define pgm_read_word(a) (*(const uint16_t *)(a))
#define pgm_read_dword(a) (*(const uint32_t *)(a))
#define pgm_read_ptr(a) (*(void *const *)(a))
#define pgm_read_byte_near pgm_read_byte
#define pgm_read_word_near pgm_read_word
#define pgm_read_pointer(a) ((void *)*(a))
#define memcpy_P memcpy
#define strlen_P strlen
#define strcpy_P strcpy
#define IRAM_ATTR
#define DRAM_ATTR
#define RTC_DATA_ATTR
#define HIGH 1
#define LOW 0
#define INPUT 1
#define OUTPUT 3
#define INPUT_PULLUP 5
#define RISING 1
#define FALLING 2
#define CHANGE 3
#undef PI
#define PI 3.1415926535897932384626433832795
#define TWO_PI 6.283185307179586476925286766559
#define HALF_PI 1.5707963267948966192313216916398
#define DEG_TO_RAD 0.017453292519943295
#define RAD_TO_DEG 57.29577951308232
#define DEC 10
#define HEX 16
#define BIN 2
#define lowByte(w) ((uint8_t)((w)&0xff))
#define highByte(w) ((uint8_t)((w) >> 8))
#define bitRead(v, b) (((v) >> (b)) & 1)
#define constrain(v, lo, hi) ((v) < (lo) ? (lo) : ((v) > (hi) ? (hi) : (v)))
#define radians(d) ((d)*DEG_TO_RAD)
#define degrees(r) ((r)*RAD_TO_DEG)
#define sq(x) ((x) * (x))
typedef uint8_t byte;
typedef bool boolean;
typedef uint16_t word;
class __FlashStringHelper;
using std::abs;
template <class A, class B> inline typename std::common_type<A, B>::type min(const A a, const B b) { return b < a ? b : a; }
template <class A, class B> inline typename std::common_type<A, B>::type max(const A a, const B b) { return a < b ? b : a; }

inline uint32_t millis() { return (uint32_t)hal_now(); }
inline uint32_t micros() { return (uint32_t)(uint64_t)(hal_now() * 1000.0); }
inline void delay(uint32_t ms) { hal_delay(ms); }
inline void delayMicroseconds(uint32_t us) { hal_spend(us / 1000.0); }
inline void yield() { hal_delay(0); }
void pinMode(int, int);
void digitalWrite(int, int);
int digitalRead(int);
void analogWrite(int, int);
int analogRead(int);
void attachInterrupt(int, void (*)(), int);
void detachInterrupt(int);
inline uint32_t esp_random() { return hal_random(); }
long random(long hi);
long random(long lo, long hi);
void randomSeed(unsigned long s);
inline long map(long x, long a, long b, long c, long d) { return (x - a) * (d - c) / (b - a) + c; }

typedef int esp_err_t;
#define ESP_OK 0
#define ESP_FAIL -1

class String {
 public:
  std::string s;
  String() {}
  String(const char *c) : s(c ? c : "") {}
  String(const std::string &c) : s(c) {}
  explicit String(char c) : s(1, c) {}
  explicit String(int v) { char b[24]; snprintf(b, sizeof b, "%d", v); s = b; }
  explicit String(unsigned v) { char b[24]; snprintf(b, sizeof b, "%u", v); s = b; }
  explicit String(long v) { char b[24]; snprintf(b, sizeof b, "%ld", v); s = b; }
  explicit String(unsigned long v) { char b[24]; snprintf(b, sizeof b, "%lu", v); s = b; }
  explicit String(float v, int d = 2) { char b[40]; snprintf(b, sizeof b, "%.*f", d, (double)v); s = b; }
  explicit String(double v, int d = 2) { char b[40]; snprintf(b, sizeof b, "%.*f", d, v); s = b; }
  const char *c_str() const { return s.c_str(); }
  unsigned length() const { return s.size(); }
  char operator[](int i) const { return i >= 0 && i < (int)s.size() ? s[i] : 0; }
  char charAt(int i) const { return (*this)[i]; }
  String substring(int a) const { return a < (int)s.size() ? String(s.substr(a)) : String(); }
  String substring(int a, int b) const { if (a > b) std::swap(a, b); return a < (int)s.size() ? String(s.substr(a, b - a)) : String(); }
  static int at(size_t p) { return p == std::string::npos ? -1 : (int)p; }
  int indexOf(char c, int from = 0) const { return at(s.find(c, from)); }
  int indexOf(const String &c, int from = 0) const { return at(s.find(c.s, from)); }
  int lastIndexOf(char c) const { return at(s.rfind(c)); }
  int lastIndexOf(char c, int from) const { return at(s.rfind(c, from)); }
  bool startsWith(const String &c) const { return s.compare(0, c.s.size(), c.s) == 0; }
  bool endsWith(const String &c) const { return s.size() >= c.s.size() && s.compare(s.size() - c.s.size(), c.s.size(), c.s) == 0; }
  long toInt() const { return atol(s.c_str()); }
  float toFloat() const { return atof(s.c_str()); }
  void trim() { while (s.size() && isspace((unsigned char)s.back())) s.pop_back(); size_t i = 0; while (i < s.size() && isspace((unsigned char)s[i])) i++; s.erase(0, i); }
  void toUpperCase() { for (auto &c : s) c = toupper(c); }
  void toLowerCase() { for (auto &c : s) c = tolower(c); }
  String &operator+=(const String &o) { s += o.s; return *this; }
  String &operator+=(const char *o) { s += o; return *this; }
  String &operator+=(char c) { s += c; return *this; }
  bool operator==(const String &o) const { return s == o.s; }
  bool operator!=(const String &o) const { return s != o.s; }
  bool operator==(const char *o) const { return s == o; }
  bool operator!=(const char *o) const { return s != o; }
};
inline String operator+(const String &a, const String &b) { return String(a.s + b.s); }
inline String operator+(const String &a, const char *b) { return String(a.s + b); }
inline String operator+(const char *a, const String &b) { String r(a); r.s += b.s; return r; }
inline String operator+(const String &a, char b) { return String(a.s + b); }

#include "Print.h"

class HardwareSerial : public Print {
 public:
  void begin(unsigned long) {}
  void setTxTimeoutMs(int) {}
  void end() {}
  void flush() {}
  int available() { return hal_serial_in(0); }
  int read() { return hal_serial_in(1); }
  size_t write(uint8_t c) override { hal_serial_out(&c, 1); return 1; }
  size_t write(const uint8_t *d, size_t n) override { hal_serial_out(d, (int)n); return n; }
  operator bool() const { return true; }
};
extern HardwareSerial Serial;

struct EspClass {
  void restart() { hal_restart(); }
  uint32_t getFreeHeap() { return 300000; }
  uint32_t getMaxAllocHeap() { return 280000; }
  uint32_t getMinFreeHeap() { return 280000; }
  uint32_t getHeapSize() { return 400000; }
};
extern EspClass ESP;

// ---------- FreeRTOS, one tick is one millisecond ----------
typedef uint32_t TickType_t;
typedef int BaseType_t;
typedef unsigned UBaseType_t;
typedef void *TaskHandle_t;
struct HalSem { int count, top; };
typedef HalSem *SemaphoreHandle_t;
#define pdTRUE 1
#define pdFALSE 0
#define pdPASS 1
#define portMAX_DELAY 0xffffffffu
#define pdMS_TO_TICKS(m) ((TickType_t)(m))
#define portTICK_PERIOD_MS 1
inline void vTaskDelay(TickType_t t) { hal_delay(t); }
inline TickType_t xTaskGetTickCount() { return millis(); }
inline void vTaskDelayUntil(TickType_t *w, TickType_t t) { *w += t; double left = (double)*w - hal_now(); hal_delay(left > 0 ? left : 0); }
inline BaseType_t xTaskCreate(void (*fn)(void *), const char *, uint32_t, void *arg, UBaseType_t, TaskHandle_t *h) { hal_task(fn, arg); if (h) *h = (void *)1; return pdPASS; }
inline BaseType_t xTaskCreatePinnedToCore(void (*fn)(void *), const char *n, uint32_t s, void *arg, UBaseType_t p, TaskHandle_t *h, int) { return xTaskCreate(fn, n, s, arg, p, h); }
inline SemaphoreHandle_t xSemaphoreCreateMutex() { return new HalSem{ 1, 1 }; }
inline SemaphoreHandle_t xSemaphoreCreateBinary() { return new HalSem{ 0, 1 }; }
inline BaseType_t xSemaphoreGive(SemaphoreHandle_t s) { if (s->count < s->top) s->count++; return pdTRUE; }
inline BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t t) {
  double until = hal_now() + t;
  while (s->count <= 0) { if (hal_now() >= until) return pdFALSE; hal_delay(1); }
  s->count--;
  return pdTRUE;
}
