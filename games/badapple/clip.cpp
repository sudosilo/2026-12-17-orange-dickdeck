// GREEN PHONE EDIT
// The empty space the clip goes in. The site finds DDVIDEO0 in the finished player and writes the clip over it.
// It sits in its own file so the compiler never assumes what is in it.
#include <stdint.h>
#include "clip.h"
extern const uint8_t clipData[CLIP_ROOM] __attribute__((aligned(16))) = {
  'D', 'D', 'V', 'I', 'D', 'E', 'O', '0', CLIP_ROOM & 255, CLIP_ROOM >> 8 & 255, CLIP_ROOM >> 16 & 255, 0 };
