// Silent stand-in for ArduboyTones on the Dick Deck, which has no speaker.
// It keeps the timing: playing() stays true for as long as the tune would play,
// because the game waits on it before some sounds and screens.
#pragma once
#include <Arduino.h>

#define TONES_END 0x8000
#define NOTE_REST 0
#define NOTE_F2 87
#define NOTE_C3 131
#define NOTE_D3 147
#define NOTE_E3 165
#define NOTE_F3 175
#define NOTE_A3 220
#define NOTE_D4 294
#define NOTE_F4 349
#define NOTE_FS4 370
#define NOTE_G4 392
#define NOTE_GS4 415
#define NOTE_A4 440
#define NOTE_AS4 466
#define NOTE_B4 494
#define NOTE_C5 523
#define NOTE_CS5 554
#define NOTE_DS5 622
#define NOTE_E5 659
#define NOTE_F5 698
#define NOTE_FS5 740
#define NOTE_G5 784
#define NOTE_GS5 831
#define NOTE_A5 880
#define NOTE_AS5 932
#define NOTE_B5 988
#define NOTE_C6 1047
#define NOTE_CS6 1109
#define NOTE_DS6 1245
#define NOTE_F6 1397
#define NOTE_FS6 1480
#define NOTE_GS6 1661
#define NOTE_AS6 1865

class ArduboyTones {
 public:
  ArduboyTones(bool (*outEn)()) : enabled(outEn) {}
  void tones(const uint16_t *seq) {
    uint32_t total = 0;
    for (int i = 0; i < 2000 && seq[i] != TONES_END; i += 2) total += seq[i + 1];
    endMs = millis() + total;
    busy = total > 0;
  }
  bool playing() {
    if (busy && (int32_t)(millis() - endMs) >= 0) busy = false;
    return busy;
  }
  void noTone() { busy = false; }
 private:
  bool (*enabled)();
  uint32_t endMs = 0;
  bool busy = false;
};
