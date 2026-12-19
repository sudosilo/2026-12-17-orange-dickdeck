// Dick Deck paid games. Copy this file into a game's folder to sell that game.
// In the game: #define DECK_PRODUCT "<the game's Gumroad product id>" above #include "deck_paid.h",
// then call deckPaidMark() once in setup() so the tag stays in the build.
// The menu looks for the tag before it starts a game, and a tagged game only starts on a deck that
// holds a good license for that product, saved by Key Ring.
#pragma once
#ifdef DECK_PRODUCT
extern "C" { __attribute__((used)) const char dd_paid_tag[] = "DD" "PAID1:" DECK_PRODUCT "#"; }
inline void deckPaidMark() { volatile char c = dd_paid_tag[0]; (void)c; }
#else
inline void deckPaidMark() {}
#endif
