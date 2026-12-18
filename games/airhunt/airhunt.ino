// Air Hunt for the Dick Deck (Waveshare ESP32-C6-Touch-LCD-1.47)
// A radio scavenger hunt. The deck sweeps Wi-Fi, Bluetooth LE and the 802.15.4 radio (Zigbee and Thread)
// one after another, all day, and turns what it hears into a game.
// Wi-Fi names and Bluetooth names are cut into dictionary words: every new word is points, rare and long
// words pay more. The HUNT card shows six target words as gaps, and any name that shares three or more
// letters in a row with a target fills those gaps in. Router and phone brands, new networks, new devices
// and new Zigbee or Thread networks are collections of their own.
// The dictionary (thirty thousand words) is built into the game. Progress is saved in the deck's catalog
// partition from 0x4000 on, round robin over six spots, so it survives power off and stays out of the menu's way.
// This game needs the deck's big slot: the three radios together are too big for a normal game slot.
// Back to the Dick Deck menu: MENU, RESET, or hold BOOT for three seconds.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_wifi.h>
#include <esp_event.h>
#include <nvs_flash.h>
#include <esp_ieee802154.h>
#include <esp_rom_crc.h>
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "game_types.h"
#include "deck_scores.h"
#include "airhunt-words.h"

#define SW 172
#define SH 320

#define PIN_SCK 1
#define PIN_MOSI 2
#define PIN_SD_CS 4
#define PIN_CS 14
#define PIN_DC 15
#define PIN_RST 22
#define PIN_BL 23
#define PIN_SDA 18
#define PIN_SCL 19
#define PIN_TP_RST 20
#define PIN_TP_INT 21
#define PIN_BOOT 9
#define TOUCH_ADDR 0x63

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;
Preferences prefs;
DeckScores scores;
bool onDeck = false;

static inline uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static inline uint16_t hex(uint32_t c) { return rgb(c >> 16, (c >> 8) & 0xFF, c & 0xFF); }

#define C_BG hex(0xEEF4FB)
#define C_CARD 0xFFFF
#define C_INK hex(0x1D2433)
#define C_SOFT hex(0x6B7A90)
#define C_LINE hex(0xC9D6E8)
#define C_BLUE hex(0x2F7DE1)
#define C_BLUE2 hex(0x1B5FBF)
#define C_PALE hex(0xD9E8FB)
#define C_RED hex(0xE0453B)
#define C_GREEN hex(0x2E9E5B)
#define C_GOLD hex(0xE8A21E)
#define C_PURPLE hex(0x8A5CC8)
#define C_TEAL hex(0x1E9AA8)

void jd9853Init() {
  static const uint8_t ops[] = {
    BEGIN_WRITE, WRITE_COMMAND_8, 0x11, END_WRITE, DELAY, 120,
    BEGIN_WRITE,
    WRITE_C8_D16, 0xDF, 0x98, 0x53,
    WRITE_C8_D8, 0xB2, 0x23,
    WRITE_COMMAND_8, 0xB7, WRITE_BYTES, 4, 0x00, 0x47, 0x00, 0x6F,
    WRITE_COMMAND_8, 0xBB, WRITE_BYTES, 6, 0x1C, 0x1A, 0x55, 0x73, 0x63, 0xF0,
    WRITE_C8_D16, 0xC0, 0x44, 0xA4,
    WRITE_C8_D8, 0xC1, 0x16,
    WRITE_COMMAND_8, 0xC3, WRITE_BYTES, 8, 0x7D, 0x07, 0x14, 0x06, 0xCF, 0x71, 0x72, 0x77,
    WRITE_COMMAND_8, 0xC4, WRITE_BYTES, 12, 0x00, 0x00, 0xA0, 0x79, 0x0B, 0x0A, 0x16, 0x79, 0x0B, 0x0A, 0x16, 0x82,
    WRITE_COMMAND_8, 0xC8, WRITE_BYTES, 32,
    0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
    0x3F, 0x32, 0x29, 0x29, 0x27, 0x2B, 0x27, 0x28, 0x28, 0x26, 0x25, 0x17, 0x12, 0x0D, 0x04, 0x00,
    WRITE_COMMAND_8, 0xD0, WRITE_BYTES, 5, 0x04, 0x06, 0x6B, 0x0F, 0x00,
    WRITE_C8_D16, 0xD7, 0x00, 0x30,
    WRITE_C8_D8, 0xE6, 0x14,
    WRITE_C8_D8, 0xDE, 0x01,
    WRITE_COMMAND_8, 0xB7, WRITE_BYTES, 5, 0x03, 0x13, 0xEF, 0x35, 0x35,
    WRITE_COMMAND_8, 0xC1, WRITE_BYTES, 3, 0x14, 0x15, 0xC0,
    WRITE_C8_D16, 0xC2, 0x06, 0x3A,
    WRITE_C8_D16, 0xC4, 0x72, 0x12,
    WRITE_C8_D8, 0xBE, 0x00,
    WRITE_C8_D8, 0xDE, 0x02,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x00, 0x02, 0x00,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x01, 0x02, 0x00,
    WRITE_C8_D8, 0xDE, 0x00,
    WRITE_C8_D8, 0x35, 0x00,
    WRITE_C8_D8, 0x3A, 0x05,
    WRITE_COMMAND_8, 0x2A, WRITE_BYTES, 4, 0x00, 0x22, 0x00, 0xCD,
    WRITE_COMMAND_8, 0x2B, WRITE_BYTES, 4, 0x00, 0x00, 0x01, 0x3F,
    WRITE_C8_D8, 0xDE, 0x02,
    WRITE_COMMAND_8, 0xE5, WRITE_BYTES, 3, 0x00, 0x02, 0x00,
    WRITE_C8_D8, 0xDE, 0x00,
    WRITE_C8_D8, 0x36, 0x00,
    WRITE_COMMAND_8, 0x21,
    END_WRITE, DELAY, 10,
    BEGIN_WRITE, WRITE_COMMAND_8, 0x29, END_WRITE
  };
  bus->batchOperation(ops, sizeof(ops));
}

// ---------- touch ----------
volatile bool touchIrq = false;
bool touchDown = false;
int touchX = 0, touchY = 0;
uint32_t lastTouchMs = 0, lastTouchPoll = 0;
void IRAM_ATTR onTouchIrq() { touchIrq = true; }

void touchInit() {
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, LOW);
  delay(200);
  digitalWrite(PIN_TP_RST, HIGH);
  delay(300);
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  attachInterrupt(PIN_TP_INT, onTouchIrq, FALLING);
}

void touchRead() {
  uint32_t now = millis();
  if (touchIrq || digitalRead(PIN_TP_INT) == LOW || now - lastTouchPoll > 40) {
    touchIrq = false;
    lastTouchPoll = now;
    Wire.beginTransmission(TOUCH_ADDR);
    Wire.write(0x01);
    if (Wire.endTransmission() == 0 && Wire.requestFrom((uint16_t)TOUCH_ADDR, (size_t)14, true) == 14) {
      uint8_t d[14];
      for (int i = 0; i < 14; i++) d[i] = Wire.read();
      uint8_t n = d[1];
      if (n >= 1 && n <= 5) {
        int rx = ((d[2] & 0x0F) << 8) | d[3];
        int ry = ((d[4] & 0x0F) << 8) | d[5];
        touchX = constrain(SW - 1 - rx, 0, SW - 1);
        touchY = constrain(ry, 0, SH - 1);
        touchDown = true;
        lastTouchMs = now;
      } else if (n == 0) {
        touchDown = false;
      }
    }
  }
  if (touchDown && now - lastTouchMs > 120) touchDown = false;
}

// ---------- dictionary ----------
// Words are sorted and front coded in blocks. A block's first word is stored whole.
static void blockFirst(int b, char *out) {
  const uint8_t *p = AH_DATA + AH_INDEX[b];
  int n = p[0] & 15;
  memcpy(out, p + 1, n);
  out[n] = 0;
}

// finds a lowercase word, gives its number and how rare it is (0 common to 3 rare)
bool dictFind(const char *w, int &idx, uint8_t &tier) {
  int lo = 0, hi = AH_NBLOCK - 1, b = 0;
  char first[16];
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    blockFirst(mid, first);
    if (strcmp(first, w) <= 0) { b = mid; lo = mid + 1; }
    else hi = mid - 1;
  }
  const uint8_t *p = AH_DATA + AH_INDEX[b];
  const uint8_t *end = (b + 1 < AH_NBLOCK) ? AH_DATA + AH_INDEX[b + 1] : AH_DATA + sizeof(AH_DATA);
  char cur[16];
  int k = 0;
  while (p < end) {
    int pre = p[0] >> 4, n = p[0] & 15;
    memcpy(cur + pre, p + 1, n);
    cur[pre + n] = 0;
    p += 1 + n;
    int c = strcmp(cur, w);
    if (c == 0) {
      idx = b * AH_BLOCK + k;
      tier = (AH_TIER[idx >> 2] >> ((idx & 3) * 2)) & 3;
      return true;
    }
    if (c > 0) return false;
    k++;
  }
  return false;
}

// scrabble letter values make rare letters pay
const uint8_t LETTER_PTS[26] = { 1, 3, 3, 2, 1, 4, 2, 4, 1, 8, 5, 1, 3, 1, 1, 3, 10, 1, 1, 1, 1, 4, 4, 8, 4, 10 };
uint16_t wordPoints(const char *w, uint8_t tier) {
  int s = 0;
  for (const char *c = w; *c; c++) s += LETTER_PTS[*c - 'a'];
  return (uint16_t)(s * (1 + tier));
}

// ---------- hunt card pool ----------
// words that turn up in network and device names, so a card can be filled by walking around
const char *const POOL[] = {
  "home", "house", "family", "guest", "office", "network", "wireless", "internet", "signal", "secure",
  "private", "public", "free", "cafe", "coffee", "hotel", "lobby", "church", "school", "library",
  "store", "market", "garage", "studio", "cottage", "cabin", "ranch", "farm", "lodge", "tower",
  "castle", "palace", "dragon", "tiger", "eagle", "falcon", "phoenix", "wolf", "bear", "lion",
  "shark", "panda", "kitty", "puppy", "monkey", "rabbit", "unicorn", "pirate", "ninja", "wizard",
  "magic", "galaxy", "cosmic", "rocket", "planet", "star", "moon", "solar", "storm", "thunder",
  "ocean", "river", "lake", "beach", "island", "desert", "mountain", "valley", "canyon", "forest",
  "sunset", "sunrise", "rainbow", "purple", "orange", "yellow", "silver", "golden", "black", "white",
  "crystal", "diamond", "royal", "queen", "king", "prince", "angel", "ghost", "shadow", "phantom",
  "stealth", "hidden", "secret", "virus", "hacker", "matrix", "skynet", "lucky", "happy", "party",
  "pizza", "taco", "burger", "beer", "wine", "chill", "cool", "fast", "turbo", "speed",
  "super", "mega", "ultra", "power", "energy", "mobile", "phone", "printer", "camera", "smart",
  "speaker", "kitchen", "bedroom", "basement", "upstairs", "backyard", "patio", "living", "game", "gaming",
  "player", "stream", "connect", "access", "point", "link", "zone", "spot", "hotspot", "bridge",
  "station", "base", "mesh", "extender", "outside", "inside", "west", "east", "north", "south",
  "main", "casa", "villa", "dream", "heaven", "paradise", "jungle", "rider", "racer", "truck",
  "garden", "pool", "yard", "shop", "salon", "dental", "clinic", "auto", "repair", "motel"
};
#define POOL_N (int)(sizeof(POOL) / sizeof(POOL[0]))

// ---------- brands ----------
// router, internet and gadget names hiding in Wi-Fi and Bluetooth names
const char *const BRANDS[] = {
  "netgear", "linksys", "xfinity", "tplink", "asus", "dlink", "belkin", "arris",
  "eero", "orbi", "spectrum", "verizon", "fios", "frontier", "centurylink", "starlink",
  "tmobile", "google", "nest", "ubiquiti", "unifi", "mikrotik", "huawei", "sagemcom",
  "motorola", "tenda", "roku", "chromecast", "tesla", "xbox", "playstation", "direct"
};
const char *const BRAND_SHOW[] = {
  "NETGEAR", "LINKSYS", "XFINITY", "TP-LINK", "ASUS", "D-LINK", "BELKIN", "ARRIS",
  "EERO", "ORBI", "SPECTRUM", "VERIZON", "FIOS", "FRONTIER", "CENTURYLINK", "STARLINK",
  "T-MOBILE", "GOOGLE", "NEST", "UBIQUITI", "UNIFI", "MIKROTIK", "HUAWEI", "SAGEMCOM",
  "MOTOROLA", "TENDA", "ROKU", "CHROMECAST", "TESLA", "XBOX", "PLAYSTATION", "PRINTER"
};
#define BRAND_N 32

// Bluetooth company numbers worth collecting
struct Company { uint16_t id; const char *name; };
const Company COMPANIES[] = {
  { 0x004C, "APPLE" }, { 0x0006, "MICROSOFT" }, { 0x0075, "SAMSUNG" }, { 0x00E0, "GOOGLE" },
  { 0x0087, "GARMIN" }, { 0x0171, "AMAZON" }, { 0x038F, "XIAOMI" }, { 0x0059, "NORDIC" },
  { 0x000D, "TEXAS INST" }, { 0x02E5, "ESPRESSIF" }, { 0x00C4, "LG" }, { 0x012D, "SONY" },
  { 0x009E, "BOSE" }, { 0x01DA, "LOGITECH" }, { 0x006B, "POLAR" }, { 0x027D, "HUAWEI" },
  { 0x01AB, "META" }, { 0x0002, "INTEL" }, { 0x000F, "BROADCOM" }, { 0x0499, "RUUVI" }
};
#define COMP_N (int)(sizeof(COMPANIES) / sizeof(COMPANIES[0]))
int companyIndex(uint16_t id) {
  for (int i = 0; i < COMP_N; i++) if (COMPANIES[i].id == id) return i;
  return -1;
}

// ---------- save ----------
AHSave sv;
bool svDirty = false;
uint32_t svLastWrite = 0;
#define SAVE_BASE 0x4000
#define SAVE_SPOT 0x2000
#define SAVE_SPOTS 6
const esp_partition_t *catPart = nullptr;
int saveSpot = 0;

uint32_t saveCrc(const AHSave &s) { return esp_rom_crc32_le(0, (const uint8_t *)&s, offsetof(AHSave, crc)); }

void newCard();
void saveLoad() {
  memset(&sv, 0, sizeof(sv));
  catPart = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "ddcat");
  bool found = false;
  if (catPart && catPart->size >= SAVE_BASE + SAVE_SPOT * SAVE_SPOTS) {
    static AHSave tmp;
    for (int i = 0; i < SAVE_SPOTS; i++) {
      if (esp_partition_read(catPart, SAVE_BASE + i * SAVE_SPOT, &tmp, sizeof(tmp)) != ESP_OK) continue;
      if (tmp.magic != AH_MAGIC || tmp.crc != saveCrc(tmp)) continue;
      if (!found || tmp.seq > sv.seq) { sv = tmp; saveSpot = i; found = true; }
    }
  }
  if (!found) {
    memset(&sv, 0, sizeof(sv));
    sv.magic = AH_MAGIC;
    newCard();
    svDirty = true;
  }
  for (int i = 0; i < AH_CARD; i++) if (sv.card[i] >= POOL_N) { newCard(); break; }
}

void saveWrite() {
  if (!catPart || catPart->size < SAVE_BASE + SAVE_SPOT * SAVE_SPOTS) return;
  sv.seq++;
  sv.crc = saveCrc(sv);
  saveSpot = (saveSpot + 1) % SAVE_SPOTS;
  uint32_t off = SAVE_BASE + saveSpot * SAVE_SPOT;
  if (esp_partition_erase_range(catPart, off, SAVE_SPOT) == ESP_OK) esp_partition_write(catPart, off, &sv, sizeof(sv));
  svDirty = false;
  svLastWrite = millis();
}

// one hash bit per thing seen, so a network or device only pays once for its whole life
static uint32_t fnv(const uint8_t *d, int n) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < n; i++) { h ^= d[i]; h *= 16777619u; }
  return h;
}
bool bitFirst(uint8_t *bits, int nbytes, uint32_t h) {
  uint32_t b = h % (nbytes * 8);
  if (bits[b >> 3] & (1 << (b & 7))) return false;
  bits[b >> 3] |= 1 << (b & 7);
  return true;
}

// ---------- shared radio data ----------
SemaphoreHandle_t mtx;
#define MAX_NETS 48
#define MAX_DEVS 48
#define MAX_PANS 24
WifiNet nets[MAX_NETS];
int nNets = 0;
BleDev devs[MAX_DEVS];
int nDevs = 0;
PanNet pans[MAX_PANS];
int nPans = 0;
uint32_t zbFrames[16];
uint8_t zbHeat[16];
uint32_t zbTotal = 0;

enum { MODE_ALL, MODE_WIFI, MODE_BLE, MODE_ZIG, NMODE };
const char *MODE_NAME[NMODE] = { "ALL", "WI-FI", "BLE", "ZIGBEE" };
volatile uint8_t radioMode = MODE_ALL;
enum { PH_IDLE, PH_WIFI, PH_BLE, PH_ZIG };
volatile uint8_t phase = PH_IDLE;
volatile uint8_t zigCh = 11;
volatile uint32_t sweeps = 0;
volatile bool radioPause = false;

// ---------- Wi-Fi ----------
bool eventLoopMade = false;
void wifiPhase() {
  if (!eventLoopMade) { esp_event_loop_create_default(); eventLoopMade = true; }
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  if (esp_wifi_init(&cfg) != ESP_OK) return;
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  esp_wifi_set_mode(WIFI_MODE_STA);
  if (esp_wifi_start() == ESP_OK) {
    wifi_scan_config_t sc = {};
    sc.show_hidden = true;
    sc.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    sc.scan_time.active.min = 60;
    sc.scan_time.active.max = 110;
    if (esp_wifi_scan_start(&sc, true) == ESP_OK) {
      uint16_t n = 40;
      static wifi_ap_record_t rec[40];
      if (esp_wifi_scan_get_ap_records(&n, rec) == ESP_OK) {
        uint32_t now = millis();
        xSemaphoreTake(mtx, portMAX_DELAY);
        for (int i = 0; i < n; i++) {
          int at = -1;
          for (int k = 0; k < nNets; k++) if (memcmp(nets[k].bssid, rec[i].bssid, 6) == 0) { at = k; break; }
          if (at < 0) {
            if (nNets < MAX_NETS) at = nNets++;
            else {
              at = 0;  // full: replace the one heard longest ago
              for (int k = 1; k < nNets; k++) if (nets[k].seen < nets[at].seen) at = k;
            }
            WifiNet &w = nets[at];
            memset(&w, 0, sizeof(w));
            memcpy(w.bssid, rec[i].bssid, 6);
            strncpy(w.ssid, (const char *)rec[i].ssid, 32);
            w.processed = false;
          }
          nets[at].rssi = rec[i].rssi;
          nets[at].ch = rec[i].primary;
          nets[at].auth = rec[i].authmode;
          nets[at].seen = now;
        }
        xSemaphoreGive(mtx);
      }
    }
    esp_wifi_stop();
  }
  esp_wifi_deinit();
}

// ---------- Bluetooth LE ----------
SemaphoreHandle_t bleSync, bleDone;
void bleOnSync() { xSemaphoreGive(bleSync); }
void bleHostTask(void *) {
  nimble_port_run();
  nimble_port_freertos_deinit();
}
int bleGap(struct ble_gap_event *ev, void *) {
  if (ev->type == BLE_GAP_EVENT_DISC) {
    struct ble_hs_adv_fields f;
    memset(&f, 0, sizeof(f));
    ble_hs_adv_parse_fields(&f, ev->disc.data, ev->disc.length_data);
    uint32_t now = millis();
    xSemaphoreTake(mtx, portMAX_DELAY);
    int at = -1;
    for (int k = 0; k < nDevs; k++) if (memcmp(devs[k].addr, ev->disc.addr.val, 6) == 0) { at = k; break; }
    if (at < 0) {
      if (nDevs < MAX_DEVS) at = nDevs++;
      else {
        at = 0;
        for (int k = 1; k < nDevs; k++) if (devs[k].seen < devs[at].seen) at = k;
      }
      memset(&devs[at], 0, sizeof(BleDev));
      memcpy(devs[at].addr, ev->disc.addr.val, 6);
    }
    BleDev &d = devs[at];
    if (f.name && f.name_len > 0 && !d.name[0]) {
      int n = min((int)f.name_len, 20);
      memcpy(d.name, f.name, n);
      d.name[n] = 0;
      d.processed = false;  // a name arrived late in a scan response, look at it again
    }
    if (f.mfg_data && f.mfg_data_len >= 2 && !d.hasCompany) {
      d.company = f.mfg_data[0] | (f.mfg_data[1] << 8);
      d.hasCompany = true;
      d.processed = false;
    }
    d.rssi = ev->disc.rssi;
    d.seen = now;
    xSemaphoreGive(mtx);
  } else if (ev->type == BLE_GAP_EVENT_DISC_COMPLETE) {
    xSemaphoreGive(bleDone);
  }
  return 0;
}
void blePhase() {
  xSemaphoreTake(bleSync, 0);
  xSemaphoreTake(bleDone, 0);
  if (nimble_port_init() != ESP_OK) return;
  ble_hs_cfg.sync_cb = bleOnSync;
  ble_hs_cfg.reset_cb = nullptr;
  nimble_port_freertos_init(bleHostTask);
  if (xSemaphoreTake(bleSync, pdMS_TO_TICKS(3000)) == pdTRUE) {
    uint8_t own = BLE_OWN_ADDR_PUBLIC;
    ble_hs_id_infer_auto(0, &own);
    struct ble_gap_disc_params dp;
    memset(&dp, 0, sizeof(dp));
    dp.passive = 0;  // active, so devices send their names back
    dp.filter_duplicates = 0;
    if (ble_gap_disc(own, 4000, &dp, bleGap, nullptr) == 0) xSemaphoreTake(bleDone, pdMS_TO_TICKS(5500));
  }
  nimble_port_stop();
  nimble_port_deinit();
}

// ---------- 802.15.4: Zigbee and Thread ----------
#define RAW_RING 32
RawFrame rawRing[RAW_RING];
volatile uint32_t rawHead = 0, rawTail = 0;
volatile uint32_t rawCount[16];

extern "C" void IRAM_ATTR esp_ieee802154_receive_done(uint8_t *frame, esp_ieee802154_frame_info_t *info) {
  uint8_t ch = info->channel;
  if (ch >= 11 && ch <= 26) rawCount[ch - 11] = rawCount[ch - 11] + 1;
  uint32_t h = rawHead;
  if (h - rawTail < RAW_RING) {
    RawFrame &r = rawRing[h % RAW_RING];
    uint8_t n = frame[0];
    r.len = n;
    r.ch = ch;
    r.rssi = info->rssi;
    uint8_t m = n < sizeof(r.d) ? n : sizeof(r.d);
    for (uint8_t i = 0; i < m; i++) r.d[i] = frame[1 + i];
    rawHead = h + 1;
  }
  esp_ieee802154_receive_handle_done(frame);
}

// reads the MAC header for the network (PAN) number and guesses Zigbee or Thread from what follows
void parseFrame(const RawFrame &r, uint32_t now) {
  if (r.len < 5) return;
  const uint8_t *d = r.d;
  int lim = min((int)r.len, (int)sizeof(r.d));
  uint16_t fcf = d[0] | (d[1] << 8);
  uint8_t type = fcf & 7;
  bool sec = (fcf >> 3) & 1;
  bool panComp = (fcf >> 6) & 1;
  uint8_t dstMode = (fcf >> 10) & 3, ver = (fcf >> 12) & 3, srcMode = (fcf >> 14) & 3;
  if (ver > 1 || type > 3 || type == 2) return;
  int p = 3;
  uint16_t pan = 0xFFFF;
  if (dstMode) {
    if (p + 2 > lim) return;
    pan = d[p] | (d[p + 1] << 8);
    p += 2 + (dstMode == 2 ? 2 : 8);
  }
  if (srcMode) {
    if (!panComp) {
      if (p + 2 > lim) return;
      pan = d[p] | (d[p + 1] << 8);
      p += 2;
    }
    p += srcMode == 2 ? 2 : 8;
  }
  if (pan == 0xFFFF) return;
  uint8_t kind = PAN_RAW;
  if (!sec && p < lim) {
    if (type == 0) {
      // beacon: superframe, GTS, pending addresses, then the protocol number
      if (p + 4 <= lim && (d[p + 2] & 7) == 0) {
        int q = p + 3;
        uint8_t pend = d[q];
        q += 1 + 2 * (pend & 7) + 8 * ((pend >> 4) & 7);
        if (q < lim) kind = d[q] == 0x00 ? PAN_ZIGBEE : (d[q] == 0x03 ? PAN_THREAD : PAN_RAW);
      }
    } else if (type == 1) {
      uint8_t b = d[p];
      if ((b & 0xE0) == 0x60 || b == 0x41 || (b & 0xC0) == 0x80) kind = PAN_THREAD;
      else if (((b >> 2) & 0x0F) == 2 || ((b >> 2) & 0x0F) == 3) kind = PAN_ZIGBEE;
    }
  }
  xSemaphoreTake(mtx, portMAX_DELAY);
  int at = -1;
  for (int k = 0; k < nPans; k++) if (pans[k].pan == pan && pans[k].ch == r.ch) { at = k; break; }
  if (at < 0) {
    if (nPans < MAX_PANS) at = nPans++;
    else {
      at = 0;
      for (int k = 1; k < nPans; k++) if (pans[k].seen < pans[at].seen) at = k;
    }
    memset(&pans[at], 0, sizeof(PanNet));
    pans[at].pan = pan;
    pans[at].ch = r.ch;
  }
  PanNet &pn = pans[at];
  if (kind != PAN_RAW && pn.kind != kind) { pn.kind = kind; pn.processed = false; }
  pn.frames++;
  pn.rssi = r.rssi;
  pn.seen = now;
  xSemaphoreGive(mtx);
}

void drainFrames() {
  uint32_t now = millis();
  while (rawTail != rawHead) {
    RawFrame r = rawRing[rawTail % RAW_RING];
    rawTail = rawTail + 1;
    parseFrame(r, now);
  }
}

void zigPhase() {
  if (esp_ieee802154_enable() != ESP_OK) return;
  esp_ieee802154_set_promiscuous(true);
  esp_ieee802154_set_rx_when_idle(true);
  uint32_t before[16];
  for (int i = 0; i < 16; i++) before[i] = rawCount[i];
  for (uint8_t ch = 11; ch <= 26; ch++) {
    if (radioPause) break;
    zigCh = ch;
    esp_ieee802154_set_channel(ch);
    esp_ieee802154_receive();
    for (int t = 0; t < 4; t++) { vTaskDelay(pdMS_TO_TICKS(50)); drainFrames(); }
  }
  esp_ieee802154_set_rx_when_idle(false);
  esp_ieee802154_disable();
  drainFrames();
  xSemaphoreTake(mtx, portMAX_DELAY);
  for (int i = 0; i < 16; i++) {
    uint32_t got = rawCount[i] - before[i];
    zbFrames[i] += got;
    zbTotal += got;
    zbHeat[i] = (uint8_t)min<uint32_t>(255, got);
  }
  xSemaphoreGive(mtx);
}

void radioTask(void *) {
  vTaskDelay(pdMS_TO_TICKS(400));
  for (;;) {
    if (radioPause) { phase = PH_IDLE; vTaskDelay(pdMS_TO_TICKS(100)); continue; }
    uint8_t m = radioMode;
    if (m == MODE_ALL || m == MODE_WIFI) { phase = PH_WIFI; wifiPhase(); }
    if (radioPause) continue;
    m = radioMode;
    if (m == MODE_ALL || m == MODE_BLE) { phase = PH_BLE; blePhase(); }
    if (radioPause) continue;
    m = radioMode;
    if (m == MODE_ALL || m == MODE_ZIG) { phase = PH_ZIG; zigPhase(); }
    sweeps = sweeps + 1;
    phase = PH_IDLE;
    vTaskDelay(pdMS_TO_TICKS(150));
  }
}

// ---------- game ----------
uint32_t sessionScore = 0;
Toast toasts[8];
int toastN = 0;
uint32_t toastUntil = 0;
RecentWord recent[10];
int recentN = 0;
int sessWords = 0, sessNets = 0, sessDevs = 0, sessPans = 0;

void toast(const char *text, uint32_t pts, uint16_t color) {
  if (toastN >= 8) { memmove(toasts, toasts + 1, sizeof(Toast) * 7); toastN = 7; }
  Toast &t = toasts[toastN++];
  strncpy(t.text, text, sizeof(t.text) - 1);
  t.text[sizeof(t.text) - 1] = 0;
  t.pts = pts;
  t.color = color;
}

void award(uint32_t pts) {
  sessionScore += pts;
  sv.xp += pts;
  svDirty = true;
}

int level() {
  int l = 1;
  while ((uint32_t)(l * l) * 200u <= sv.xp && l < 99) l++;
  return l;
}

void newCard() {
  for (int i = 0; i < AH_CARD; i++) {
    int pick;
    bool dup;
    do {
      pick = esp_random() % POOL_N;
      dup = false;
      for (int k = 0; k < i; k++) if (sv.card[k] == pick) dup = true;
    } while (dup);
    sv.card[i] = pick;
    sv.mask[i] = 1;  // first letter shows as a hint
  }
  svDirty = true;
}

bool wordDone(int i) {
  int n = strlen(POOL[sv.card[i]]);
  return sv.mask[i] == (uint16_t)((1u << n) - 1);
}

// any run of three or more letters shared with a target word fills those gaps
void fillCard(const char *run, uint8_t src) {
  int rn = strlen(run);
  if (rn < 3) return;
  bool cardWasDone = true;
  for (int i = 0; i < AH_CARD; i++) if (!wordDone(i)) cardWasDone = false;
  if (cardWasDone) return;
  for (int i = 0; i < AH_CARD; i++) {
    if (wordDone(i)) continue;
    const char *t = POOL[sv.card[i]];
    int tn = strlen(t);
    uint16_t add = 0;
    for (int a = 0; a < tn; a++)
      for (int b = 0; b < rn; b++) {
        int L = 0;
        while (a + L < tn && b + L < rn && t[a + L] == run[b + L]) L++;
        if (L >= 3) for (int k = 0; k < L; k++) add |= 1 << (a + k);
      }
    uint16_t fresh = add & ~sv.mask[i];
    if (!fresh) continue;
    int letters = __builtin_popcount(fresh);
    sv.mask[i] |= fresh;
    char up[24];
    int k = 0;
    for (; t[k] && k < 12; k++) up[k] = toupper(t[k]);
    up[k] = 0;
    if (wordDone(i)) {
      char msg[24];
      snprintf(msg, sizeof(msg), "FILLED %s", up);
      award(letters * 10 + 100);
      toast(msg, letters * 10 + 100, C_GREEN);
    } else {
      char msg[24];
      snprintf(msg, sizeof(msg), "GAPS %s", up);
      award(letters * 10);
      toast(msg, letters * 10, C_TEAL);
    }
  }
  bool allDone = true;
  for (int i = 0; i < AH_CARD; i++) if (!wordDone(i)) allDone = false;
  if (allDone) {
    sv.cardsDone++;
    award(500);
    toast("CARD COMPLETE", 500, C_GOLD);
    newCard();
  }
}

// cuts a name into lowercase letter runs, finds dictionary words in each, keeps the longest ones
void harvest(const char *name, uint8_t src) {
  char run[40];
  int rn = 0;
  const char *p = name;
  for (;;) {
    char c = *p;
    bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
    if (letter && rn < 39) { run[rn++] = tolower(c); }
    else if (rn > 0) {
      run[rn] = 0;
      fillCard(run, src);
      // every word inside the run, longest first, skipping words that sit inside a longer pick
      struct Hit { int8_t s, n; int idx; uint8_t tier; };
      Hit hits[24];
      int hn = 0;
      for (int len = min(rn, 10); len >= 3 && hn < 24; len--)
        for (int s = 0; s + len <= rn && hn < 24; s++) {
          bool inside = false;
          for (int h = 0; h < hn; h++) if (s >= hits[h].s && s + len <= hits[h].s + hits[h].n) inside = true;
          if (inside) continue;
          char w[11];
          memcpy(w, run + s, len);
          w[len] = 0;
          int idx;
          uint8_t tier;
          if (dictFind(w, idx, tier)) hits[hn++] = { (int8_t)s, (int8_t)len, idx, tier };
        }
      for (int h = 0; h < hn; h++) {
        int idx = hits[h].idx;
        if (sv.words[idx >> 3] & (1 << (idx & 7))) continue;
        sv.words[idx >> 3] |= 1 << (idx & 7);
        sv.wordsFound++;
        sessWords++;
        char w[11];
        memcpy(w, run + hits[h].s, hits[h].n);
        w[hits[h].n] = 0;
        uint16_t pts = wordPoints(w, hits[h].tier);
        award(pts);
        if (recentN >= 10) { memmove(recent, recent + 1, sizeof(RecentWord) * 9); recentN = 9; }
        RecentWord &rw = recent[recentN++];
        strcpy(rw.w, w);
        rw.pts = pts;
        rw.src = src;
        char msg[24], up[11];
        int k = 0;
        for (; w[k]; k++) up[k] = toupper(w[k]);
        up[k] = 0;
        snprintf(msg, sizeof(msg), "WORD %s", up);
        toast(msg, pts, hits[h].tier >= 2 ? C_PURPLE : C_BLUE);
      }
      rn = 0;
    }
    if (!c) break;
    p++;
  }
  // brands: letters only, matched anywhere
  char flat[40];
  int fn = 0;
  for (const char *q = name; *q && fn < 39; q++) if (isalpha((unsigned char)*q)) flat[fn++] = tolower(*q);
  flat[fn] = 0;
  for (int b = 0; b < BRAND_N; b++) {
    if (sv.brands & (1ull << b)) continue;
    if (strstr(flat, BRANDS[b])) {
      sv.brands |= 1ull << b;
      award(50);
      char msg[24];
      snprintf(msg, sizeof(msg), "BRAND %s", BRAND_SHOW[b]);
      toast(msg, 50, C_GOLD);
    }
  }
}

// takes new things the radios heard and scores them, outside the radio lock
void processFinds() {
  static WifiNet wq[MAX_NETS];
  static BleDev bq[MAX_DEVS];
  static PanNet pq[MAX_PANS];
  int wn = 0, bn = 0, pn = 0;
  xSemaphoreTake(mtx, portMAX_DELAY);
  for (int i = 0; i < nNets; i++) if (!nets[i].processed) { nets[i].processed = true; wq[wn++] = nets[i]; }
  for (int i = 0; i < nDevs; i++) if (!devs[i].processed) { devs[i].processed = true; bq[bn++] = devs[i]; }
  for (int i = 0; i < nPans; i++) if (!pans[i].processed) { pans[i].processed = true; pq[pn++] = pans[i]; }
  xSemaphoreGive(mtx);

  for (int i = 0; i < wn; i++) {
    WifiNet &w = wq[i];
    sessNets++;
    if (bitFirst(sv.wbloom, sizeof(sv.wbloom), fnv(w.bssid, 6))) {
      sv.netsSeen++;
      uint32_t pts = 5;
      if (!w.ssid[0]) { pts += 15; toast("HIDDEN NETWORK", pts, C_INK); }
      else if (w.auth == WIFI_AUTH_OPEN) { pts += 10; toast("OPEN NETWORK", pts, C_RED); }
      award(pts);
    }
    if (w.ssid[0]) harvest(w.ssid, 0);
  }
  for (int i = 0; i < bn; i++) {
    BleDev &d = bq[i];
    if (d.name[0]) {
      if (bitFirst(sv.bbloom, sizeof(sv.bbloom), fnv((const uint8_t *)d.name, strlen(d.name)))) {
        sv.devsSeen++;
        sessDevs++;
        award(10);
      }
      harvest(d.name, 1);
    }
    if (d.hasCompany) {
      int c = companyIndex(d.company);
      if (c >= 0 && !(sv.comps & (1u << c))) {
        sv.comps |= 1u << c;
        award(40);
        char msg[24];
        snprintf(msg, sizeof(msg), "BLE %s", COMPANIES[c].name);
        toast(msg, 40, C_BLUE2);
      }
    }
  }
  for (int i = 0; i < pn; i++) {
    PanNet &p = pq[i];
    uint8_t key[3] = { (uint8_t)(p.pan & 0xFF), (uint8_t)(p.pan >> 8), p.ch };
    if (bitFirst(sv.pbloom, sizeof(sv.pbloom), fnv(key, 3))) {
      sv.pansSeen++;
      sessPans++;
      award(60);
      toast(p.kind == PAN_THREAD ? "THREAD NETWORK" : (p.kind == PAN_ZIGBEE ? "ZIGBEE NETWORK" : "802.15.4 NETWORK"), 60, C_PURPLE);
    }
  }
}

// ---------- drawing ----------
void textC(const char *s, int y, uint8_t size, uint16_t col) {
  int w = strlen(s) * 6 * size;
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor((SW - w) / 2, y);
  cv->print(s);
}
void textR(const char *s, int x, int y, uint8_t size, uint16_t col) {
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor(x - strlen(s) * 6 * size, y);
  cv->print(s);
}
void textL(const char *s, int x, int y, uint8_t size, uint16_t col) {
  cv->setTextSize(size);
  cv->setTextColor(col);
  cv->setCursor(x, y);
  cv->print(s);
}

enum { TAB_HUNT, TAB_WORDS, TAB_WIFI, TAB_BLE, TAB_ZIG, NTAB };
const char *TAB_NAME[NTAB] = { "HUNT", "WORD", "WIFI", "BLE", "ZIG" };
int tab = TAB_HUNT;

#define TAB_Y 34
#define TAB_H 24
#define BODY_Y 62
Btn bMode = { 4, 272, 118, 44 };
Btn bMenu = { 126, 272, 42, 44 };
Btn bSkip = { 118, BODY_Y + 2, 50, 18 };
bool inBtn(const Btn &b, int x, int y) { return x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h; }

void drawBtn(const Btn &b, const char *top, const char *bottom, bool hot) {
  cv->fillRoundRect(b.x, b.y, b.w, b.h, 7, hot ? C_BLUE : C_CARD);
  cv->drawRoundRect(b.x, b.y, b.w, b.h, 7, C_BLUE);
  cv->drawRoundRect(b.x + 1, b.y + 1, b.w - 2, b.h - 2, 6, C_BLUE);
  uint16_t ink = hot ? 0xFFFF : C_INK;
  if (bottom) {
    cv->setTextSize(1); cv->setTextColor(hot ? 0xFFFF : C_SOFT);
    cv->setCursor(b.x + (b.w - (int)strlen(top) * 6) / 2, b.y + 9); cv->print(top);
    cv->setTextSize(2); cv->setTextColor(ink);
    cv->setCursor(b.x + (b.w - (int)strlen(bottom) * 12) / 2, b.y + 22); cv->print(bottom);
  } else {
    uint8_t sz = (int)strlen(top) * 12 <= b.w - 6 ? 2 : 1;
    cv->setTextSize(sz); cv->setTextColor(ink);
    cv->setCursor(b.x + (b.w - (int)strlen(top) * 6 * sz) / 2, b.y + (b.h - 8 * sz) / 2); cv->print(top);
  }
}

float sig(int8_t rssi) { return constrain((rssi + 95) / 60.0f, 0.05f, 1.0f); }
void sigBar(int x, int y, int8_t rssi) {
  for (int i = 0; i < 4; i++) {
    int h = 3 + i * 2;
    bool on = sig(rssi) > i * 0.25f;
    cv->fillRect(x + i * 4, y + 9 - h, 3, h, on ? C_BLUE : C_LINE);
  }
}

void drawHeader() {
  char b[32];
  cv->fillRect(0, 0, SW, TAB_Y - 2, C_CARD);
  cv->drawFastHLine(0, TAB_Y - 3, SW, C_BLUE);
  textL("AIR HUNT", 6, 4, 1, C_BLUE2);
  snprintf(b, sizeof(b), "LV %d", level());
  textL(b, 6, 16, 1, C_SOFT);
  snprintf(b, sizeof(b), "%lu", (unsigned long)sessionScore);
  textR(b, SW - 6, 4, 2, C_INK);
  // radio status dot
  uint8_t ph = phase;
  const char *st = radioPause ? "PAUSED" : (ph == PH_WIFI ? "WI-FI" : (ph == PH_BLE ? "BLE" : (ph == PH_ZIG ? "ZIG" : "...")));
  uint16_t col = ph == PH_WIFI ? C_BLUE : (ph == PH_BLE ? C_TEAL : (ph == PH_ZIG ? C_PURPLE : C_SOFT));
  if (!radioPause && (millis() / 300) % 2) cv->fillCircle(60, 19, 3, col);
  else cv->drawCircle(60, 19, 3, col);
  if (ph == PH_ZIG && !radioPause) snprintf(b, sizeof(b), "%s %d", st, zigCh);
  else snprintf(b, sizeof(b), "%s", st);
  textL(b, 67, 16, 1, col);
}

void drawTabs() {
  int w = (SW - 2) / NTAB;
  for (int i = 0; i < NTAB; i++) {
    int x = 1 + i * w;
    bool on = i == tab;
    cv->fillRoundRect(x + 1, TAB_Y, w - 2, TAB_H, 5, on ? C_BLUE : C_CARD);
    cv->drawRoundRect(x + 1, TAB_Y, w - 2, TAB_H, 5, C_BLUE);
    cv->setTextSize(1);
    cv->setTextColor(on ? 0xFFFF : C_INK);
    cv->setCursor(x + (w - (int)strlen(TAB_NAME[i]) * 6) / 2, TAB_Y + 8);
    cv->print(TAB_NAME[i]);
  }
}

void drawHunt() {
  char b[32];
  int done = 0;
  for (int i = 0; i < AH_CARD; i++) if (wordDone(i)) done++;
  snprintf(b, sizeof(b), "CARD %lu", (unsigned long)(sv.cardsDone + 1));
  textL(b, 6, BODY_Y + 2, 1, C_INK);
  snprintf(b, sizeof(b), "%d OF 6 FILLED", done);
  textL(b, 6, BODY_Y + 12, 1, C_SOFT);
  cv->fillRoundRect(bSkip.x, bSkip.y, bSkip.w, bSkip.h, 5, C_CARD);
  cv->drawRoundRect(bSkip.x, bSkip.y, bSkip.w, bSkip.h, 5, C_LINE);
  textL("NEW", bSkip.x + 16, bSkip.y + 5, 1, C_SOFT);
  for (int i = 0; i < AH_CARD; i++) {
    const char *t = POOL[sv.card[i]];
    int n = strlen(t);
    int y = BODY_Y + 26 + i * 30;
    bool full = wordDone(i);
    int bw = 16, gap = 1;
    int total = n * bw + (n - 1) * gap;
    int x0 = (SW - total) / 2;
    for (int k = 0; k < n; k++) {
      int x = x0 + k * (bw + gap);
      bool shown = sv.mask[i] & (1 << k);
      cv->fillRoundRect(x, y, bw, 24, 3, full ? C_GREEN : (shown ? C_PALE : C_CARD));
      cv->drawRoundRect(x, y, bw, 24, 3, full ? C_GREEN : C_BLUE);
      if (shown) {
        cv->setTextSize(2);
        cv->setTextColor(full ? 0xFFFF : C_INK);
        cv->setCursor(x + 2, y + 5);
        cv->print((char)toupper(t[k]));
      }
    }
  }
}

void drawWords() {
  char b[32];
  snprintf(b, sizeof(b), "%lu", (unsigned long)sv.wordsFound);
  textL(b, 6, BODY_Y + 2, 2, C_BLUE2);
  textL("WORDS FOUND", 8 + strlen(b) * 12, BODY_Y + 8, 1, C_SOFT);
  cv->fillRoundRect(6, BODY_Y + 22, SW - 12, 8, 3, C_CARD);
  cv->drawRoundRect(6, BODY_Y + 22, SW - 12, 8, 3, C_LINE);
  int w = (int)((SW - 14) * (float)sv.wordsFound / AH_NWORDS);
  if (w > 1) cv->fillRoundRect(7, BODY_Y + 23, w, 6, 2, C_BLUE);
  snprintf(b, sizeof(b), "OF %d", AH_NWORDS);
  textR(b, SW - 6, BODY_Y + 33, 1, C_SOFT);
  snprintf(b, sizeof(b), "BRANDS %d/%d", __builtin_popcountll(sv.brands), BRAND_N);
  textL(b, 6, BODY_Y + 33, 1, C_INK);
  int y = BODY_Y + 48;
  if (recentN == 0) {
    textC("WALK AROUND.", y + 30, 1, C_SOFT);
    textC("WORDS HIDE IN WI-FI", y + 44, 1, C_SOFT);
    textC("AND BLUETOOTH NAMES.", y + 56, 1, C_SOFT);
  }
  for (int i = recentN - 1, row = 0; i >= 0 && row < 9; i--, row++) {
    RecentWord &r = recent[i];
    int yy = y + row * 17;
    cv->fillRoundRect(4, yy, SW - 8, 15, 4, C_CARD);
    char up[11];
    int k = 0;
    for (; r.w[k]; k++) up[k] = toupper(r.w[k]);
    up[k] = 0;
    textL(up, 9, yy + 4, 1, C_INK);
    textL(r.src ? "BLE" : "WIFI", 92, yy + 4, 1, C_SOFT);
    snprintf(b, sizeof(b), "+%u", r.pts);
    textR(b, SW - 9, yy + 4, 1, C_BLUE2);
  }
}

void drawWifi() {
  char b[32];
  static WifiNet snap[MAX_NETS];
  int n;
  xSemaphoreTake(mtx, portMAX_DELAY);
  n = nNets;
  memcpy(snap, nets, sizeof(WifiNet) * n);
  xSemaphoreGive(mtx);
  uint32_t now = millis();
  int perCh[14] = { 0 };
  int8_t best[14];
  for (int i = 0; i < 14; i++) best[i] = -127;
  int open = 0, live = 0;
  for (int i = 0; i < n; i++) {
    if (now - snap[i].seen > 60000) continue;
    live++;
    if (snap[i].auth == WIFI_AUTH_OPEN) open++;
    if (snap[i].ch >= 1 && snap[i].ch <= 13) { perCh[snap[i].ch]++; best[snap[i].ch] = max(best[snap[i].ch], snap[i].rssi); }
  }
  snprintf(b, sizeof(b), "%d NEARBY  %d OPEN", live, open);
  textL(b, 6, BODY_Y + 2, 1, C_INK);
  // channel crowding
  int cy = BODY_Y + 14, ch = 56, top = 1;
  for (int c = 1; c <= 13; c++) top = max(top, perCh[c]);
  int busiest = 1;
  for (int c = 1; c <= 13; c++) if (perCh[c] > perCh[busiest]) busiest = c;
  cv->fillRect(4, cy, SW - 8, ch + 12, C_CARD);
  for (int c = 1; c <= 13; c++) {
    int x = 8 + (c - 1) * 12;
    int h = perCh[c] * (ch - 4) / top;
    if (h > 0) cv->fillRect(x, cy + ch - h, 10, h, c == busiest && perCh[c] > 1 ? C_RED : C_BLUE);
    if (c == 1 || c == 6 || c == 11) { snprintf(b, sizeof(b), "%d", c); textL(b, x + (c == 11 ? 0 : 2), cy + ch + 2, 1, C_SOFT); }
  }
  cv->drawRect(4, cy, SW - 8, ch + 12, C_LINE);
  // strongest networks
  int order[MAX_NETS];
  int m = 0;
  for (int i = 0; i < n; i++) if (now - snap[i].seen <= 60000) order[m++] = i;
  for (int a = 1; a < m; a++) { int v = order[a], k = a; while (k > 0 && snap[order[k - 1]].rssi < snap[v].rssi) { order[k] = order[k - 1]; k--; } order[k] = v; }
  int y = cy + ch + 16;
  for (int r = 0; r < m && r < 7; r++) {
    WifiNet &w = snap[order[r]];
    int yy = y + r * 17;
    cv->fillRoundRect(4, yy, SW - 8, 15, 4, C_CARD);
    char nm[18];
    if (w.ssid[0]) { strncpy(nm, w.ssid, 17); nm[17] = 0; }
    else strcpy(nm, "(HIDDEN)");
    for (char *q = nm; *q; q++) if (*q < 32 || *q > 126) *q = '?';
    textL(nm, 8, yy + 4, 1, w.auth == WIFI_AUTH_OPEN ? C_RED : C_INK);
    snprintf(b, sizeof(b), "%d", w.ch);
    textR(b, SW - 26, yy + 4, 1, C_SOFT);
    sigBar(SW - 22, yy + 3, w.rssi);
  }
  if (m == 0) textC("LISTENING FOR WI-FI", y + 30, 1, C_SOFT);
}

void drawBle() {
  char b[32];
  static BleDev snap[MAX_DEVS];
  int n;
  xSemaphoreTake(mtx, portMAX_DELAY);
  n = nDevs;
  memcpy(snap, devs, sizeof(BleDev) * n);
  xSemaphoreGive(mtx);
  uint32_t now = millis();
  int live = 0, named = 0;
  int order[MAX_DEVS];
  int m = 0;
  for (int i = 0; i < n; i++) {
    if (now - snap[i].seen > 60000) continue;
    live++;
    if (snap[i].name[0]) named++;
    order[m++] = i;
  }
  for (int a = 1; a < m; a++) { int v = order[a], k = a; while (k > 0 && snap[order[k - 1]].rssi < snap[v].rssi) { order[k] = order[k - 1]; k--; } order[k] = v; }
  snprintf(b, sizeof(b), "%d NEARBY  %d NAMED", live, named);
  textL(b, 6, BODY_Y + 2, 1, C_INK);
  snprintf(b, sizeof(b), "MAKERS %d/%d", __builtin_popcount(sv.comps), COMP_N);
  textL(b, 6, BODY_Y + 13, 1, C_BLUE2);
  // maker badges
  for (int c = 0; c < COMP_N; c++) {
    int x = 6 + (c % 10) * 16, y = BODY_Y + 25 + (c / 10) * 12;
    bool got = sv.comps & (1u << c);
    cv->fillRoundRect(x, y, 14, 10, 2, got ? C_BLUE : C_CARD);
    cv->drawRoundRect(x, y, 14, 10, 2, got ? C_BLUE : C_LINE);
    if (got) { cv->setTextSize(1); cv->setTextColor(0xFFFF); cv->setCursor(x + 4, y + 1); cv->print(COMPANIES[c].name[0]); }
  }
  int y = BODY_Y + 52;
  for (int r = 0; r < m && r < 9; r++) {
    BleDev &d = snap[order[r]];
    int yy = y + r * 17;
    cv->fillRoundRect(4, yy, SW - 8, 15, 4, C_CARD);
    char nm[20];
    int c = d.hasCompany ? companyIndex(d.company) : -1;
    if (d.name[0]) { strncpy(nm, d.name, 18); nm[18] = 0; for (char *q = nm; *q; q++) if (*q < 32 || *q > 126) *q = '?'; }
    else if (c >= 0) snprintf(nm, sizeof(nm), "%s DEVICE", COMPANIES[c].name);
    else if (d.hasCompany) snprintf(nm, sizeof(nm), "MAKER %04X", d.company);
    else snprintf(nm, sizeof(nm), "%02X:%02X:%02X", d.addr[2], d.addr[1], d.addr[0]);
    textL(nm, 8, yy + 4, 1, d.name[0] ? C_INK : C_SOFT);
    sigBar(SW - 22, yy + 3, d.rssi);
  }
  if (m == 0) textC("LISTENING FOR BLUETOOTH", y + 30, 1, C_SOFT);
}

void drawZig() {
  char b[32];
  static PanNet snap[MAX_PANS];
  uint32_t frames[16];
  uint8_t heat[16];
  int n;
  uint32_t tot;
  xSemaphoreTake(mtx, portMAX_DELAY);
  n = nPans;
  memcpy(snap, pans, sizeof(PanNet) * n);
  memcpy(frames, zbFrames, sizeof(frames));
  memcpy(heat, zbHeat, sizeof(heat));
  tot = zbTotal;
  xSemaphoreGive(mtx);
  int zig = 0, thr = 0;
  for (int i = 0; i < n; i++) { if (snap[i].kind == PAN_ZIGBEE) zig++; if (snap[i].kind == PAN_THREAD) thr++; }
  snprintf(b, sizeof(b), "%d ZIGBEE  %d THREAD", zig, thr);
  textL(b, 6, BODY_Y + 2, 1, C_INK);
  snprintf(b, sizeof(b), "%lu FRAMES HEARD", (unsigned long)tot);
  textL(b, 6, BODY_Y + 13, 1, C_SOFT);
  // channel activity, last sweep bright, all time pale
  int cy = BODY_Y + 26, ch = 50;
  uint32_t top = 1;
  for (int i = 0; i < 16; i++) top = max(top, frames[i]);
  cv->fillRect(4, cy, SW - 8, ch + 12, C_CARD);
  for (int i = 0; i < 16; i++) {
    int x = 7 + i * 10;
    int h = (int)(frames[i] * (ch - 4) / top);
    if (h > 0) cv->fillRect(x, cy + ch - h, 8, h, C_PALE);
    int hh = min(ch - 4, heat[i] * 2);
    if (hh > 0) cv->fillRect(x + 2, cy + ch - hh, 4, hh, C_PURPLE);
    if (phase == PH_ZIG && zigCh == 11 + i) cv->drawRect(x - 1, cy + 2, 10, ch - 2, C_BLUE);
    if (i == 0 || i == 4 || i == 9 || i == 15) { snprintf(b, sizeof(b), "%d", 11 + i); textL(b, x - 2, cy + ch + 2, 1, C_SOFT); }
  }
  cv->drawRect(4, cy, SW - 8, ch + 12, C_LINE);
  int order[MAX_PANS];
  int m = 0;
  for (int i = 0; i < n; i++) order[m++] = i;
  for (int a = 1; a < m; a++) { int v = order[a], k = a; while (k > 0 && snap[order[k - 1]].frames < snap[v].frames) { order[k] = order[k - 1]; k--; } order[k] = v; }
  int y = cy + ch + 16;
  for (int r = 0; r < m && r < 7; r++) {
    PanNet &p = snap[order[r]];
    int yy = y + r * 17;
    cv->fillRoundRect(4, yy, SW - 8, 15, 4, C_CARD);
    const char *k = p.kind == PAN_ZIGBEE ? "ZIGBEE" : (p.kind == PAN_THREAD ? "THREAD" : "15.4");
    textL(k, 8, yy + 4, 1, p.kind == PAN_RAW ? C_SOFT : C_PURPLE);
    snprintf(b, sizeof(b), "%04X CH%d", p.pan, p.ch);
    textL(b, 54, yy + 4, 1, C_INK);
    sigBar(SW - 22, yy + 3, p.rssi);
  }
  if (m == 0) textC("LISTENING FOR ZIGBEE", y + 26, 1, C_SOFT);
}

void drawToast() {
  uint32_t now = millis();
  if (toastN == 0) return;
  if (toastUntil == 0) toastUntil = now + 1600;
  if (now > toastUntil) {
    memmove(toasts, toasts + 1, sizeof(Toast) * (toastN - 1));
    toastN--;
    toastUntil = toastN ? now + (toastN > 3 ? 700 : 1400) : 0;
    if (!toastN) return;
  }
  Toast &t = toasts[0];
  int y = BODY_Y + 2;
  cv->fillRoundRect(6, y, SW - 12, 30, 8, t.color);
  cv->drawRoundRect(6, y, SW - 12, 30, 8, C_INK);
  textL(t.text, 12, y + 6, 1, 0xFFFF);
  char b[16];
  snprintf(b, sizeof(b), "+%lu", (unsigned long)t.pts);
  textL(b, 12, y + 17, 1, 0xFFFF);
  if (toastN > 1) { snprintf(b, sizeof(b), "%d MORE", toastN - 1); textR(b, SW - 12, y + 17, 1, 0xFFFF); }
}

void drawScreen() {
  cv->fillScreen(C_BG);
  switch (tab) {
    case TAB_HUNT: drawHunt(); break;
    case TAB_WORDS: drawWords(); break;
    case TAB_WIFI: drawWifi(); break;
    case TAB_BLE: drawBle(); break;
    case TAB_ZIG: drawZig(); break;
  }
  drawToast();
  cv->fillRect(0, 268, SW, SH - 268, C_BG);
  drawHeader();
  drawTabs();
  drawBtn(bMode, "RADIO", radioPause ? "PAUSED" : MODE_NAME[radioMode], !radioPause && radioMode != MODE_ALL);
  if (onDeck) drawBtn(bMenu, "MENU", nullptr, false);
  cv->flush();
}

// ---------- Dick Deck ----------
uint32_t bootHeldSince = 0;
void deckInit() {
  const esp_partition_t *fac = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
  const esp_partition_t *run = esp_ota_get_running_partition();
  if (!fac || !run || run == fac) return;
  onDeck = true;
  if (esp_ota_get_boot_partition() != fac) esp_ota_set_boot_partition(fac);
}
void toMenu() {
  radioPause = true;
  cv->fillScreen(0xFFFF);
  textC("SAVING", 150, 2, C_BLUE);
  cv->flush();
  for (int i = 0; i < 60 && phase != PH_IDLE; i++) delay(100);
  if (sessionScore > 0) scores.add(sessionScore);
  saveWrite();
  delay(100);
  ESP.restart();
}
void deckPoll() {
  if (!onDeck) return;
  if (digitalRead(PIN_BOOT) == LOW) {
    if (bootHeldSince == 0) bootHeldSince = millis();
    else if (millis() - bootHeldSince > 3000) toMenu();
  } else bootHeldSince = 0;
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  bus = new Arduino_ESP32SPI(PIN_DC, PIN_CS, PIN_SCK, PIN_MOSI, GFX_NOT_DEFINED);
  panel = new Arduino_ST7789(bus, PIN_RST, 0, false, SW, SH, 34, 0, 34, 0);
  panel->begin(40000000);
  jd9853Init();
  panel->setRotation(0);
  pinMode(PIN_BL, OUTPUT);
  digitalWrite(PIN_BL, HIGH);
  cv = new Arduino_Canvas(SW, SH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  deckInit();
  touchInit();
  if (nvs_flash_init() != ESP_OK) { nvs_flash_erase(); nvs_flash_init(); }
  prefs.begin("airhunt", false);
  scores.begin(prefs);
  radioMode = prefs.getUChar("mode", MODE_ALL);
  if (radioMode >= NMODE) radioMode = MODE_ALL;
  saveLoad();
  mtx = xSemaphoreCreateMutex();
  bleSync = xSemaphoreCreateBinary();
  bleDone = xSemaphoreCreateBinary();
  xTaskCreate(radioTask, "ahradio", 6144, nullptr, 3, nullptr);
}

bool wasDown = false;
uint32_t lastFrame = 0;

void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 66) { delay(4); return; }
  lastFrame = now;
  touchRead();
  deckPoll();
  processFinds();
  bool tap = touchDown && !wasDown;
  wasDown = touchDown;
  if (tap) {
    int w = (SW - 2) / NTAB;
    if (touchY >= TAB_Y && touchY < TAB_Y + TAB_H) tab = constrain((touchX - 1) / w, 0, NTAB - 1);
    else if (inBtn(bMode, touchX, touchY)) {
      if (radioPause) radioPause = false;
      else { radioMode = (radioMode + 1) % NMODE; prefs.putUChar("mode", radioMode); }
    } else if (onDeck && inBtn(bMenu, touchX, touchY)) toMenu();
    else if (tab == TAB_HUNT && inBtn(bSkip, touchX, touchY) && toastN == 0) newCard();
    else if (touchY >= BODY_Y && touchY < 268 && toastN > 0) toastUntil = 1;  // tap a toast to move on
  }
  if (svDirty && now - svLastWrite > 120000) saveWrite();
  drawScreen();
}
