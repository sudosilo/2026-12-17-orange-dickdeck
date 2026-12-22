#pragma once
#include <stdint.h>
#define CLIP_ROOM 1100000
extern const uint8_t clipData[CLIP_ROOM];
// here so the sketch builder sees it before the functions that use it
struct Btn { int x, y, w, h; };
