// Brick Breaker shared types
#pragma once
#include <stdint.h>

struct Ball { bool on; float x, y, vx, vy; };
struct Drop { bool on; float x, y; uint8_t kind; };
struct Part { bool on; float x, y, vx, vy; uint8_t life; uint16_t col; };
struct Btn { int x, y, w, h; };
