// Arduboy Sprites drawing for the Dick Deck port. Same image format as the Arduboy:
// two header bytes (width, height), then frames of 8 pixel tall pages, one byte per column.
// External masks have no header. Pixels land in the 128 by 64 game screen in Arduboy2.h.
#pragma once
#include "Arduboy2.h"

class Sprites {
 public:
  static void drawOverwrite(int16_t x, int16_t y, const uint8_t *bmp, uint8_t frame) { draw(x, y, bmp, frame, nullptr, 0, 0); }
  static void drawErase(int16_t x, int16_t y, const uint8_t *bmp, uint8_t frame) { draw(x, y, bmp, frame, nullptr, 0, 1); }
  static void drawSelfMasked(int16_t x, int16_t y, const uint8_t *bmp, uint8_t frame) { draw(x, y, bmp, frame, nullptr, 0, 2); }
  static void drawExternalMask(int16_t x, int16_t y, const uint8_t *bmp, const uint8_t *mask, uint8_t frame, uint8_t maskFrame) { draw(x, y, bmp, frame, mask, maskFrame, 3); }
  static void drawPlusMask(int16_t x, int16_t y, const uint8_t *bmp, uint8_t frame) { draw(x, y, bmp, frame, nullptr, 0, 4); }

 private:
  static void draw(int16_t x, int16_t y, const uint8_t *bmp, uint8_t frame, const uint8_t *mask, uint8_t maskFrame, uint8_t mode) {
    if (!bmp) return;
    int w = bmp[0], h = bmp[1];
    int pages = (h + 7) / 8;
    int frameBytes = w * pages;
    const uint8_t *data = bmp + 2 + (mode == 4 ? frameBytes * 2 : frameBytes) * frame;
    const uint8_t *m = mask ? mask + frameBytes * maskFrame : nullptr;
    for (int p = 0; p < pages; p++) {
      for (int c = 0; c < w; c++) {
        int px = x + c;
        if (px < 0 || px >= WIDTH) continue;
        uint8_t b, mb;
        if (mode == 4) { b = data[(p * w + c) * 2]; mb = data[(p * w + c) * 2 + 1]; }
        else { b = data[p * w + c]; mb = m ? m[p * w + c] : 0xFF; }
        for (int r = 0; r < 8; r++) {
          int py = y + p * 8 + r;
          if (py < 0 || py >= HEIGHT) continue;
          bool on = (b >> r) & 1;
          uint8_t &dst = arduboyScreen[py][px];
          switch (mode) {
            case 0: dst = on; break;
            case 1: if (on) dst = 0; break;
            case 2: if (on) dst = 1; break;
            default: if ((mb >> r) & 1) dst = on; break;
          }
        }
      }
    }
  }
};
