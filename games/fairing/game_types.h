// FAIRING Mini shared types, kept here so the Arduino builder sees them before its prototypes.
#pragma once
#include <stdint.h>

struct Seg { float curve; float y; };
struct Rider { float z; float x; float speed; uint16_t color; bool passed; };
struct Proj { float sx, sy, sw, scale; };
struct Btn { int x, y, w, h; };
