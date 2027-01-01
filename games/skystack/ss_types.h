// Sky Stack shared types
// SKY STACK EDIT
#pragma once
#include <stdint.h>

// every packet starts with SS1 and a type, and carries the sender's id, its clock and its floor
#define PK_CLOCK 1
#define MAX_PEERS 24
struct __attribute__((packed)) ClockPkt { char tag[3]; uint8_t type; uint32_t id; uint32_t ms; uint8_t floor, pinned; };
struct Pkt { uint8_t len; uint32_t at; uint8_t d[24]; };
struct Peer { uint32_t id, seen; uint8_t floor, pinned; };
struct Cloud { float x0, s; int y; };
struct WinNow { float o, a, t; uint8_t act, shirt; bool acting; };
struct Btn { int16_t x, y, w, h; const char *label; };
