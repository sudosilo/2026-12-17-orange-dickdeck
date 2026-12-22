// GREEN PHONE EDIT
// One bit video for the Dick Deck. web/deck-video.js packs it, this unpacks it one frame at a time.
// Each pixel is guessed from its neighbors and from the frame before, and only the surprises cost space.
// Clip layout: "DDVIDEO1", then little endian u32 stream bytes, u16 width, u16 height, u16 frames, u16 frames per second times 100, u32 spare, then the stream.
#pragma once
#pragma GCC optimize ("O2")   // speed over size, this runs for every pixel
#include <stdint.h>
#include <string.h>

#define DV_MAXW 320
#define DV_MAXH 172
#define DV_HEAD 24

struct DeckVideo {
  const uint8_t *src = nullptr, *at = nullptr, *end = nullptr;
  int w = 0, h = 0, frames = 0, fps100 = 0, frame = 0;
  uint32_t range = 0, code = 0;
  uint16_t pix[2048], same[3];
  // two frames, one byte a pixel, with a blank edge all around
  uint8_t bufA[(DV_MAXW + 4) * (DV_MAXH + 3)], bufB[(DV_MAXW + 4) * (DV_MAXH + 3)];
  uint8_t *cur = bufA, *old = bufB;
  uint8_t rowNew[DV_MAXH];

  bool open(const uint8_t *p, uint32_t cap) {
    src = nullptr;
    if (memcmp(p, "DDVIDEO1", 8) != 0) return false;
    uint32_t len = p[8] | p[9] << 8 | p[10] << 16 | (uint32_t)p[11] << 24;
    w = p[12] | p[13] << 8;
    h = p[14] | p[15] << 8;
    frames = p[16] | p[17] << 8;
    fps100 = p[18] | p[19] << 8;
    if (len < 5 || len > cap - DV_HEAD || w < 8 || w > DV_MAXW || h < 8 || h > DV_MAXH || !frames || !fps100) return false;
    src = p;
    end = p + DV_HEAD + len;
    restart();
    return true;
  }
  void restart() {
    at = src + DV_HEAD;
    frame = 0;
    memset(bufA, 0, sizeof(bufA));
    memset(bufB, 0, sizeof(bufB));
    cur = bufA;
    old = bufB;
    for (auto &x : pix) x = 32768;
    for (auto &x : same) x = 32768;
    range = 0xFFFFFFFFu;
    code = 0;
    at++;
    for (int i = 0; i < 4; i++) code = code << 8 | (at < end ? *at++ : 0);
  }
  inline int unbit(uint16_t &p) {
    uint32_t bound = (range >> 16) * p;
    int b;
    if (code < bound) { range = bound; p += (65536 - p) >> 5; b = 0; }
    else { code -= bound; range -= bound; p -= p >> 5; b = 1; }
    while (range < 0x1000000u) { range <<= 8; code = code << 8 | (at < end ? *at++ : 0); }
    return b;
  }
  const uint8_t *row(int y) const { return cur + (y + 2) * (w + 4) + 2; }
  // unpacks the next frame, false when the clip is over
  bool next() {
    if (!src || frame >= frames) return false;
    uint8_t *t = cur; cur = old; old = t;
    const int S = w + 4;
    int before = 0;
    for (int y = 0; y < h; y++) {
      uint8_t *c = cur + (y + 2) * S + 2;
      const uint8_t *o = old + (y + 2) * S + 2;
      int changed = unbit(same[y ? 1 + before : 0]);
      before = changed;
      rowNew[y] = changed;
      if (!changed) { memcpy(c, o, w); continue; }
      for (int x = 0; x < w; x++) {
        const uint8_t *n = c + x, *q = o + x;
        int k = n[-1] | n[-2] << 1 | n[-S - 1] << 2 | n[-S] << 3 | n[-S + 1] << 4 | n[-2 * S] << 5
              | q[0] << 6 | q[1] << 7 | q[-1] << 8 | q[S] << 9 | q[-S] << 10;
        c[x] = unbit(pix[k]);
      }
    }
    frame++;
    return true;
  }
};
