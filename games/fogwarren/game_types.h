// FogWarren Mini shared types
#pragma once
#include <stdint.h>

struct Btn { int x, y, w, h; };
struct Pal { const char *name; uint32_t wall, floor, fog, fogDot, trail; };
struct Particle { float x, y, vx, vy, life; uint16_t col; };
