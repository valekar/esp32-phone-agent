// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#include "ble_link.h"
#include "ble_hid.h"
#include "hid_mode.h"
#include "logbuf.h"
#include "src/hid/ble_hid_target.h"
#include <atomic>
#include <esp_heap_caps.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include "nimble/nimble/host/include/host/ble_hs.h"

static_assert(MYNEWT_VAL(MSYS_1_BLOCK_COUNT) == 64 && MYNEWT_VAL(MSYS_1_BLOCK_SIZE) == 320,
              "nimble_cfg.h not applied: build with firmware/flash.sh");
static_assert(MYNEWT_VAL(MSYS_2_BLOCK_COUNT) == 0 && MYNEWT_VAL(BLE_TRANSPORT_ACL_FROM_LL_COUNT) == 24, "nimble_cfg.h");
static_assert(MYNEWT_VAL(BLE_STORE_MAX_BONDS) == 8, "nimble_cfg.h: bond slots");
static_assert(MYNEWT_VAL(BLE_ATT_PREFERRED_MTU) == 517 && MYNEWT_VAL(BLE_HS_LOG_LVL) == 5, "nimble_cfg.h");
static_assert(MYNEWT_VAL(BLE_MAX_CONNECTIONS) == 5 && !MYNEWT_VAL(BLE_ROLE_OBSERVER), "nimble_cfg.h: handles");
static_assert(!MYNEWT_VAL(BLE_EXT_ADV), "nimble_cfg.h: one legacy advertising set");

#define UUID(s) "6e400001-a9e8-4b1b-9c39-6d6f8a3c" s
const size_t CMD_MAX = 512;
const size_t TEXT_MAX = 514;
const uint32_t REPLY_TIMEOUT_MS = 3000;
const uint32_t STATUS_TIMEOUT_MS = 500;
const int MAX_PEERS = 2;
const uint32_t PAIR_WINDOW_MS = 3 * 60 * 1000;
const uint32_t APP_IDLE_MS = 10000;

enum { CH_REPLY, CH_STATUS, CH_VIDEO, CH_COUNT };

struct Command {
  uint32_t hidSession;
  char origin;
  uint32_t recv;
  char line[CMD_MAX - 1];
};

struct Text {
  uint16_t len;
  char s[TEXT_MAX];
};

static NimBLEServer *server;
static NimBLECharacteristic *chars[CH_COUNT], *netChar;
static QueueHandle_t cmdQueue, replyQueue;
static SemaphoreHandle_t statusLock;
static Text statusText;
static bool statusDirty;
static volatile int peers[MAX_PEERS] = {-1, -1};
static volatile bool subscribed[MAX_PEERS][CH_COUNT];
static std::atomic<int> trustedPhone[MAX_PEERS] = {-1, -1};
static bool hidSubscribed[MAX_PEERS];
static volatile uint32_t appSeenMs;
static uint32_t pairOpened;
static NimBLEAddress known[8];
static int knownCount;
static NimBLEAddress phones[8];
static int phoneCount;
static bool popStale;

static bool appWorks(const String &line) {
  int sp = line.indexOf(' ');
  String cmd = sp < 0 ? line : line.substring(sp + 1);
  return cmd != "ping" && !cmd.startsWith("log ") && cmd != "move 1 0" && cmd != "move -1 0";
}

static bool isKnown(const NimBLEAddress &a) {
  for (int i = 0; i < knownCount; i++) if (known[i] == a) return true;
  return false;
}

static bool encrypted(int h) {
  ble_gap_conn_desc d;
  return h >= 0 && ble_gap_conn_find(h, &d) == 0 && d.sec_state.encrypted;
}

static bool appLink(int handle) {
  if (hid_ble()) return ble_hid_allows(handle);
  return encrypted(handle);
}

static int slotOf(int h) {
  for (int i = 0; i < MAX_PEERS; i++) if (peers[i] == h) return i;
  return -1;
}

static int slotFor(int h) {
  int i = slotOf(h);
  if (i < 0 && (i = slotOf(-1)) >= 0) {
    for (int c = 0; c < CH_COUNT; c++) subscribed[i][c] = false;
    peers[i] = h;
  }
  return i;
}

static bool isPhone(const NimBLEAddress &a) {
  for (int i = 0; i < phoneCount; i++) if (phones[i] == a) return true;
  return false;
}

static void savePhones() {
  ble_addr_t raw[8];
  for (int i = 0; i < phoneCount; i++) raw[i] = *phones[i].getBase();
  Preferences p;
  p.begin("blephone", false);
  if (phoneCount) p.putBytes("a", raw, phoneCount * sizeof *raw);
  else p.remove("a");
  p.end();
}

static void loadPhones() {
  ble_addr_t raw[8];
  Preferences p;
  p.begin("blephone", true);
  size_t n = p.getBytesLength("a") / sizeof *raw;
  if (n > 8 || p.getBytes("a", raw, n * sizeof *raw) != n * sizeof *raw) n = 0;
  p.end();
  for (phoneCount = 0; phoneCount < int(n); phoneCount++) phones[phoneCount] = NimBLEAddress(raw[phoneCount]);
}

bool ble_hid_trusted(int handle) {
  ble_gap_conn_desc link;
  if (handle < 0 || ble_gap_conn_find(handle, &link) != 0 || !link.sec_state.bonded || !link.sec_state.encrypted) {
    return false;
  }
  if (phoneCount && !isPhone(NimBLEAddress(link.peer_id_addr))) return false;
  for (const auto &phone : trustedPhone) if (phone.load() == handle) return true;
  return false;
}

static void notePhone(int slot) {
  int h = peers[slot];
  ble_gap_conn_desc d;
  if (h < 0 || !(subscribed[slot][CH_REPLY] || subscribed[slot][CH_STATUS]) || ble_gap_conn_find(h, &d) != 0 ||
      !d.sec_state.bonded || !d.sec_state.encrypted) return;
  NimBLEAddress a(d.peer_id_addr);
  if (isPhone(a)) return;
  if (phoneCount == 8) memmove(phones, phones + 1, --phoneCount * sizeof *phones);
  phones[phoneCount++] = a;
  savePhones();
  board_log("ble: conn %d: trusted phone saved (%d known)", h, phoneCount);
  int owner = BleHidTarget::peer(ble_hid_session());
  if (owner >= 0 && owner != h && !ble_hid_trusted(owner)) server->disconnect(owner);
  ble_hid_claim(h, hidSubscribed[slot]);
}

void ble_hid_subscribe(uint16_t handle, bool on) {
  int slot = on ? slotFor(handle) : slotOf(handle);
  if (slot < 0) return;
  hidSubscribed[slot] = on;
  if (on) ble_hid_claim(handle, true);
  else ble_hid_disconnected(handle);
}

static int peerCount() {
  int n = 0;
  for (int i = 0; i < MAX_PEERS; i++) n += (peers[i] >= 0);
  return n;
}

static int indexOf(NimBLECharacteristic *c) {
  for (int i = 0; i < CH_COUNT; i++) if (chars[i] == c) return i;
  return -1;
}

static bool anySubscribed(int ch) {
  for (int i = 0; i < MAX_PEERS; i++) if (peers[i] >= 0 && subscribed[i][ch]) return true;
  return false;
}

static void advertise() {
  if (peerCount() >= MAX_PEERS) return;
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  if (!adv->isAdvertising()) adv->start();
}

static void tuneLink(uint16_t h) {
  server->setDataLen(h, 251);
  server->updateConnParams(h, 12, 12, 0, 400);
}

class ServerCb : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *s, NimBLEConnInfo &ci) override {
    int i = slotFor(ci.getConnHandle());
    if (i < 0) { s->disconnect(ci.getConnHandle()); return; }
    tuneLink(ci.getConnHandle());
    advertise();
  }
  void onDisconnect(NimBLEServer *, NimBLEConnInfo &ci, int) override {
    int i = slotOf(ci.getConnHandle());
    if (i >= 0) {
      trustedPhone[i] = -1;
      hidSubscribed[i] = false;
      ble_hid_disconnected(ci.getConnHandle());
      for (int c = 0; c < CH_COUNT; c++) subscribed[i][c] = false;
      peers[i] = -1;
      for (int j = 0; j < MAX_PEERS; j++) {
        if (peers[j] >= 0 && hidSubscribed[j]) ble_hid_claim(peers[j], true);
      }
    }
    advertise();
  }
  void onAuthenticationComplete(NimBLEConnInfo &ci) override {
    if (!ci.isEncrypted()) return;
    NimBLEAddress a = ci.getIdAddress();
    if (!isKnown(a)) {
      if (millis() - pairOpened >= PAIR_WINDOW_MS || knownCount >= 8) {
        NimBLEDevice::deleteBond(a);
        server->disconnect(ci.getConnHandle());
        return;
      }
      known[knownCount++] = a;
    }
    if (hid_mode_changed()) {
      board_log("ble: conn %u: service-changed indication sent", ci.getConnHandle());
      server->sendServiceChangedIndication();
      hid_mode_told();
    }
    int slot = hid_ble() ? slotFor(ci.getConnHandle()) : -1;
    if (slot >= 0) {
      trustedPhone[slot] = ci.getConnHandle();
      notePhone(slot);
      ble_hid_claim(ci.getConnHandle(), hidSubscribed[slot]);
    }
  }
};

class CharCb : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &ci) override {
    if (!ci.isEncrypted()) return;
    if (hid_ble() && !ble_hid_allows(ci.getConnHandle())) return;
    if (c == netChar) return;
    const NimBLEAttValue &raw = c->getValue();
    String v(raw.c_str(), raw.length());
    v.trim();
    if (appWorks(v)) appSeenMs = millis() | 1;
    ble_push_cmd(FROM_APP, v.c_str(), v.length());
  }
  void onRead(NimBLECharacteristic *c, NimBLEConnInfo &ci) override {
    if (hid_ble() && !ble_hid_allows(ci.getConnHandle())) {
      c->setValue("{}");
      return;
    }
    if (c == chars[CH_STATUS]) {
      xSemaphoreTake(statusLock, portMAX_DELAY);
      c->setValue(reinterpret_cast<const uint8_t *>(statusText.s), statusText.len);
      xSemaphoreGive(statusLock);
      return;
    }
    if (c == netChar) {
      static const char netNone[] = "{\"mode\":\"none\",\"ip\":\"\"}";
      c->setValue((const uint8_t *)netNone, sizeof(netNone) - 1);
    }
  }
  void onSubscribe(NimBLECharacteristic *c, NimBLEConnInfo &ci, uint16_t sub) override {
    int i = indexOf(c), p = (sub & 1) ? slotFor(ci.getConnHandle()) : slotOf(ci.getConnHandle());
    if (i >= 0 && p >= 0) subscribed[p][i] = (sub & 1);
    if (hid_ble() && p >= 0 && (sub & 1) && (i == CH_REPLY || i == CH_STATUS)) notePhone(p);
  }
};

static CharCb charCb;

static bool notifyOne(int slot, int ch, const uint8_t *p, size_t n, uint32_t timeout_ms) {
  uint32_t start = millis();
  for (;;) {
    int h = peers[slot];
    if (h < 0 || !subscribed[slot][ch] || !appLink(h)) return false;
    os_mbuf *om = ble_hs_mbuf_from_flat(p, n);
    int rc = om ? ble_gatts_notify_custom(h, chars[ch]->getHandle(), om) : BLE_HS_ENOMEM;
    if (rc == 0) return true;
    if (rc != BLE_HS_ENOMEM || millis() - start > timeout_ms) return false;
    vTaskDelay(1);
  }
}

static void sendText(int ch, const Text &t, uint32_t timeout_ms) {
  size_t room = ble_mtu() - 3;
  if (ch == CH_STATUS && t.len > room) return;
  size_t n = t.len < room ? t.len : room;
  for (int i = 0; i < MAX_PEERS; i++) notifyOne(i, ch, (const uint8_t *)t.s, n, timeout_ms);
}

static void txTask(void *) {
  static Text t;
  for (;;) {
    if (xQueueReceive(replyQueue, &t, pdMS_TO_TICKS(20)) == pdTRUE) {
      sendText(CH_REPLY, t, REPLY_TIMEOUT_MS);
    }
    xSemaphoreTake(statusLock, portMAX_DELAY);
    bool due = statusDirty;
    if (due) t = statusText;
    statusDirty = false;
    xSemaphoreGive(statusLock);
    if (due) sendText(CH_STATUS, t, STATUS_TIMEOUT_MS);
    advertise();
  }
}

static QueueHandle_t psramQueue(UBaseType_t n, UBaseType_t size) {
  StaticQueue_t *q = (StaticQueue_t *)heap_caps_malloc(sizeof(StaticQueue_t), MALLOC_CAP_INTERNAL);
  uint8_t *buf = (uint8_t *)heap_caps_malloc(n * size, MALLOC_CAP_SPIRAM);
  if (q && buf) return xQueueCreateStatic(n, size, buf, q);
  free(q);
  free(buf);
  return xQueueCreate(n, size);
}

void ble_begin(const String &name) {
  cmdQueue = psramQueue(6, sizeof(Command));
  replyQueue = psramQueue(8, sizeof(Text));
  statusLock = xSemaphoreCreateMutex();

  NimBLEDevice::init(name.c_str());
  NimBLEDevice::setMTU(517);
  NimBLEDevice::setPower(9);
  NimBLEDevice::setDefaultPhy(BLE_GAP_LE_PHY_1M_MASK, BLE_GAP_LE_PHY_1M_MASK);
  NimBLEDevice::setSecurityAuth(true, false, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_NO_INPUT_OUTPUT);
  NimBLEDevice::setSecurityInitKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);
  NimBLEDevice::setSecurityRespKey(BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID);

  pairOpened = millis();
  for (int i = 0; i < NimBLEDevice::getNumBonds() && knownCount < 8; i++) {
    known[knownCount++] = NimBLEDevice::getBondedAddress(i);
  }
  loadPhones();

  server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCb());
  NimBLEService *svc = server->createService(UUID("0000"));
  NimBLECharacteristic *cmd = svc->createCharacteristic(UUID("0001"), NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR |
                                                                      NIMBLE_PROPERTY::WRITE_ENC);
  chars[CH_REPLY] = svc->createCharacteristic(UUID("0002"), NIMBLE_PROPERTY::NOTIFY);
  chars[CH_STATUS] = svc->createCharacteristic(UUID("0003"), NIMBLE_PROPERTY::NOTIFY | NIMBLE_PROPERTY::READ |
                                                                 NIMBLE_PROPERTY::READ_ENC);
  chars[CH_VIDEO] = svc->createCharacteristic(UUID("0004"), NIMBLE_PROPERTY::NOTIFY);
  netChar = svc->createCharacteristic(UUID("0005"), NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::READ_ENC);

  cmd->setCallbacks(&charCb);
  netChar->setCallbacks(&charCb);
  for (auto *c : chars) c->setCallbacks(&charCb);

  if (hid_ble()) ble_hid_begin(server);  // Registered last so app service handles stay invariant.
  server->start();

  NimBLEAdvertisementData advData, scanData;
  advData.setFlags(BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP);
  advData.setCompleteServices(NimBLEUUID(UUID("0000")));
  if (hid_ble()) {
    advData.addServiceUUID(NimBLEUUID(uint16_t(0x1812)));
    advData.addServiceUUID(NimBLEUUID(uint16_t(0x180f)));
    advData.setAppearance(0x03c2);
  }
  scanData.setName(name.c_str());
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->setAdvertisementData(advData);
  adv->setScanResponseData(scanData);
  adv->start();

  xTaskCreatePinnedToCore(txTask, "ble_tx", 4096, NULL, 3, NULL, 1);
}

bool ble_connected() { return peerCount() > 0; }

bool ble_app_connected() {
  for (int i = 0; i < MAX_PEERS; i++) if (appLink(peers[i])) return true;
  return false;
}

bool ble_app_active() { return appSeenMs && millis() - appSeenMs < APP_IDLE_MS && ble_app_connected(); }

void ble_push_cmd(char origin, const char *line, size_t n) {
  Command cmd{};
  cmd.origin = origin;
  cmd.hidSession = ble_hid_session();
  if (!n) return;
  cmd.recv = millis();
  memcpy(cmd.line, line, n < sizeof(cmd.line) - 1 ? n : sizeof(cmd.line) - 1);
  xQueueSend(cmdQueue, &cmd, 0);
}

bool ble_cmd_stale() { return popStale; }

bool ble_pop_cmd(String &line, char &origin, uint32_t wait_ms, uint32_t *recv) {
  Command cmd;
  if (xQueueReceive(cmdQueue, &cmd, pdMS_TO_TICKS(wait_ms)) != pdTRUE) return false;
  popStale = hid_ble() ? !ble_hid_command_begin(cmd.hidSession) : false;
  origin = cmd.origin;
  if (recv) *recv = cmd.recv;
  line = cmd.line;
  return true;
}

void ble_reply(const String &line, char) {
  if (!anySubscribed(CH_REPLY)) return;
  Text t;
  t.len = line.length() < TEXT_MAX ? line.length() : TEXT_MAX;
  memcpy(t.s, line.c_str(), t.len);
  xQueueSend(replyQueue, &t, pdMS_TO_TICKS(200));
}

void ble_status(const String &json) {
  chars[CH_STATUS]->setValue((const uint8_t *)json.c_str(), json.length());
  xSemaphoreTake(statusLock, portMAX_DELAY);
  statusText.len = json.length() < TEXT_MAX ? json.length() : TEXT_MAX;
  memcpy(statusText.s, json.c_str(), statusText.len);
  if (anySubscribed(CH_STATUS)) statusDirty = true;
  xSemaphoreGive(statusLock);
}

uint16_t ble_mtu() {
  uint16_t mtu = 0;
  for (int i = 0; i < MAX_PEERS; i++) {
    int h = peers[i];
    uint16_t m = appLink(h) ? server->getPeerMTU(h) : 0;
    if (m && (!mtu || m < mtu)) mtu = m;
  }
  return mtu ? mtu : 23;
}

uint8_t ble_phy() {
  uint8_t tx = 1, rx = 1;
  int h = peers[0] >= 0 ? peers[0] : peers[1];
  if (h >= 0) ble_gap_read_le_phy(h, &tx, &rx);
  return tx == BLE_GAP_LE_PHY_2M ? 2 : 1;
}

int ble_peers() { return peerCount(); }

void ble_unpair() {
  for (auto &phone : trustedPhone) phone = -1;
  phoneCount = 0;
  savePhones();
  NimBLEDevice::deleteAllBonds();
  ble_store_clear();
  knownCount = 0;
  pairOpened = millis();
  for (int i = 0; i < MAX_PEERS; i++) {
    if (peers[i] >= 0) server->disconnect(peers[i]);
  }
  advertise();
}
