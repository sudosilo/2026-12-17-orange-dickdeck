// The real GFX Library for Arduino draws everything. Only the screen on the far end is pretend.
#pragma once
#include "Arduino_DataBus.h"
#include "Arduino_GFX.h"
#include "canvas/Arduino_Canvas.h"
class HalBus : public Arduino_DataBus {
 public:
  bool begin(int32_t = 0, int8_t = 0) override { return true; }
  void beginWrite() override {}
  void endWrite() override {}
  void writeCommand(uint8_t) override {}
  void writeCommand16(uint16_t) override {}
  void writeCommandBytes(uint8_t *, uint32_t) override {}
  void write(uint8_t) override {}
  void write16(uint16_t) override {}
  void writeRepeat(uint16_t, uint32_t) override {}
  void writeBytes(uint8_t *, uint32_t) override {}
  void writePixels(uint16_t *, uint32_t) override {}
  void batchOperation(const uint8_t *, size_t) override { hal_spend(130); }
};
class Arduino_ESP32SPI : public HalBus { public: template <class... A> Arduino_ESP32SPI(A...) {} };
class Arduino_HWSPI : public HalBus { public: template <class... A> Arduino_HWSPI(A...) {} };
class Arduino_ST7789 : public Arduino_GFX {
 public:
  template <class... A> Arduino_ST7789(Arduino_DataBus *, int, uint8_t, bool, int w, int h, A...) : Arduino_GFX(w, h) {}
  bool begin(int32_t = 0) override { return true; }
  void writePixelPreclipped(int16_t x, int16_t y, uint16_t c) override;
  void draw16bitRGBBitmap(int16_t x, int16_t y, uint16_t *d, int16_t w, int16_t h) override;
};
