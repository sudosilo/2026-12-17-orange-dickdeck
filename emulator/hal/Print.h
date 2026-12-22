#pragma once
#include <Arduino.h>
#include <stdarg.h>
class Print {
 public:
  virtual ~Print() {}
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t *d, size_t n) { size_t k = 0; while (n--) k += write(*d++); return k; }
  size_t write(const char *s) { return s ? write((const uint8_t *)s, strlen(s)) : 0; }
  size_t print(const char *s) { return write(s); }
  size_t print(const __FlashStringHelper *s) { return write((const char *)s); }
  size_t print(const String &s) { return write(s.c_str()); }
  size_t print(char c) { return write((uint8_t)c); }
  size_t num(long long v, int base) { char b[70]; if (base == 16) snprintf(b, sizeof b, "%llX", v); else snprintf(b, sizeof b, "%lld", v); return write(b); }
  size_t print(unsigned char v, int base = 10) { return num(v, base); }
  size_t print(int v, int base = 10) { return num(v, base); }
  size_t print(unsigned v, int base = 10) { return num(v, base); }
  size_t print(long v, int base = 10) { return num(v, base); }
  size_t print(unsigned long v, int base = 10) { return num(v, base); }
  size_t print(double v, int d = 2) { char b[40]; snprintf(b, sizeof b, "%.*f", d, v); return write(b); }
  size_t println() { return write("\r\n"); }
  template <class T> size_t println(const T &v) { size_t n = print(v); return n + println(); }
  size_t println(const char *v) { size_t n = print(v); return n + println(); }
  size_t printf(const char *f, ...) { char b[512]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return write(b); }
};
