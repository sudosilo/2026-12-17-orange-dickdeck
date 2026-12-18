// EEPROM stand-in for the Dick Deck: 1 KB of bytes kept in the deck's flash (NVS),
// with the same read, write and update calls the Arduboy game makes.
#pragma once
#include <Arduino.h>
#include <Preferences.h>

class DeckEEPROMClass {
 public:
  uint8_t read(int a) { load(); return (a >= 0 && a < 1024) ? mem[a] : 0xFF; }
  void write(int a, uint8_t v) {
    load();
    if (a < 0 || a >= 1024 || mem[a] == v) return;
    mem[a] = v;
    prefs.putBytes("eep", mem, sizeof(mem));
  }
  void update(int a, uint8_t v) { write(a, v); }
 private:
  void load() {
    if (ready) return;
    ready = true;
    memset(mem, 0xFF, sizeof(mem));
    prefs.begin("n43eep", false);
    if (prefs.getBytesLength("eep") == sizeof(mem)) prefs.getBytes("eep", mem, sizeof(mem));
  }
  Preferences prefs;
  uint8_t mem[1024];
  bool ready = false;
};

extern DeckEEPROMClass EEPROM;
