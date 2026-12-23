// ORANGE PHONE EDIT
// The deck's insides, for the browser: pins, wires, flash layout, tasks.
#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <Wire.h>
#include <SD.h>
#include <esp_ota_ops.h>
#include <hal_radio.h>

// the few pieces of the C++ library the games lean on, so the rest of it stays out of every download
template class std::basic_string<char>;
void *operator new(size_t n) { return malloc(n ? n : 1); }
void *operator new[](size_t n) { return malloc(n ? n : 1); }
void operator delete(void *p) noexcept { free(p); }
void operator delete[](void *p) noexcept { free(p); }
void operator delete(void *p, size_t) noexcept { free(p); }
void operator delete[](void *p, size_t) noexcept { free(p); }
namespace std { inline namespace __1 { [[noreturn]] void __libcpp_verbose_abort(const char *, ...) { abort(); } } }
extern "C" void __cxa_pure_virtual() { abort(); }

void setup();
void loop();
HardwareSerial Serial;
EspClass ESP;
SPIClass SPI;
SDFS SD;
TwoWire Wire;
ZigbeeCore Zigbee;
WiFiClass WiFi;
ble_hs_cfg_t ble_hs_cfg;

#define EX(n) extern "C" __attribute__((export_name(#n), used, noinline))
EX(hal_alloc) void *hal_alloc(int n) { return aligned_alloc(16, (n + 15) & ~15); }
EX(hal_main) void hal_main() { setup(); for (;;) { loop(); hal_delay(0); } }
EX(hal_run) void hal_run(void (*fn)(void *), void *arg) { fn(arg); }

// ---------- pins ----------
static void (*touchIsr)() = nullptr;
EX(hal_irq) void hal_irq() { if (touchIsr) touchIsr(); }
void pinMode(int, int) {}
int digitalRead(int p) { return hal_pin(p); }
int analogRead(int) { return 0; }
void digitalWrite(int p, int v) { if (p == 23) hal_light(v ? 255 : 0); }
void analogWrite(int p, int v) { if (p == 23) hal_light(v); }
void attachInterrupt(int p, void (*f)(), int) { if (p == 21) touchIsr = f; }
void detachInterrupt(int p) { if (p == 21) touchIsr = nullptr; }
static uint32_t seed = 0;
void randomSeed(unsigned long s) { seed = s | 1; }
static uint32_t rnd() { if (!seed) return hal_random(); seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return seed; }
long random(long hi) { return hi <= 0 ? 0 : (long)(rnd() % (uint32_t)hi); }
long random(long lo, long hi) { return hi <= lo ? lo : lo + random(hi - lo); }

// ---------- screen, 172 by 320 over a 40 MHz wire ----------
static uint16_t screen[172 * 320];
void Arduino_ST7789::writePixelPreclipped(int16_t x, int16_t y, uint16_t c) { screen[y * 172 + x] = c; hal_present(screen); }
void Arduino_ST7789::draw16bitRGBBitmap(int16_t x, int16_t y, uint16_t *d, int16_t w, int16_t h) {
  for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) {
    int px = x + i, py = y + j;
    if (px >= 0 && py >= 0 && px < 172 && py < 320) screen[py * 172 + px] = d[j * w + i];
  }
  hal_spend(w * h * 16 / 40000.0);
  hal_present(screen);
}

// ---------- touch chip and motion sensor ----------
static uint8_t imuRegs[128];
size_t TwoWire::write(uint8_t v) {
  if (sent++ == 0) reg = v;
  else if (addr == 0x6B) { imuRegs[reg & 127] = v; reg++; }
  return 1;
}
int TwoWire::endTransmission(bool) { return addr == 0x63 || addr == 0x6B ? 0 : 2; }
size_t TwoWire::requestFrom(uint16_t a, size_t n, bool) {
  at = have = 0;
  if (n > sizeof rx || (a != 0x63 && a != 0x6B)) return 0;
  memset(rx, 0, sizeof rx);
  if (a == 0x63) hal_touch(rx);
  else {
    uint8_t r[128];
    memcpy(r, imuRegs, sizeof r);
    r[0] = 0x05;
    float g[3];
    hal_imu(g);
    float lsb = 16384 >> ((imuRegs[3] >> 4) & 3);
    for (int i = 0; i < 3; i++) { int v = constrain((int)(g[i] * lsb), -32768, 32767); r[0x35 + i * 2] = v; r[0x36 + i * 2] = v >> 8; }
    for (size_t i = 0; i < n; i++) rx[i] = r[(reg + i) & 127];
  }
  have = n;
  return n;
}

// ---------- flash, laid out like partitions.csv ----------
static const esp_partition_t FACTORY = { ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, 0x10000, 0xC0000, "factory" };
static const esp_partition_t DDCAT = { ESP_PARTITION_TYPE_DATA, (esp_partition_subtype_t)0x40, 0xD0000, 0x10000, "ddcat" };
static esp_partition_t slots[12];
static const esp_partition_t *slotOf(int i) {
  if (i < 0 || i > 11) return &FACTORY;
  slots[i] = { ESP_PARTITION_TYPE_APP, (esp_partition_subtype_t)(0x10 + i), 0xE0000u + i * 0x80000u, i == 11 ? 0x180000u : 0x80000u, "" };
  snprintf(slots[i].label, 17, "ota_%d", i);
  return &slots[i];
}
const esp_partition_t *esp_partition_find_first(esp_partition_type_t t, esp_partition_subtype_t s, const char *) {
  if (t == ESP_PARTITION_TYPE_DATA) return s == 0x40 ? &DDCAT : nullptr;
  if (s == 0) return &FACTORY;
  return s >= 0x10 && s < 0x10 + 12 ? slotOf(s - 0x10) : nullptr;
}
const esp_partition_t *esp_ota_get_running_partition() { return slotOf(hal_boot_get(1)); }
const esp_partition_t *esp_ota_get_boot_partition() { return slotOf(hal_boot_get(0)); }
esp_err_t esp_ota_set_boot_partition(const esp_partition_t *p) { hal_boot_set(p == &FACTORY ? -1 : p->subtype - 0x10); return ESP_OK; }
esp_err_t esp_ota_get_partition_description(const esp_partition_t *p, esp_app_desc_t *d) { hal_flash_read(p->address + 32, d, sizeof *d); return d->magic_word == ESP_APP_DESC_MAGIC_WORD ? ESP_OK : ESP_FAIL; }
esp_err_t esp_image_get_metadata(const esp_partition_pos_t *p, esp_image_metadata_t *m) {
  esp_app_desc_t d;
  hal_flash_read(p->offset + 32, &d, sizeof d);
  if (d.magic_word != ESP_APP_DESC_MAGIC_WORD) return ESP_FAIL;
  m->image_len = d.reserv1[0];
  return ESP_OK;
}
static const esp_partition_t *otaP = nullptr;
static uint32_t otaAt = 0;
esp_err_t esp_ota_begin(const esp_partition_t *p, size_t, esp_ota_handle_t *h) { otaP = p; otaAt = 0; *h = 1; hal_flash_erase(p->address, p->size); return ESP_OK; }
esp_err_t esp_ota_write(esp_ota_handle_t, const void *d, size_t n) { if (otaAt + n > otaP->size) return ESP_FAIL; hal_flash_write(otaP->address + otaAt, d, n); otaAt += n; hal_spend(n / 200.0); return ESP_OK; }
esp_err_t esp_ota_end(esp_ota_handle_t) { return ESP_OK; }
esp_err_t esp_ota_abort(esp_ota_handle_t) { return ESP_OK; }

// ---------- pretend radios ----------
static const char *const NETS[] = { "HomeNet Guest", "Cactus Cafe", "NETGEAR42", "Mountain View Lodge", "xfinitywifi", "Purple Dragon", "Garage Printer", "River Station", "TP-LINK_5G", "Sunset Motel Lobby", "Fast Turtle", "Kitchen Speaker", "linksys", "Desert Star Pool", "Secret Pizza", "Starlink Cabin" };
int esp_wifi_scan_get_ap_records(uint16_t *n, wifi_ap_record_t *r) {
  int k = 0;
  for (int i = 0; i < 16 && k < *n; i++) {
    if (hal_random() % 3 == 0) continue;
    memset(&r[k], 0, sizeof r[k]);
    uint8_t mac[6] = { 2, 0xDD, 0, 0, 0, (uint8_t)i };
    memcpy(r[k].bssid, mac, 6);
    strcpy((char *)r[k].ssid, NETS[i]);
    r[k].primary = 1 + i % 11;
    r[k].rssi = -40 - (int)(hal_random() % 45);
    r[k].authmode = i % 4 ? 3 : 0;
    k++;
  }
  *n = k;
  return 0;
}
uint32_t esp_rom_crc32_le(uint32_t c, const uint8_t *d, uint32_t n) { c = ~c; while (n--) { c ^= *d++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & -(c & 1)); } return ~c; }
static const struct { const char *name; uint16_t co; } BLES[] = { { "Tiny Speaker", 0x009E }, { "", 0x004C }, { "Trail Watch", 0x0087 }, { "Bedroom Lamp", 0x02E5 }, { "", 0x0006 }, { "Game Pad", 0x012D }, { "Heart Strap", 0x006B }, { "", 0x0075 } };
static int (*bleCb)(ble_gap_event *, void *) = nullptr;
static void bleScan(void *) {
  for (int k = 0; k < 24; k++) {
    int i = hal_random() % 8;
    ble_gap_event e;
    memset(&e, 0, sizeof e);
    e.type = BLE_GAP_EVENT_DISC;
    e.disc.data = (const uint8_t *)&BLES[i];
    e.disc.addr.val[5] = i;
    e.disc.addr.val[0] = 0xDD;
    e.disc.rssi = -45 - (int)(hal_random() % 40);
    bleCb(&e, nullptr);
    hal_delay(160);
  }
  ble_gap_event e;
  memset(&e, 0, sizeof e);
  e.type = BLE_GAP_EVENT_DISC_COMPLETE;
  bleCb(&e, nullptr);
}
int ble_gap_disc(uint8_t, int32_t, const ble_gap_disc_params *, int (*cb)(ble_gap_event *, void *), void *) { bleCb = cb; hal_task(bleScan, nullptr); return 0; }
int ble_hs_adv_parse_fields(ble_hs_adv_fields *f, const uint8_t *d, uint8_t) {
  int i = (int)((const char *)d - (const char *)BLES) / (int)sizeof BLES[0];
  f->name = (const uint8_t *)BLES[i].name;
  f->name_len = strlen(BLES[i].name);
  f->mfg_data = (const uint8_t *)&BLES[i].co;
  f->mfg_data_len = 2;
  return 0;
}
static void (*airCb)(const esp_now_recv_info_t *, const uint8_t *, int) = nullptr;
static void airTask(void *) {
  static uint8_t d[256];
  for (;;) {
    for (int n; (n = hal_air_in(d, sizeof d)) > 0;) { esp_now_recv_info_t i = { nullptr, nullptr }; airCb(&i, d, n); }
    hal_delay(2);
  }
}
int esp_now_register_recv_cb(void (*cb)(const esp_now_recv_info_t *, const uint8_t *, int)) { airCb = cb; hal_task(airTask, nullptr); return 0; }
static uint8_t zigCh = 11;
int esp_ieee802154_set_channel(uint8_t c) { zigCh = c; return 0; }
int esp_ieee802154_receive() {
  if (!esp_ieee802154_receive_done || (zigCh != 15 && zigCh != 20 && zigCh != 25)) return 0;
  int n = 1 + hal_random() % 5;
  for (int k = 0; k < n; k++) {
    // a data frame inside one network, Zigbee on 15 and 20, Thread on 25
    uint8_t f[16] = { 13, 0x41, 0x88, (uint8_t)k, (uint8_t)(0x10 + zigCh), 0xDD, 0, 0, 1, 0, (uint8_t)(zigCh == 25 ? 0x61 : 0x08), 0, 0, 0 };
    esp_ieee802154_frame_info_t info = { zigCh, (int8_t)(-50 - (int)(hal_random() % 30)) };
    esp_ieee802154_receive_done(f, &info);
  }
  return 0;
}
