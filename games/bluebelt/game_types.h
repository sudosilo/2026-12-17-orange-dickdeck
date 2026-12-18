// Blue Belt Micro shared types
#pragma once
#include <stdint.h>

struct Btn { int x, y, w, h; };
struct Gold { float x, y; bool got; };
struct Turret { float x, y, base, ph, ang; int see, cd; bool lit; };
struct Bullet { bool live; float x, y, vx, vy; int life; };
struct Part { bool live; float x, y, vx, vy; int life; uint16_t c; };
struct Ninja { float x, y, w, h, vx, vy, peak, run; bool ground; int wall, face, down, hold, coyote, buf; uint8_t downKind; };
struct Shoe { bool out, rest; float x, y, vx, vy, spin; };
