// GREEN PHONE EDIT
// Dick Deck OS v8
// The launcher for the Dick Deck, the world's smallest deck
// (Waveshare ESP32-C6-Touch-LCD-1.47, 8MB flash, microSD card).
//
// Everything you see is drawn by launcher.h. This file is the hardware underneath: screen, touch, memory card,
// and moving games from the card into the deck.
//
// The launcher lives on the deck and the games live on the card, like a cartridge. A game is the same .bin the
// Dick Deck site sends, kept in /games/<first letter>/NAME.bin (loose in /games or at the top of the card works too).
// A game has to sit in one of the twelve flash slots to run (the last is a big one for games like Air Hunt), so picking one copies it into a slot and starts it.
// Slots remember what they hold, so a game that was played lately starts without copying.
// Games sent by the site over USB still land in the slots and still work with no card in.
//
// Catalog: 4096 bytes at the start of ddcat. Bytes 0 to 7 hold DDCAT1, bytes 8 to 23 the deck's owner name
// (shown as <NAME> DECK, DICK when blank), then from byte 32 one 32 byte game name per slot.
// The last byte of each of those 32 is C when that game is also on the card, which tells the site the slot can be reused.
// From 0x4000 on, ddcat holds Air Hunt's saves, so only the first 4096 bytes are ever written here.
// A game finds its way back by setting the factory partition as the boot partition.

#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <SPI.h>
#include <SD.h>
#include <Preferences.h>
#include <dirent.h>
#include <sys/stat.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_image_format.h>
#include "launcher.h"

#define PIN_SCK 1
#define PIN_MOSI 2
#define PIN_MISO 3
#define PIN_SD_CS 4
#define PIN_CS 14
#define PIN_DC 15
#define PIN_RST 22
#define PIN_BL 23
#define PIN_SDA 18
#define PIN_SCL 19
#define PIN_TP_RST 20
#define PIN_TP_INT 21
#define TOUCH_ADDR 0x63

#define NSLOT 12   // eleven normal slots and one big one, see partitions.csv
#define MAX_GAMES 3000

Arduino_DataBus *bus = nullptr;
Arduino_GFX *panel = nullptr;
Arduino_Canvas *cv = nullptr;
Preferences prefs;
int gameRoom = 0;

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
        touchX = constrain(DW - 1 - rx, 0, DW - 1);
        touchY = constrain(ry, 0, DH - 1);
        touchDown = true;
        lastTouchMs = now;
      } else if (n == 0) {
        touchDown = false;
      }
    }
  }
  if (touchDown && now - lastTouchMs > 120) touchDown = false;
}

// ---------- slots ----------
uint8_t catalog[4096];
uint32_t slotUsed[NSLOT];   // higher means played more recently
const char *err = "";

const esp_partition_t *slotPart(int i) {
  return esp_partition_find_first(ESP_PARTITION_TYPE_APP, (esp_partition_subtype_t)(ESP_PARTITION_SUBTYPE_APP_OTA_0 + i), NULL);
}
const esp_partition_t *catPart() {
  return esp_partition_find_first(ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, "ddcat");
}
bool slotFull(int i) {
  const esp_partition_t *p = slotPart(i);
  uint8_t magic = 0;
  esp_app_desc_t d;
  return p && esp_partition_read(p, 0, &magic, 1) == ESP_OK && magic == 0xE9 && esp_ota_get_partition_description(p, &d) == ESP_OK;
}
uint32_t slotRoom(int i) { const esp_partition_t *p = slotPart(i); return p ? p->size : 0; }
void catalogRead() {
  const esp_partition_t *cp = catPart();
  if (!cp || esp_partition_read(cp, 0, catalog, sizeof(catalog)) != ESP_OK || memcmp(catalog, "DDCAT1", 6) != 0) {
    memset(catalog, 0, sizeof(catalog));
    memcpy(catalog, "DDCAT1", 6);
  }
  char nm[17];
  int k = 0;
  while (k < 16 && catalog[8 + k] >= 32 && catalog[8 + k] <= 126) { nm[k] = toupper(catalog[8 + k]); k++; }
  while (k > 0 && nm[k - 1] == ' ') k--;
  nm[k] = 0;
  strcpy(owner, k ? nm : "DICK");
}
void catalogName(int slot, const char *name) {
  const esp_partition_t *cp = catPart();
  if (!cp) return;
  memset(catalog + 32 + slot * 32, 0, 32);
  for (int k = 0; k < 31 && name[k]; k++) catalog[32 + slot * 32 + k] = nameCh(name[k]);
  if (esp_partition_erase_range(cp, 0, 4096) == ESP_OK) esp_partition_write(cp, 0, catalog, sizeof(catalog));
}
// marks which slots hold games that are safe on the card, so the site can send more than fit at once
void catalogMarks() {
  bool changed = false;
  uint8_t want[NSLOT] = { 0 };
  for (int i = 0; i < nGames; i++) if (games[i].slot >= 0 && cardIn && games[i].where != 255) want[games[i].slot] = 'C';
  for (int i = 0; i < NSLOT; i++) if (catalog[32 + i * 32 + 31] != want[i]) { catalog[32 + i * 32 + 31] = want[i]; changed = true; }
  const esp_partition_t *cp = catPart();
  if (changed && cp && esp_partition_erase_range(cp, 0, 4096) == ESP_OK) esp_partition_write(cp, 0, catalog, sizeof(catalog));
}
void slotTouch(int s) {
  uint32_t top = 0;
  for (int i = 0; i < NSLOT; i++) top = max(top, slotUsed[i]);
  slotUsed[s] = top + 1;
  prefs.putBytes("used", slotUsed, sizeof(slotUsed));
}

// ---------- memory card ----------
bool mounted = false;
void cardStart() {
  if (mounted && SD.exists("/")) return;
  SD.end();
  mounted = SD.begin(PIN_SD_CS, SPI, 20000000, "/sd", 5, false);
  if (!mounted) { SD.end(); mounted = SD.begin(PIN_SD_CS, SPI, 4000000, "/sd", 5, false); }
}
void cardPath(const Game &g, char *out, size_t cap) {
  if (g.where == 0) snprintf(out, cap, "/sd/games/%s.bin", g.name);
  else if (g.where == 1) snprintf(out, cap, "/sd/games/%c/%s.bin", nameCh(g.name[0]), g.name);
  else snprintf(out, cap, "/sd/%s.bin", g.name);
}

DIR *dir = nullptr;
int scanPart = 0;       // 0 the top of the card, 1 /games, 2 and up the letter folders
char letters[40];
int nLetters = 0, slotGames = 0;

void hostScanBegin() {
  if (dir) { closedir(dir); dir = nullptr; }
  nGames = 0;
  nLetters = 0;
  scanPart = 0;
  catalogRead();
  for (int i = 0; i < NSLOT; i++) {
    if (!slotFull(i)) continue;
    Game &g = games[nGames++];
    memset(&g, 0, sizeof(g));
    g.where = 255;
    g.slot = i;
    for (int k = 0; k < 31 && catalog[32 + i * 32 + k] >= 32 && catalog[32 + i * 32 + k] <= 126; k++) g.name[k] = toupper(catalog[32 + i * 32 + k]);
    if (!g.name[0]) snprintf(g.name, sizeof(g.name), "GAME %d", i + 1);
  }
  slotGames = nGames;
  cardStart();
  cardIn = mounted;
}

void scanFile(const char *fn, uint8_t where) {
  int n = strlen(fn);
  if (fn[0] == '.' || n < 5 || n > 35 || strcasecmp(fn + n - 4, ".bin") != 0) return;
  char nm[32];
  memcpy(nm, fn, n - 4);
  nm[n - 4] = 0;
  if (where == 1 && nameCh(nm[0]) != letters[scanPart - 2]) return;
  for (int i = 0; i < slotGames; i++) if (nameCmp(games[i].name, nm) == 0) {
    strcpy(games[i].name, nm);
    games[i].where = where;
    return;
  }
  if (nGames >= gameRoom) return;
  Game &g = games[nGames++];
  memset(&g, 0, sizeof(g));
  strcpy(g.name, nm);
  g.where = where;
  g.slot = -1;
}

void scanFinish() {
  sortGames();
  int n = 0;
  for (int i = 0; i < nGames; i++) if (!n || nameCmp(games[n - 1].name, games[i].name) != 0) games[n++] = games[i];
  nGames = n;
  static uint32_t fav[64];
  size_t have = prefs.getBytes("fav", fav, sizeof(fav)) / 4;
  uint32_t last = prefs.getUInt("last", 0);
  for (int i = 0; i < nGames; i++) {
    uint32_t h = nameHash(games[i].name);
    for (size_t k = 0; k < have; k++) if (fav[k] == h) games[i].fav = 1;
    if (h == last) homeSel = i;
  }
  catalogMarks();
}

bool hostScanStep() {
  if (!cardIn) { scanFinish(); return true; }
  if (!dir) {
    char p[24];
    if (scanPart == 0) strcpy(p, "/sd");
    else if (scanPart == 1) strcpy(p, "/sd/games");
    else if (scanPart - 2 < nLetters) snprintf(p, sizeof(p), "/sd/games/%c", letters[scanPart - 2]);
    else { scanFinish(); return true; }
    dir = opendir(p);
    if (!dir) { scanPart++; return false; }
  }
  uint32_t t0 = millis();
  while (millis() - t0 < 25) {
    struct dirent *e = readdir(dir);
    if (!e) { closedir(dir); dir = nullptr; scanPart++; break; }
    if (e->d_type == DT_DIR) {
      if (scanPart == 1 && e->d_name[0] && !e->d_name[1] && nLetters < 40) letters[nLetters++] = nameCh(e->d_name[0]);
    } else scanFile(e->d_name, scanPart == 0 ? 2 : scanPart == 1 ? 0 : 1);
  }
  return false;
}

// ---------- card to slot ----------
uint8_t buf[4096];
FILE *loadF = nullptr;
esp_ota_handle_t ota = 0;
uint32_t loadDone = 0, loadSize = 0;
int loadGame = -1, loadSlot = -1;
const char *hostError() { return err; }

void loadDrop() {
  if (loadF) { fclose(loadF); loadF = nullptr; }
  if (ota) { esp_ota_abort(ota); ota = 0; }
  if (loadSlot >= 0) {  // leave the slot empty instead of half a game
    const esp_partition_t *p = slotPart(loadSlot);
    if (p) esp_partition_erase_range(p, 0, 4096);
    catalogName(loadSlot, "");
    if (loadGame >= 0) games[loadGame].slot = -1;
  }
}

int hostLoadBegin(int gi) {
  Game &g = games[gi];
  loadGame = gi;
  loadSlot = -1;
  if (g.where == 255) {
    if (g.slot >= 0) return 2;
    err = "That game is not on the deck anymore.";
    return 0;
  }
  char path[64];
  cardPath(g, path, sizeof(path));
  struct stat st;
  loadF = stat(path, &st) == 0 ? fopen(path, "rb") : nullptr;
  if (!loadF) {
    if (g.slot >= 0) return 2;   // the copy on the deck still plays
    err = "The card will not open that game.";
    return 0;
  }
  loadSize = st.st_size;
  static uint8_t head[sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t) + sizeof(esp_app_desc_t)];
  const esp_image_header_t *ih = (const esp_image_header_t *)head;
  const esp_app_desc_t *ad = (const esp_app_desc_t *)(head + sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t));
  err = "";
  if (fread(head, 1, sizeof(head), loadF) != sizeof(head) || ih->magic != ESP_IMAGE_HEADER_MAGIC || ad->magic_word != ESP_APP_DESC_MAGIC_WORD) err = "That file is not a Dick Deck game.";
  else if (ih->chip_id != ESP_CHIP_ID_ESP32C6) err = "That game was made for a different board.";
  else if (loadSize > slotRoom(NSLOT - 1)) err = "That game is too big. First time for everything.";
  if (err[0]) { fclose(loadF); loadF = nullptr; return 0; }

  if (g.slot >= 0) {
    esp_app_desc_t have;
    if (esp_ota_get_partition_description(slotPart(g.slot), &have) == ESP_OK && memcmp(have.app_elf_sha256, ad->app_elf_sha256, 32) == 0) {
      fclose(loadF);
      loadF = nullptr;
      return 2;
    }
  }
  // its own slot, or an empty one, or the one played longest ago whose game is also on the card
  // small games stay out of the big slot unless nothing else is open
  int pick = g.slot >= 0 && slotRoom(g.slot) >= loadSize ? g.slot : -1;
  if (pick < 0) {
    int holder[NSLOT];
    for (int i = 0; i < NSLOT; i++) holder[i] = -1;
    for (int i = 0; i < nGames; i++) if (games[i].slot >= 0) holder[games[i].slot] = i;
    for (int i = 0; i < NSLOT && pick < 0; i++) if (holder[i] < 0 && slotRoom(i) >= loadSize) pick = i;
    if (pick < 0) for (int i = 0; i < NSLOT; i++) if (holder[i] >= 0 && slotRoom(i) >= loadSize && games[holder[i]].where != 255 && (pick < 0 || slotRoom(i) < slotRoom(pick) || (slotRoom(i) == slotRoom(pick) && slotUsed[i] < slotUsed[pick]))) pick = i;
    if (pick < 0) {
      err = "The deck is full of games that are not on the card. Use Stuff the card first.";
      fclose(loadF);
      loadF = nullptr;
      return 0;
    }
    if (holder[pick] >= 0) games[holder[pick]].slot = -1;
  }
  loadSlot = pick;
  rewind(loadF);
  if (esp_ota_begin(slotPart(pick), OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) {
    ota = 0;
    err = "The deck would not take it.";
    loadDrop();
    return 0;
  }
  loadDone = 0;
  return 1;
}

int hostLoadStep() {
  for (int k = 0; k < 2 && loadDone < loadSize; k++) {
    size_t n = fread(buf, 1, min((uint32_t)sizeof(buf), loadSize - loadDone), loadF);
    if (n == 0) { err = "The card stopped halfway."; loadDrop(); return -1; }
    if (esp_ota_write(ota, buf, n) != ESP_OK) { err = "The deck stopped halfway."; loadDrop(); return -1; }
    loadDone += n;
  }
  if (loadDone < loadSize) return (int)((uint64_t)loadDone * 990 / loadSize);
  fclose(loadF);
  loadF = nullptr;
  esp_err_t r = esp_ota_end(ota);
  ota = 0;
  if (r != ESP_OK) { err = "The file on the card is broken."; loadDrop(); return -1; }
  games[loadGame].slot = loadSlot;
  catalogName(loadSlot, games[loadGame].name);
  catalogMarks();
  return 1000;
}

// ---------- paid games ----------
// A paid game carries the tag DDPAID1:<gumroad product id># (see deck_paid.h). It only starts when Key Ring
// has saved a license for that product in NVS namespace ddlic, under k plus the FNV-1a hash of the product id.
bool paidProduct(const esp_partition_t *p, char *pid, size_t cap) {
  static const char tag[] = "DDPAID1:";
  const size_t tl = sizeof(tag) - 1;
  static uint8_t chunk[4096 + 64];
  size_t keep = 0;
  for (uint32_t at = 0; at < p->size; at += 4096) {
    if (esp_partition_read(p, at, chunk + keep, 4096) != ESP_OK) return false;
    size_t n = keep + 4096;
    for (size_t i = 0; i + tl <= n; i++) {
      if (chunk[i] != 'D' || memcmp(chunk + i, tag, tl) != 0) continue;
      size_t k = 0, j = i + tl;
      if (j + 48 > n && at + 4096 < p->size) break;   // tag cut off at the chunk edge, finish it next round
      while (j < n && chunk[j] != '#' && chunk[j] >= 32 && chunk[j] <= 126 && k + 1 < cap) pid[k++] = chunk[j++];
      pid[k] = 0;
      return j < n && chunk[j] == '#' && k > 0;
    }
    if (at == 0) { const esp_image_header_t *ih = (const esp_image_header_t *)chunk; if (ih->magic != ESP_IMAGE_HEADER_MAGIC) return false; }
    keep = 64;
    memmove(chunk, chunk + n - keep, keep);
  }
  return false;
}
bool paidUnlocked(const char *pid) {
  uint32_t h = 2166136261u;
  for (const char *c = pid; *c; c++) { h ^= (uint8_t)*c; h *= 16777619u; }
  char k[12];
  snprintf(k, sizeof(k), "k%08lx", (unsigned long)h);
  Preferences lic;
  if (!lic.begin("ddlic", true)) return false;
  bool ok = lic.getString(k, "").length() > 0;
  lic.end();
  return ok;
}

void hostBoot(int gi) {
  int s = games[gi].slot;
  char pid[48];
  if (s >= 0 && slotPart(s) && paidProduct(slotPart(s), pid, sizeof(pid)) && !paidUnlocked(pid)) {
    note("Locked game", "Unlock it with Key Ring on the Dick Deck site.", S_HOME);
    return;
  }
  if (s >= 0 && slotPart(s) && esp_ota_set_boot_partition(slotPart(s)) == ESP_OK) {
    slotTouch(s);
    prefs.putBool("playing", true);
    prefs.end();
    delay(60);
    ESP.restart();
  }
  note("It won't start", "Send that game to the deck again.", S_HOME);
}

// ---------- slot to card ----------
int stashList[NSLOT], stashN = 0, stashAt = 0;
uint32_t stashLen = 0, stashDone = 0;
FILE *stashF = nullptr;
char stashTmp[64], stashEnd[64];

int hostStashBegin() {
  if (stashF) { fclose(stashF); stashF = nullptr; }
  stashN = stashAt = 0;
  for (int i = 0; i < nGames; i++) if (games[i].slot >= 0 && games[i].where == 255) stashList[stashN++] = i;
  return stashN;
}
int hostStashStep() {
  if (stashAt >= stashN) return 1000;
  Game &g = games[stashList[stashAt]];
  const esp_partition_t *p = slotPart(g.slot);
  if (!stashF) {
    esp_partition_pos_t pos = { p->address, p->size };
    esp_image_metadata_t meta;
    if (esp_image_get_metadata(&pos, &meta) != ESP_OK) { err = "One of the games on the deck is broken."; return -1; }
    stashLen = meta.image_len;
    stashDone = 0;
    for (char *c = g.name; *c; c++) if (strchr("\\/:*?\"<>|", *c)) *c = ' ';
    char L = nameCh(g.name[0]);
    if (!isalnum((unsigned char)L)) { err = "A game name has to start with a letter or a number."; return -1; }
    mkdir("/sd/games", 0777);
    snprintf(stashTmp, sizeof(stashTmp), "/sd/games/%c", L);
    mkdir(stashTmp, 0777);
    snprintf(stashTmp, sizeof(stashTmp), "/sd/games/%c/copying.tmp", L);
    snprintf(stashEnd, sizeof(stashEnd), "/sd/games/%c/%s.bin", L, g.name);
    stashF = fopen(stashTmp, "wb");
    if (!stashF) { err = "The card will not take it. It may be full or locked."; return -1; }
  }
  for (int k = 0; k < 4 && stashDone < stashLen; k++) {
    uint32_t n = min((uint32_t)sizeof(buf), stashLen - stashDone);
    if (esp_partition_read(p, stashDone, buf, n) != ESP_OK || fwrite(buf, 1, n, stashF) != n) {
      fclose(stashF);
      stashF = nullptr;
      remove(stashTmp);
      err = "The card stopped halfway.";
      return -1;
    }
    stashDone += n;
  }
  if (stashDone >= stashLen) {
    bool ok = fclose(stashF) == 0;
    stashF = nullptr;
    remove(stashEnd);
    if (!ok || rename(stashTmp, stashEnd) != 0) { err = "The card would not finish the copy."; return -1; }
    g.where = 1;
    catalogMarks();
    stashAt++;
    stashDone = 0;
    if (stashAt >= stashN) return 1000;
  }
  return (int)((stashAt * 1000 + (stashLen ? (uint64_t)stashDone * 1000 / stashLen : 0)) / stashN);
}

// ---------- settings ----------
void hostLight(int level) {
  static const uint8_t L[4] = { 45, 100, 170, 255 };
  analogWrite(PIN_BL, L[level & 3]);
}
void hostSave() {
  static uint32_t fav[64];
  int n = 0;
  for (int i = 0; i < nGames && n < 64; i++) if (games[i].fav) fav[n++] = nameHash(games[i].name);
  if (n) prefs.putBytes("fav", fav, n * 4); else prefs.remove("fav");
  prefs.putUInt("last", nGames ? nameHash(games[homeSel].name) : 0);
  prefs.putUInt("joke", jokeCounter);
  prefs.putInt("light", brightness);
}

// ---------- main ----------
void setup() {
  Serial.begin(115200);
  // screen and memory card share one set of wires, so both go through the same SPI driver
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  pinMode(PIN_CS, OUTPUT);
  digitalWrite(PIN_CS, HIGH);
  SPI.begin(PIN_SCK, PIN_MISO, PIN_MOSI, -1);
  bus = new Arduino_HWSPI(PIN_DC, PIN_CS, PIN_SCK, PIN_MOSI, PIN_MISO, &SPI, true);
  panel = new Arduino_ST7789(bus, PIN_RST, 0, false, DW, DH, 34, 0, 34, 0);
  panel->begin(40000000);
  jd9853Init();
  panel->setRotation(0);
  cv = new Arduino_Canvas(DW, DH, panel);
  cv->begin(GFX_SKIP_OUTPUT_BEGIN);
  // room for the game list, always leaving 56 KB free for the card and the copying
  gameRoom = MAX_GAMES;
  while (gameRoom > 200 && (sizeof(Game) * gameRoom + 57344 > ESP.getFreeHeap() || sizeof(Game) * gameRoom > ESP.getMaxAllocHeap())) gameRoom -= 100;
  games = (Game *)malloc(sizeof(Game) * gameRoom);

  // every boot lands back here unless a game is picked
  const esp_partition_t *fac = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
  if (fac && esp_ota_get_boot_partition() != fac) esp_ota_set_boot_partition(fac);

  prefs.begin("dickdeck", false);
  bool quick = prefs.getBool("playing", false);
  if (quick) prefs.putBool("playing", false);
  brightness = constrain(prefs.getInt("light", 3), 0, 3);
  jokeCounter = prefs.getUInt("joke", 0);
  prefs.getBytes("used", slotUsed, sizeof(slotUsed));
  catalogRead();
  launcherInit((px *)cv->getFramebuffer(), esp_random(), quick);
  launcherFrame(millis(), false, 0, 0);
  cv->flush();
  hostLight(brightness);
  touchInit();
  Serial.println("DICKDECK " LAUNCHER_VERSION);
  Serial.printf("ROOM %d FREE %u\n", gameRoom, (unsigned)ESP.getFreeHeap());
}

uint32_t lastFrame = 0, lastCard = 0;
void loop() {
  uint32_t now = millis();
  if (now - lastFrame < 25) { delay(1); return; }
  lastFrame = now;
  touchRead();
  launcherFrame(now, touchDown, touchX, touchY);
  cv->flush();
  delay(1);
  // notice when the card is pulled out
  if (cardIn && scene == S_HOME && !wiping && !touchDown && now - lastCard > 1500) {
    lastCard = now;
    if (!SD.exists("/")) {
      delay(20);
      if (!SD.exists("/")) { mounted = cardIn = false; launcherCardGone(); }
    }
  }
}
