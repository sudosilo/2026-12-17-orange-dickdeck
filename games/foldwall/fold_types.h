// Fold Wall shared types
// ORANGE PHONE EDIT
#pragma once
#include <stdint.h>

struct Btn { int16_t x, y, w, h; const char *label; };
struct Peer { uint32_t id; uint32_t seen; uint8_t touch; };
struct Pkt { uint8_t len; uint8_t d[196]; };

// every packet starts with FW1 and a type, and carries the sender's id
#define PK_STATE 1
#define PK_HELLO 2
#define PK_LAYOUT 3
#define MAX_CELLS 36

struct __attribute__((packed)) StatePkt {
  char tag[3]; uint8_t type; uint32_t id;
  uint16_t epoch, seq, rev;
  uint8_t pattern, spare;
  uint32_t place;   // the screen being placed right now, 0 for none
  float fold;
  float m[9];       // turns, stretches and sizes the paper
};
struct __attribute__((packed)) HelloPkt { char tag[3]; uint8_t type; uint32_t id; uint16_t rev; uint8_t touch; };
struct __attribute__((packed)) LayoutPkt {
  char tag[3]; uint8_t type; uint32_t id;
  uint16_t rev;
  uint8_t cols, rows, gapX, gapY, n;
  uint32_t at[MAX_CELLS];   // screen id in the low 24 bits, spot number in the top 8
};
