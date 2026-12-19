// Apartment Complex Micro shared types, kept here so the Arduino builder sees them before its prototypes.
#pragma once
#include <stdint.h>

struct Btn { int x, y, w, h; };
struct RectM { float u0, v0, u1, v1; };
struct BldType { const char *name; uint8_t floors, minLots, oldUnits; uint16_t unlock; float cost, rent, cov, time; };
struct ParkType { const char *name; uint16_t unlock; float cost, bonus; uint8_t maxLv; };
struct Plan { int units, stalls, need, levels; float cost, fit; };
// one parcel: w lots wide and one or two rows deep, stored at its first lot
struct Parcel { uint8_t w, rows, bt, pk, st, rl; bool own, touched, sure; float occ, pr, inv; int16_t units, stalls, lv; float fit; int16_t home, inb; };
struct Frame { int x0, y0, f, W; };
struct Span { uint8_t head, w, rows; };
struct Car { uint8_t st, k; uint16_t col; int16_t lane, next, tLane, par; float s, v, t, ts, len, sx; uint8_t tNode; };
struct SaveHead { uint32_t magic, seed; double cash, debt; float day; uint16_t peak; uint8_t goal, built, n, pad[3]; };
struct SavePar { uint8_t head, a, b, occ; uint16_t inv; };
