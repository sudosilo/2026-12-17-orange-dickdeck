// Fart Man Mini shared types
#pragma once
#include <stdint.h>

struct Mover { float x, y; int cx, cy, tx, ty; int8_t dx, dy; bool alive; uint8_t bombsOut, maxBombs, range; float speed; uint16_t color; int think; };
struct Bomb { bool live; int x, y; float timer; uint8_t range; int8_t owner; };
struct Gas { bool live; int x, y; float t; };
struct Btn { int x, y, w, h; };
