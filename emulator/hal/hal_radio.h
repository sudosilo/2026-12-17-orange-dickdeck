// ORANGE PHONE EDIT
// Pretend radios: a made up neighborhood of Wi-Fi, Bluetooth and Zigbee for Air Hunt, bulbs for Room Glow,
// and a Wi-Fi that never joins for Key Ring.
#pragma once
#include <Arduino.h>
// ---------- Wi-Fi scanning ----------
struct wifi_init_config_t { int x; };
#define WIFI_INIT_CONFIG_DEFAULT() wifi_init_config_t{ 0 }
enum { WIFI_AUTH_OPEN, WIFI_STORAGE_RAM, WIFI_MODE_STA, WIFI_SCAN_TYPE_ACTIVE };
struct wifi_scan_config_t { bool show_hidden; int scan_type; struct { struct { int min, max; } active; } scan_time; };
struct wifi_ap_record_t { uint8_t bssid[6]; uint8_t ssid[33]; uint8_t primary; int8_t rssi; int authmode; };
inline int esp_event_loop_create_default() { return 0; }
inline int nvs_flash_init() { return 0; }
inline int nvs_flash_erase() { return 0; }
inline int esp_wifi_init(wifi_init_config_t *) { return 0; }
inline int esp_wifi_set_storage(int) { return 0; }
inline int esp_wifi_set_mode(int) { return 0; }
inline int esp_wifi_start() { return 0; }
inline int esp_wifi_stop() { return 0; }
inline int esp_wifi_deinit() { return 0; }
inline int esp_wifi_scan_start(wifi_scan_config_t *, bool) { hal_delay(1800); return 0; }
int esp_wifi_scan_get_ap_records(uint16_t *n, wifi_ap_record_t *r);
#define WIFI_PS_NONE 0
#define WIFI_SECOND_CHAN_NONE 0
#define WIFI_IF_STA 0
#define ESP_MAC_WIFI_STA 0
inline int esp_wifi_set_ps(int) { return 0; }
inline int esp_wifi_set_channel(uint8_t, int) { return 0; }
inline int esp_read_mac(uint8_t *m, int) { uint32_t i = hal_chip_id(); m[0] = 2; m[1] = m[2] = 0; m[3] = i >> 16; m[4] = i >> 8; m[5] = i; return 0; }
// ---------- ESP-NOW ----------
struct esp_now_recv_info_t { uint8_t *src_addr, *des_addr; };
struct esp_now_peer_info_t { uint8_t peer_addr[6]; uint8_t channel; int ifidx; bool encrypt; };
int esp_now_register_recv_cb(void (*cb)(const esp_now_recv_info_t *, const uint8_t *, int));
inline int esp_now_init() { return 0; }
inline int esp_now_add_peer(const esp_now_peer_info_t *) { return 0; }
inline int esp_now_send(const uint8_t *, const uint8_t *d, size_t n) { hal_air_out(d, (int)n); return 0; }
uint32_t esp_rom_crc32_le(uint32_t c, const uint8_t *d, uint32_t n);
// ---------- Bluetooth ----------
#define BLE_GAP_EVENT_DISC 7
#define BLE_GAP_EVENT_DISC_COMPLETE 8
#define BLE_OWN_ADDR_PUBLIC 0
struct ble_addr_t { uint8_t type, val[6]; };
struct ble_gap_event { int type; struct { const uint8_t *data; uint8_t length_data; ble_addr_t addr; int8_t rssi; } disc; };
struct ble_hs_adv_fields { const uint8_t *name; uint8_t name_len; const uint8_t *mfg_data; uint8_t mfg_data_len; };
struct ble_gap_disc_params { uint8_t passive, filter_duplicates; };
struct ble_hs_cfg_t { void (*sync_cb)(); void (*reset_cb)(int); };
extern ble_hs_cfg_t ble_hs_cfg;
int ble_hs_adv_parse_fields(ble_hs_adv_fields *, const uint8_t *, uint8_t);
int ble_gap_disc(uint8_t, int32_t, const ble_gap_disc_params *, int (*)(ble_gap_event *, void *), void *);
inline int ble_hs_id_infer_auto(int, uint8_t *) { return 0; }
inline int nimble_port_init() { return 0; }
inline void nimble_port_freertos_init(void (*)(void *)) { if (ble_hs_cfg.sync_cb) ble_hs_cfg.sync_cb(); }
inline void nimble_port_freertos_deinit() {}
inline void nimble_port_run() {}
inline int nimble_port_stop() { return 0; }
inline int nimble_port_deinit() { return 0; }
// ---------- 802.15.4 ----------
struct esp_ieee802154_frame_info_t { uint8_t channel; int8_t rssi; };
extern "C" void esp_ieee802154_receive_done(uint8_t *, esp_ieee802154_frame_info_t *) __attribute__((weak));
inline int esp_ieee802154_enable() { return 0; }
inline int esp_ieee802154_disable() { return 0; }
inline int esp_ieee802154_set_promiscuous(bool) { return 0; }
inline int esp_ieee802154_set_rx_when_idle(bool) { return 0; }
int esp_ieee802154_set_channel(uint8_t);
int esp_ieee802154_receive();
inline int esp_ieee802154_receive_handle_done(const uint8_t *) { return 0; }
// ---------- Zigbee bulbs ----------
#define ZIGBEE_COORDINATOR 0
struct zb_device_params_t { int id; };
class ZigbeeColorDimmerSwitch {
 public:
  ZigbeeColorDimmerSwitch(int) {}
  void setManufacturerAndModel(const char *, const char *) {}
  void allowMultipleBinding(bool) {}
  bool bound() { return hal_bulbs(0, 0, 0, 0) > 0; }
  std::list<zb_device_params_t *> getBoundDevices() { return std::list<zb_device_params_t *>(hal_bulbs(0, 0, 0, 0), nullptr); }
  bool setLightColor(uint8_t r, uint8_t g, uint8_t b) { hal_bulbs(1, r, g, b); return true; }
  bool lightOn() { hal_bulbs(2, 1, 0, 0); return true; }
  bool lightOff() { hal_bulbs(2, 0, 0, 0); return true; }
  bool setLightLevel(uint8_t l) { hal_bulbs(3, l, 0, 0); return true; }
};
struct ZigbeeCore {
  bool role(int) { return true; }
  void addEndpoint(void *) {}
  bool begin() { return true; }
  void openNetwork(int s) { hal_bulbs(4, s, 0, 0); }
  void factoryReset(bool) { hal_bulbs(5, 0, 0, 0); hal_restart(); }
};
extern ZigbeeCore Zigbee;
// ---------- Wi-Fi for Key Ring ----------
#define WL_CONNECTED 3
#define WIFI_STA 1
struct WiFiClass { int status() { return 6; } void mode(int) {} void begin(const char *, const char *) {} void disconnect() {} };
extern WiFiClass WiFi;
struct WiFiClientSecure { void setInsecure() {} };
struct HTTPClient { void setTimeout(int) {} bool begin(WiFiClientSecure &, const char *) { return false; } void addHeader(const char *, const char *) {} int POST(const String &) { return -1; } String getString() { return ""; } void end() {} };
