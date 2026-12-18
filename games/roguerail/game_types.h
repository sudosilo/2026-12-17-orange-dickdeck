// Rogue Rail Mini shared types
#pragma once
#include <stdint.h>

struct Btn { int x, y, w, h; };
struct Obs {
  bool on; uint8_t kind, shape, lane, fruit;
  float wx, wz, speed, rot, rotSpd, weaveT, hue;
  int hp, maxHp; uint8_t flash; bool block, super, warned, bossShot;
};
struct Bullet { bool on; float wx, wz; };
struct Part { float x, y, vx, vy, life, decay, size; uint16_t col; };
struct Pop { float x, y, life; char text[20]; uint16_t col; };
struct Pickup { bool on; float wx, wz; uint8_t lane; };
struct Zone { const char *name; uint32_t sky[3], floor[3], sun[2], grid, lane; float curve, hill, chaos; };
struct Boss { bool on, arriving, dead; int num, hp, maxHp, phase, lane; float wz, targetWz, wx, rot, shootT, drift, driftDir; };
struct Proj { float sx, sy, scale; };
