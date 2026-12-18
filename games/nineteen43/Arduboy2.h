// Arduboy2 stand-in for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47), held sideways.
// The game draws into a 128 by 64 one bit screen exactly as on an Arduboy. display() blows it
// up two times onto the deck's screen and the touch screen stands in for the Arduboy buttons.
// The deck side lives in deck_arduboy.cpp.
#pragma once
#include <Arduino.h>
#include <Print.h>

// on the deck every pointer table sits in normal memory, and pointers are 32 bits wide
#undef pgm_read_word_near
#define pgm_read_word_near(a) (*(a))

#define WIDTH 128
#define HEIGHT 64
#define BLACK 0
#define WHITE 1
#define INVERT 2

#define LEFT_BUTTON  (1 << 5)
#define RIGHT_BUTTON (1 << 6)
#define UP_BUTTON    (1 << 7)
#define DOWN_BUTTON  (1 << 4)
#define A_BUTTON     (1 << 3)
#define B_BUTTON     (1 << 2)

struct Rect { int16_t x, y; uint8_t width, height; };
struct Point { int16_t x, y; };

extern uint8_t arduboyScreen[HEIGHT][WIDTH];

// adds a finished game's score to the deck's saved top five
void deckAddScore(uint32_t s);

class Arduboy2Audio {
 public:
  static void begin() {}
  static void on() { on_ = true; }
  static void off() { on_ = false; }
  static void toggle() { on_ = !on_; }
  static void saveOnOff() {}
  static bool enabled() { return on_; }
 private:
  static bool on_;
};

class Arduboy2 : public Print {
 public:
  Arduboy2Audio audio;

  void boot();
  void begin() { boot(); }
  void flashlight() {}
  void systemButtons() {}
  void clear() { fillScreen(BLACK); }
  void fillScreen(uint8_t c) { memset(arduboyScreen, c == WHITE ? 1 : 0, sizeof(arduboyScreen)); }
  void display();
  void display(bool clearAfter) { display(); if (clearAfter) clear(); }

  void setFrameRate(uint8_t r) { frameMs = r ? 1000 / r : 16; }
  bool nextFrame();
  bool everyXFrames(uint8_t n) { return n && frameCount % n == 0; }
  void initRandomSeed() { randomSeed(esp_random()); }

  void pollButtons();
  bool pressed(uint8_t b);
  bool notPressed(uint8_t b) { return !pressed(b); }
  bool justPressed(uint8_t b) { return !(prevButtons & b) && (curButtons & b); }
  bool justReleased(uint8_t b) { return (prevButtons & b) && !(curButtons & b); }
  uint8_t buttonsState() { return curButtons; }

  void drawPixel(int16_t x, int16_t y, uint8_t c = WHITE) {
    if (x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT) return;
    uint8_t &d = arduboyScreen[y][x];
    d = (c == INVERT) ? !d : (c == WHITE);
  }
  uint8_t getPixel(int16_t x, int16_t y) { return (x < 0 || y < 0 || x >= WIDTH || y >= HEIGHT) ? 0 : arduboyScreen[y][x]; }
  void drawFastHLine(int16_t x, int16_t y, int16_t w, uint8_t c = WHITE) { for (int i = 0; i < w; i++) drawPixel(x + i, y, c); }
  void drawFastVLine(int16_t x, int16_t y, int16_t h, uint8_t c = WHITE) { for (int i = 0; i < h; i++) drawPixel(x, y + i, c); }
  void fillRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c = WHITE) {
    int x0 = max<int>(x, 0), y0 = max<int>(y, 0), x1 = min<int>(x + w, WIDTH), y1 = min<int>(y + h, HEIGHT);
    for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) drawPixel(xx, yy, c);
  }
  void drawRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t c = WHITE) {
    drawFastHLine(x, y, w, c); drawFastHLine(x, y + h - 1, w, c);
    drawFastVLine(x, y, h, c); drawFastVLine(x + w - 1, y, h, c);
  }
  void drawLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t c = WHITE) {
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1, err = dx + dy;
    for (;;) {
      drawPixel(x0, y0, c);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }

  void setCursor(int16_t x, int16_t y) { curX = x; curY = y; }
  void setTextColor(uint8_t c) { textColor = c; }
  void setTextBackground(uint8_t c) { textBg = c; }
  void setTextSize(uint8_t s) { textSize = s ? s : 1; }
  void setTextWrap(bool w) { wrap = w; }
  size_t write(uint8_t ch) override;
  using Print::write;

  static bool collide(Point p, Rect r) {
    return p.x >= r.x && p.x < r.x + r.width && p.y >= r.y && p.y < r.y + r.height;
  }
  static bool collide(Rect a, Rect b) {
    return !(b.x >= a.x + a.width || b.x + b.width <= a.x || b.y >= a.y + a.height || b.y + b.height <= a.y);
  }

  uint16_t frameCount = 0;

 private:
  void drawChar(int16_t x, int16_t y, uint8_t ch);
  uint32_t frameMs = 16, lastFrame = 0;
  uint8_t curButtons = 0, prevButtons = 0;
  int16_t curX = 0, curY = 0;
  uint8_t textColor = WHITE, textBg = BLACK, textSize = 1;
  bool wrap = false;
};
