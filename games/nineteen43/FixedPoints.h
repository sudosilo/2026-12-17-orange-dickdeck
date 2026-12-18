// Small signed fixed point numbers for the Dick Deck port of Nineteen43.
// Covers the parts of the FixedPoints library the game uses: SQ7x8 and SQ15x16,
// math between values of the same kind, getInteger (rounds toward minus infinity),
// abs and randomSFixed. Values are kept in a 32 bit integer scaled by 2 to the F.
#pragma once
#include <Arduino.h>
#include <stdint.h>

template <unsigned I, unsigned F>
class SFixed {
 public:
  typedef typename std::conditional<(I <= 7), int8_t, int16_t>::type IntegerType;
  static const int32_t Scale = (int32_t)1 << F;
  int32_t value;

  struct RawTag {};
  constexpr SFixed(int32_t raw, RawTag) : value(raw) {}

  constexpr SFixed() : value(0) {}
  constexpr SFixed(int v) : value((int32_t)v * Scale) {}
  constexpr SFixed(unsigned int v) : value((int32_t)v * Scale) {}
  constexpr SFixed(long v) : value((int32_t)v * Scale) {}
  constexpr SFixed(unsigned long v) : value((int32_t)v * Scale) {}
  constexpr SFixed(double v) : value((int32_t)(v * Scale)) {}
  constexpr SFixed(float v) : value((int32_t)(v * Scale)) {}
  template <unsigned I2, unsigned F2>
  constexpr explicit SFixed(const SFixed<I2, F2> &o)
    : value(F2 >= F ? (o.value >> (F2 - F)) : (o.value << (F - F2))) {}

  static constexpr SFixed fromRaw(int32_t r) { return SFixed(r, RawTag()); }

  constexpr IntegerType getInteger() const { return (IntegerType)(value >> F); }
  constexpr int32_t getInternal() const { return value; }
  explicit operator float() const { return (float)value / Scale; }
  explicit operator double() const { return (double)value / Scale; }
  explicit operator int() const { return value >> F; }

  SFixed &operator+=(const SFixed &o) { value += o.value; return *this; }
  SFixed &operator-=(const SFixed &o) { value -= o.value; return *this; }
  SFixed &operator*=(const SFixed &o) { value = (int32_t)(((int64_t)value * o.value) >> F); return *this; }
  SFixed &operator/=(const SFixed &o) { value = (int32_t)(((int64_t)value << F) / o.value); return *this; }
  SFixed &operator++() { value += Scale; return *this; }
  SFixed &operator--() { value -= Scale; return *this; }
  SFixed operator++(int) { SFixed t = *this; value += Scale; return t; }
  SFixed operator--(int) { SFixed t = *this; value -= Scale; return t; }
  SFixed operator-() const { return fromRaw(-value); }
  SFixed operator+() const { return *this; }

  friend SFixed operator+(SFixed a, const SFixed &b) { a += b; return a; }
  friend SFixed operator-(SFixed a, const SFixed &b) { a -= b; return a; }
  friend SFixed operator*(SFixed a, const SFixed &b) { a *= b; return a; }
  friend SFixed operator/(SFixed a, const SFixed &b) { a /= b; return a; }
  friend bool operator==(const SFixed &a, const SFixed &b) { return a.value == b.value; }
  friend bool operator!=(const SFixed &a, const SFixed &b) { return a.value != b.value; }
  friend bool operator<(const SFixed &a, const SFixed &b) { return a.value < b.value; }
  friend bool operator>(const SFixed &a, const SFixed &b) { return a.value > b.value; }
  friend bool operator<=(const SFixed &a, const SFixed &b) { return a.value <= b.value; }
  friend bool operator>=(const SFixed &a, const SFixed &b) { return a.value >= b.value; }
  friend SFixed abs(const SFixed &a) { return a.value < 0 ? fromRaw(-a.value) : a; }
};

typedef SFixed<7, 8> SQ7x8;
typedef SFixed<15, 16> SQ15x16;

template <unsigned I, unsigned F>
SFixed<I, F> randomSFixed(const SFixed<I, F> lower, const SFixed<I, F> upper) {
  if (upper.value <= lower.value) return lower;
  return SFixed<I, F>::fromRaw((int32_t)random((long)lower.value, (long)upper.value));
}
