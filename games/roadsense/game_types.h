// Road Sense shared types
#pragma once
#include <stdint.h>

struct Btn { int x, y, w, h; };

// one history column per analysis window
struct HistCol { float rms; uint8_t cls; uint8_t hit; };
