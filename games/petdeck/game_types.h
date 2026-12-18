// Pet Deck shared types
#pragma once
#include <stdint.h>

struct Btn { int x, y, w, h; };
struct Form { int rx, ry; uint32_t f; bool sq; };
struct PetSave {
  uint32_t magic;
  uint32_t seed;
  uint8_t hatched, species, color, lights;
  float hunger, happy, clean, energy;
  uint32_t care, aliveSec, poopIn;
  uint8_t poops;
};
