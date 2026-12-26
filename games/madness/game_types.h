// Madness Mini shared types
#pragma once
#include <stdint.h>

struct Order { bool live; uint8_t needs[5]; uint8_t nNeeds; uint8_t got; float patience, maxPatience; uint16_t tag; uint8_t nameIdx; uint8_t skin, flavor; };
// PURPLE EDIT: steam, smoke and sparks
struct Puff { float x, y, vx, vy; int16_t life, full; uint8_t kind; };
struct Grill { uint8_t status; uint8_t food; int8_t order; float t; float shake; };
struct Floater { float x, y; int16_t life; uint16_t c; char t[16]; };
struct Btn { int x, y, w, h; };
