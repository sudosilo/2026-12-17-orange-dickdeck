// The I2C wires, with the deck's touch chip at 0x63 and its motion sensor at 0x6B on the other end.
#pragma once
#include <Arduino.h>
class TwoWire {
 public:
  void begin(int = 0, int = 0) {}
  void end() {}
  void setClock(uint32_t) {}
  void beginTransmission(int a) { addr = a; sent = 0; }
  size_t write(uint8_t v);
  int endTransmission(bool = true);
  size_t requestFrom(uint16_t a, size_t n, bool = true);
  int available() { return have - at; }
  int read() { return at < have ? rx[at++] : -1; }
 private:
  int addr = 0, sent = 0, have = 0, at = 0;
  uint8_t reg = 0, rx[64];
};
extern TwoWire Wire;
