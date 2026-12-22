// The deck's saved settings and scores, kept by the page.
#pragma once
#include <Arduino.h>
class Preferences {
 public:
  bool begin(const char *n, bool = false) { strncpy(ns, n, 15); return true; }
  void end() {}
  size_t getBytesLength(const char *k) { int n = hal_nvs_get(ns, k, nullptr, 0); return n < 0 ? 0 : n; }
  size_t getBytes(const char *k, void *out, size_t cap) { int n = hal_nvs_get(ns, k, nullptr, 0); if (n < 0 || n > (int)cap) return 0; hal_nvs_get(ns, k, out, n); return n; }
  size_t putBytes(const char *k, const void *d, size_t n) { hal_nvs_set(ns, k, d, (int)n); return n; }
  bool isKey(const char *k) { return hal_nvs_get(ns, k, nullptr, 0) >= 0; }
  bool remove(const char *k) { hal_nvs_set(ns, k, nullptr, -1); return true; }
  bool dd_remove(const char *k) { return remove(k); }
#define HALPREF(N, T) \
  T get##N(const char *k, T v = 0) { T o; return getBytes(k, &o, sizeof o) == sizeof o ? o : v; } \
  size_t put##N(const char *k, T v) { return putBytes(k, &v, sizeof v); }
  HALPREF(UChar, uint8_t) HALPREF(Char, int8_t) HALPREF(UShort, uint16_t) HALPREF(Short, int16_t) HALPREF(UInt, uint32_t) HALPREF(Int, int32_t)
  HALPREF(ULong, uint32_t) HALPREF(Long, int32_t) HALPREF(Float, float) HALPREF(Bool, bool)
#undef HALPREF
  String getString(const char *k, const String &v = "") { int n = hal_nvs_get(ns, k, nullptr, 0); if (n < 0) return v; std::string s(n, 0); if (n) hal_nvs_get(ns, k, &s[0], n); return String(s); }
  size_t putString(const char *k, const String &v) { return putBytes(k, v.c_str(), v.length()); }
 private:
  char ns[16] = { 0 };
};
