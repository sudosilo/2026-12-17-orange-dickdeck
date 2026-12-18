// Lob Hill Mini shared types, kept here so the Arduino builder sees them before its prototypes.
#pragma once
#include <stdint.h>

#define NW 5   // weapon count

struct Tank { float x, y; int hp; float ang; int pow; uint8_t ammo[NW]; int wpn; bool npc; int fall; };
struct Shell { bool on; float x, y, vx, vy; uint8_t kind, who; bool digging; float dug, dx, dy; };
struct Blast { float x, y; uint8_t r, t; };
struct Part { bool on; float x, y, vx, vy; uint8_t life; uint16_t col; };
struct Btn { int x, y, w, h; };
