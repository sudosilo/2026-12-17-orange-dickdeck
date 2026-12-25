// Termbeat shared types
// ORANGE PHONE EDIT
#pragma once
#include <stdint.h>

struct Btn { int16_t x, y, w, h; const char *label; };
struct Pkt { uint8_t len; uint32_t at; uint8_t d[32]; };
struct Peer { uint32_t id, seen; uint8_t skin, pinned; };

// every packet starts with TB1 and a type, and carries the sender's id
#define PK_BEAT 1
#define PK_HELLO 2
#define MAX_PEERS 40

struct __attribute__((packed)) BeatPkt {
  char tag[3]; uint8_t type; uint32_t id;
  uint16_t epoch;    // goes up each time a different deck starts leading
  uint16_t no;       // number of the last beat
  uint16_t ago;      // milliseconds since that beat
  uint16_t period;   // milliseconds between beats, 0 when the beats come live from a song
  uint8_t power;     // 0 to 9
  uint8_t live;
};
struct __attribute__((packed)) HelloPkt { char tag[3]; uint8_t type; uint32_t id; uint8_t skin, pinned; };

// a screen style: its name, its prompt, and its colors
struct Skin { const char *name, *prompt; uint32_t paper, bar, ink, soft, prompt_, beat; };
// a command and what it answers. @ turns into a random digit
struct Say { uint16_t skins; const char *cmd, *out; };
