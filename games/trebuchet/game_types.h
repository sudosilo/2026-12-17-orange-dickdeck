// Trebuchet Mini shared types, kept here so the Arduino builder sees them before its prototypes.
#pragma once
#include <stdint.h>

struct Stone { bool on; float x, y, vx, vy; };
struct Flag { bool up; int col; int startH; };
struct Part { bool on; float x, y, vx, vy; uint8_t life; uint16_t col; };
struct Btn { int x, y, w, h; };
