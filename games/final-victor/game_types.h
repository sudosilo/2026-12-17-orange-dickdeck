// Final Victor shared types, kept here so the Arduino builder sees them before its prototypes.
#pragma once
#include <stdint.h>

struct Ent { float x, y, vx, vy; int8_t ti; int8_t s; bool danger, alive, passed, boss; uint16_t c; };
struct Part { float x, y, vx, vy; int16_t life; int8_t s; uint16_t c; };
struct Pop { float x, y; int16_t life; uint16_t c; char t[20]; };
struct Dot { float x, y, vx, vy; };
struct Shield { float x, y, vy; bool alive; };
struct Boss { float x, y; int hp, t, flash; uint8_t mode; bool active; };
enum { B_ENTER, B_HOVER, B_WARN, B_CHARGE, B_BACK, B_LEAVE, B_DEAD };
struct Btn { int x, y, w, h; };
