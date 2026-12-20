// GREEN PHONE EDIT: Easy Mellow pads, touch and drawing. No hardware in here, so it can be tested off the deck.
#pragma once
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#define MELLOW_NONE -1
#define MELLOW_MENU -2
#define M565(r, g, b) (uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))

struct Mellow {
  bool hasMenu = false, title = true, down = false, swiped = false, linked = false;
  int page = 0, x0 = 0, y0 = 0, lastX = 0, lastY = 0, hit = -1;
  uint32_t lastHeard = 0, hitAt = 0;
  uint8_t st[16] = { 0 };

  static const int PW = 82, PH = 136;
  static int padX(int i) { return (i & 1) ? 88 : 2; }
  static int padY(int i) { return (i & 2) ? 164 : 2; }
  static int padAt(int x, int y) {
    for (int i = 0; i < 4; i++) if (x >= padX(i) - 2 && x < padX(i) + PW + 2 && y >= padY(i) - 2 && y < padY(i) + PH) return i;
    return -1;
  }

  // one line from the phone
  void heard(const char *s, uint32_t now) {
    if (strncmp(s, "EM1 S ", 6) != 0 || strlen(s) < 22) return;
    for (int i = 6; i < 22; i++) if (s[i] < '0' || s[i] > '3') return;
    for (int i = 0; i < 16; i++) st[i] = s[6 + i] - '0';
    lastHeard = now; linked = true;
  }

  // returns a pad number from 0 to 15, MELLOW_MENU, or MELLOW_NONE
  int touch(bool d, int x, int y, uint32_t now) {
    int out = MELLOW_NONE;
    if (d) {
      if (!down) { x0 = x; y0 = y; swiped = false; }
      lastX = x; lastY = y;
      if (!title && !swiped && abs(x - x0) > 40 && abs(x - x0) > abs(y - y0)) { page = (page + (x < x0 ? 1 : 3)) & 3; swiped = true; }
    } else if (down && !swiped) {
      if (title) { if (hasMenu && y0 > 270) out = MELLOW_MENU; else title = false; }
      else {
        int p = padAt(x0, y0);
        if (p >= 0 && abs(lastX - x0) < 25 && abs(lastY - y0) < 25) { out = page * 4 + p; hit = p; hitAt = now; }
        else if (p < 0 && y0 > 136 && y0 < 164) page = (page + 1) & 3;
      }
    }
    down = d;
    return out;
  }

  template <class G> static void text(G *g, int cx, int y, int size, uint16_t c, const char *s) {
    g->setTextSize(size); g->setTextColor(c); g->setCursor(cx - (int)strlen(s) * 3 * size, y); g->print(s);
  }

  template <class G> void draw(G *g, uint32_t now) {
    static const uint16_t FULL[4] = { M565(255, 122, 92), M565(255, 190, 40), M565(40, 176, 160), M565(150, 112, 220) };
    static const uint16_t PALE[4] = { M565(255, 214, 202), M565(255, 236, 184), M565(190, 232, 226), M565(224, 212, 246) };
    static const char *const PART[4] = { "DRUMS", "BASS", "HOOK", "WEIRD" };
    static const char *const PAGE[4] = { "INTRO", "VERSE", "CHORUS", "BREAKDOWN" };
    const uint16_t BG = M565(255, 250, 238), INK = M565(44, 34, 60), SOFT = M565(120, 108, 130);
    if (linked && now - lastHeard > 2500) { linked = false; memset(st, 0, sizeof st); }
    g->fillScreen(BG);
    if (title) {
      for (int i = 0; i < 4; i++) g->fillRoundRect(i & 1 ? 89 : 31, i & 2 ? 96 : 38, 52, 52, 14, ((now / 450) & 3) == (uint32_t)(i == 2 ? 3 : i == 3 ? 2 : i) ? FULL[i] : PALE[i]);
      text(g, 86, 172, 3, INK, "EASY"); text(g, 86, 200, 3, INK, "MELLOW");
      text(g, 86, 240, 1, SOFT, linked ? "PHONE IS READY" : "PLUG INTO THE PHONE APP");
      text(g, 86, 254, 1, SOFT, "TAP TO PLAY");
      if (hasMenu) { g->drawRoundRect(51, 280, 70, 28, 8, INK); text(g, 86, 290, 1, INK, "MENU"); }
      return;
    }
    for (int i = 0; i < 4; i++) {
      uint8_t s = st[page * 4 + i]; int x = padX(i), y = padY(i);
      bool flash = hit == i && now - hitAt < 120;
      bool lit = s == 2 || ((s == 1 || s == 3) && (now / 170) % 2) || flash;
      g->fillRoundRect(x, y, PW, PH, 18, lit ? FULL[i] : PALE[i]);
      if (s) { g->drawRoundRect(x, y, PW, PH, 18, INK); g->drawRoundRect(x + 1, y + 1, PW - 2, PH - 2, 17, INK); }
      text(g, x + PW / 2, y + PH / 2 - 8, 2, INK, PART[i]);
      const char *w = s == 1 ? "NEXT BAR" : s == 2 ? "PLAYING" : s == 3 ? "STOPPING" : "";
      text(g, x + PW / 2, y + PH / 2 + 14, 1, INK, w);
    }
    text(g, 86, 147, 1, INK, linked ? PAGE[page] : "PLUG INTO THE PHONE APP");
    for (int i = 0; i < 4; i++) {
      int on = 0; for (int k = 0; k < 4; k++) if (st[i * 4 + k] >= 2) on = 1;
      int cx = 56 + i * 20;
      if (i == page) g->fillCircle(cx, 310, 5, INK); else if (on) g->fillCircle(cx, 310, 4, FULL[0]); else g->drawCircle(cx, 310, 4, SOFT);
    }
  }
};
