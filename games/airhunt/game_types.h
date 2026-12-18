// Air Hunt shared types
#pragma once
#include <stdint.h>

struct Btn { int x, y, w, h; };

// one Wi-Fi network seen this session
struct WifiNet {
  char ssid[33];
  uint8_t bssid[6];
  int8_t rssi;
  uint8_t ch;
  uint8_t auth;
  uint32_t seen;
  bool processed;
};

// one Bluetooth LE device seen this session
struct BleDev {
  uint8_t addr[6];
  char name[21];
  uint16_t company;
  bool hasCompany;
  int8_t rssi;
  uint32_t seen;
  bool processed;
};

// one Zigbee or Thread network (an 802.15.4 PAN) seen this session
enum { PAN_RAW = 0, PAN_ZIGBEE = 1, PAN_THREAD = 2 };
struct PanNet {
  uint16_t pan;
  uint8_t ch;
  uint8_t kind;
  uint32_t frames;
  int8_t rssi;
  uint32_t seen;
  bool processed;
};

// a raw 802.15.4 frame copied out of the radio interrupt
struct RawFrame {
  uint8_t len;
  uint8_t ch;
  int8_t rssi;
  uint8_t d[28];
};

struct Toast { char text[24]; uint32_t pts; uint16_t color; };
struct RecentWord { char w[11]; uint16_t pts; uint8_t src; };

// the save kept in the deck's catalog partition, written round robin over six spots
#define AH_MAGIC 0x41484E54u
#define AH_CARD 6
struct AHSave {
  uint32_t magic;
  uint32_t seq;
  uint32_t xp;
  uint32_t wordsFound;
  uint32_t cardsDone;
  uint32_t netsSeen;
  uint32_t devsSeen;
  uint32_t pansSeen;
  uint64_t brands;
  uint32_t comps;
  uint8_t card[AH_CARD];
  uint16_t mask[AH_CARD];
  uint8_t words[3752];
  uint8_t wbloom[1024];
  uint8_t bbloom[512];
  uint8_t pbloom[256];
  uint32_t crc;
};
