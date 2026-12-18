// Finger Lifting Champion Mini shared types
#pragma once
#include <stdint.h>

struct Btn { int x, y, w, h; };
struct Finger { float mp, stam, injury; uint32_t splint; };
struct LiftSave {
  uint32_t magic;
  Finger f[5];
  float tokens;
  uint8_t lvl, weights, strings, sel, selW, lifted25;
  uint32_t fullReps;
};
