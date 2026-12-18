// Ore Hauler Mini shared types, kept here so the Arduino builder sees them before its prototypes.
#pragma once
#include <stdint.h>

struct Pod { float x, y, vx, vy; bool live, towed; };
struct Rock { int x, y, w, h; };
struct Spark { float x, y, vx, vy; int16_t life; uint16_t c; };
struct Btn { int x, y, w, h; };
