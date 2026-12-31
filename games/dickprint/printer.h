// PURPLE EDIT
// Talks to a Kodak Mini 2 Retro (P210R) over Bluetooth Low Energy, with no phone and no Kodak app.
// The printer's messages were worked out by Matthew Petty, github.com/matthew-petty/kodak-p210r-print (MIT license).
//
// Service 9877e0cb. First characteristic takes the picture, second one is a 16 byte status that gets read over and over.
//   Start:  length (3 bytes, big end first), 0, 0, 0, copies, 0, 0, 0
//   Data:   offset (3 bytes), count (2 bytes), then up to 200 bytes of the JPEG, about 20 ms apart
//   Status: [1] printing, [2] color pass 0 to 3, [3] trouble, [6][7] heat (wait at 55), [10] printed, [11] asked for
// Kodak also sold this printer with the older Bluetooth. Those never show up here, and this chip has no radio for them.
#pragma once
#include <Arduino.h>

enum { P_LOOK, P_JOIN, P_HOT, P_SEND, P_START, P_PASS, P_DONE, P_FAIL };
bool uiTick(int step, int value);        // redraws the print screen; false when CANCEL was tapped
static const char *pWhy = "";            // why it failed
static const char *pWhat = "";           // what to do about it
static bool pMaybe = false;              // the picture had already gone over, so a card may still come out

#define P_MIN_LEN 33792
#define P_CHUNK 200

static bool pFail(const char *why, const char *what) { pWhy = why; pWhat = what; return false; }

#ifdef __wasm__
// the emulator has no printer, so it plays one
static bool printerRun(FILE *f, uint32_t size, int copies) {
  for (int i = 0; i < 20; i++) { if (!uiTick(P_LOOK, 0)) return pFail("Stopped", "Nothing was printed."); delay(60); }
  uiTick(P_JOIN, 0); delay(500);
  for (int i = 0; i <= 100; i += 4) { if (!uiTick(P_SEND, i * 10)) return pFail("Stopped", "Nothing was printed."); delay(60); }
  for (int c = 0; c < copies; c++) for (int p = 0; p < 4; p++) for (int i = 0; i < 20; i++) { uiTick(P_PASS, c * 4 + p); delay(60); }
  return true;
}
#else
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"

// the board core gives Bluetooth's memory away at power on unless something claims it
extern "C" bool bleInUse(void) { return true; }

static volatile bool bSynced, bFound, bJoined, bLost, bSvc, bStep;
static volatile int bErr;
static ble_addr_t bAddr;
static volatile uint16_t bConn = BLE_HS_CONN_HANDLE_NONE, bS0, bS1, bTx, bRx;
static uint8_t bStat[16];
// the ids, last byte first the way the radio sends them
#define KID(n) BLE_UUID128_INIT(0x67, 0x69, 0x3b, 0xd8, 0x10, 0xac, 0x0b, 0xa5, 0x60, 0x48, 0xd5, 0xa4, n, 0xe0, 0x77, 0x98)
static const ble_uuid128_t K_SVC = KID(0xcb), K_TX = KID(0xcc), K_RX = KID(0xcd);

static void bOnSync() { bSynced = true; }
static void bHost(void *) { nimble_port_run(); nimble_port_freertos_deinit(); }
static int bGap(struct ble_gap_event *ev, void *) {
  if (ev->type == BLE_GAP_EVENT_DISC && !bFound) {
    struct ble_hs_adv_fields f;
    memset(&f, 0, sizeof(f));
    if (ble_hs_adv_parse_fields(&f, ev->disc.data, ev->disc.length_data) != 0 || !f.name) return 0;
    if ((f.name_len >= 13 && memcmp(f.name, "Kodak Instant", 13) == 0) || (f.name_len >= 8 && memcmp(f.name, "Prinics-", 8) == 0)) {
      bAddr = ev->disc.addr;
      bFound = true;
    }
  } else if (ev->type == BLE_GAP_EVENT_CONNECT) {
    bErr = ev->connect.status;
    if (ev->connect.status == 0) { bConn = ev->connect.conn_handle; bJoined = true; }
    bStep = true;
  } else if (ev->type == BLE_GAP_EVENT_DISCONNECT) {
    bConn = BLE_HS_CONN_HANDLE_NONE;
    bLost = true;
  }
  return 0;
}
static int bOnMtu(uint16_t, const struct ble_gatt_error *e, uint16_t, void *) { bErr = e->status; bStep = true; return 0; }
static int bOnSvc(uint16_t, const struct ble_gatt_error *e, const struct ble_gatt_svc *s, void *) {
  if (e->status == 0 && s) { bS0 = s->start_handle; bS1 = s->end_handle; bSvc = true; }
  else { bErr = e->status == BLE_HS_EDONE ? 0 : e->status; bStep = true; }
  return 0;
}
static int bOnChr(uint16_t, const struct ble_gatt_error *e, const struct ble_gatt_chr *c, void *) {
  if (e->status == 0 && c) {
    if (ble_uuid_cmp(&c->uuid.u, &K_TX.u) == 0) bTx = c->val_handle;
    if (ble_uuid_cmp(&c->uuid.u, &K_RX.u) == 0) bRx = c->val_handle;
  } else { bErr = e->status == BLE_HS_EDONE ? 0 : e->status; bStep = true; }
  return 0;
}
static int bOnRead(uint16_t, const struct ble_gatt_error *e, struct ble_gatt_attr *a, void *) {
  int err = e->status;
  if (!err) {
    if (a && a->om && OS_MBUF_PKTLEN(a->om) >= 12) os_mbuf_copydata(a->om, 0, min((int)OS_MBUF_PKTLEN(a->om), 16), bStat);
    else err = BLE_HS_EBADDATA;
  }
  bErr = err;
  bStep = true;
  return 0;
}
// waits for the radio's answer while the screen keeps moving
static bool bWait(uint32_t ms, int step, int value) {
  uint32_t t = millis();
  while (!bStep && !bLost && millis() - t < ms) { uiTick(step, value); delay(5); }
  return bStep && !bErr && !bLost;
}
static bool bRead(int step, int value) {
  bStep = false;
  if (ble_gattc_read(bConn, bRx, bOnRead, nullptr) != 0) return false;
  return bWait(4000, step, value);
}
static bool bWrite(const uint8_t *d, int n) {
  uint32_t t = millis();
  while (!bLost && millis() - t < 4000) {
    int rc = ble_gattc_write_no_rsp_flat(bConn, bTx, d, n);
    if (rc == 0) return true;
    if (rc != BLE_HS_ENOMEM && rc != BLE_HS_EBUSY && rc != BLE_HS_EAGAIN) return false;
    delay(10);   // the radio's outbox is full, let it drain
  }
  return false;
}
static const char *pTrouble(int s) {
  if (s == 6) return "Printer battery is low";
  if (s == 10) return "Printer is too hot";
  static char b[24];
  snprintf(b, sizeof(b), "Printer trouble %d", s);
  return b;
}

static bool pTalk(FILE *f, uint32_t size, int copies) {
  uint8_t own = BLE_OWN_ADDR_PUBLIC;
  ble_hs_id_infer_auto(0, &own);
  ble_att_set_preferred_mtu(256);
  struct ble_gap_disc_params dp;
  memset(&dp, 0, sizeof(dp));   // an active search, so printers send their names back
  if (ble_gap_disc(own, BLE_HS_FOREVER, &dp, bGap, nullptr) != 0) return pFail("Bluetooth did not start", "Press RESET and try again.");
  uint32_t t = millis();
  while (!bFound && millis() - t < 25000) {
    if (!uiTick(P_LOOK, 0)) { ble_gap_disc_cancel(); return pFail("Stopped", "Nothing was printed."); }
    delay(10);
  }
  ble_gap_disc_cancel();
  if (!bFound) return pFail("No printer found", "Turn it on and close the Kodak app. If it never shows up here, it has the older Bluetooth, which this board cannot use.");

  struct ble_gap_conn_params cp;
  memset(&cp, 0, sizeof(cp));
  cp.scan_itvl = cp.scan_window = 16;
  cp.itvl_min = 12; cp.itvl_max = 24;   // 15 to 30 ms
  cp.supervision_timeout = 500;
  for (int go = 0; go < 3 && !bJoined; go++) {
    bStep = bLost = false;
    if (ble_gap_connect(own, &bAddr, 8000, &cp, bGap, nullptr) == 0) bWait(9000, P_JOIN, 0);
    if (!bJoined) { ble_gap_conn_cancel(); delay(300); }
  }
  if (!bJoined) return pFail("The printer is busy", "Close the Kodak app on every phone, then try again.");
  bStep = false;
  if (ble_gattc_exchange_mtu(bConn, bOnMtu, nullptr) == 0) bWait(4000, P_JOIN, 0);
  bStep = false;
  if (ble_gattc_disc_svc_by_uuid(bConn, &K_SVC.u, bOnSvc, nullptr) != 0 || !bWait(6000, P_JOIN, 0) || !bSvc) return pFail("Wrong printer", "That one does not take cards the Mini 2 Retro way.");
  bStep = false;
  if (ble_gattc_disc_all_chrs(bConn, bS0, bS1, bOnChr, nullptr) != 0 || !bWait(6000, P_JOIN, 0) || !bTx || !bRx) return pFail("Wrong printer", "That one does not take cards the Mini 2 Retro way.");

  if (!bRead(P_JOIN, 0)) return pFail("The printer went quiet", "Turn it off and on, then try again.");
  if (bStat[1]) return pFail("The printer is busy", "Let it finish, then try again.");
  t = millis();
  while (((bStat[6] << 8) | bStat[7]) >= 55) {
    if (!uiTick(P_HOT, 0)) return pFail("Stopped", "Nothing was printed.");
    if (millis() - t > 180000) return pFail("Printer is too hot", "Let it cool down, then try again.");
    delay(20);
    static uint32_t last = 0;
    if (millis() - last > 1000) { last = millis(); if (!bRead(P_HOT, 0)) return pFail("The printer went quiet", "Turn it off and on, then try again."); }
  }

  uint32_t total = size < P_MIN_LEN ? P_MIN_LEN : size;   // short pictures are filled out with zeros
  int chunk = min(P_CHUNK, max(20, (int)ble_att_mtu(bConn) - 8));
  uint8_t p[5 + P_CHUNK];
  const uint8_t start[10] = { (uint8_t)(total >> 16), (uint8_t)(total >> 8), (uint8_t)total, 0, 0, 0, (uint8_t)copies, 0, 0, 0 };
  if (!bWrite(start, 10)) return pFail("The printer hung up", "Try again.");
  delay(200);
  for (uint32_t at = 0; at < total;) {
    int n = min((uint32_t)chunk, total - at);
    memset(p + 5, 0, n);
    if (at < size) {
      int want = min((uint32_t)n, size - at);
      if ((int)fread(p + 5, 1, want, f) != want) return pFail("The card file would not read", "Load that card again from the site.");
    }
    p[0] = at >> 16; p[1] = at >> 8; p[2] = at; p[3] = n >> 8; p[4] = n;
    if (!bWrite(p, 5 + n)) return pFail("The printer hung up", "Move it closer and try again.");
    uint32_t sent = millis();
    at += n;
    if (!uiTick(P_SEND, (uint64_t)at * 1000 / total)) return pFail("Stopped", "Turn the printer off and on before the next card.");
    int left = 20 - (int)(millis() - sent);   // any faster and the printer drops pieces
    delay(left > 1 ? left : 1);
  }

  pMaybe = true;
  bool busy = false;
  int quiet = 0, step = P_START, val = 0;
  t = millis();
  uint32_t limit = 60000 + 120000UL * copies;
  while (millis() - t < limit) {
    if (bRead(step, val)) {
      quiet = 0;
      if (bStat[1] == 1) { busy = true; if (bStat[2] < 4) { step = P_PASS; val = bStat[10] * 4 + bStat[2]; } }
      if (busy && !bStat[1] && bStat[11] && bStat[10] >= bStat[11]) return true;
      if (busy && !bStat[1] && bStat[3]) return pFail(pTrouble(bStat[3]), "Fix the printer, then try again.");
      if (!busy && bStat[3] && millis() - t > 5000) return pFail(pTrouble(bStat[3]), "Fix the printer, then try again.");
      if (!busy && millis() - t > 40000) return pFail("The printer never started", "Check the paper, turn it off and on, then try again.");
    } else if (bLost || ++quiet > 5) return pFail("Lost the printer", "The card may still come out. Look before printing another.");
    for (uint32_t w = millis(); millis() - w < 600;) { uiTick(step, val); delay(10); }
  }
  return pFail("The printer took too long", "The card may still come out. Look before printing another.");
}

static bool printerRun(FILE *f, uint32_t size, int copies) {
  bSynced = bFound = bJoined = bLost = bSvc = bStep = false;
  bErr = 0; bTx = bRx = bS0 = bS1 = 0;
  bConn = BLE_HS_CONN_HANDLE_NONE;
  pMaybe = false;
  uiTick(P_LOOK, 0);
  if (nimble_port_init() != ESP_OK) return pFail("Bluetooth did not start", "Press RESET and try again.");
  ble_hs_cfg.sync_cb = bOnSync;
  nimble_port_freertos_init(bHost);
  uint32_t t = millis();
  while (!bSynced && millis() - t < 4000) { uiTick(P_LOOK, 0); delay(5); }
  bool ok = bSynced ? pTalk(f, size, copies) : pFail("Bluetooth did not start", "Press RESET and try again.");
  if (bConn != BLE_HS_CONN_HANDLE_NONE) {
    ble_gap_terminate(bConn, BLE_ERR_REM_USER_CONN_TERM);
    for (t = millis(); bConn != BLE_HS_CONN_HANDLE_NONE && millis() - t < 1500;) delay(10);
  }
  if (nimble_port_stop() == 0) nimble_port_deinit();
  return ok;
}
#endif
