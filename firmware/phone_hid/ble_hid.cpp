// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#include "ble_hid.h"
#include "ble_link.h"
#include "logbuf.h"
#include "usb_id.h"
#include "src/hid/ble_hid_target.h"
#include "src/hid/hid_reports.h"
#include <NimBLEDevice.h>
#include <NimBLEHIDDevice.h>
#include "nimble/nimble/host/include/host/ble_hs.h"
#include "USBHIDKeyboard.h"
#include "tusb.h"

static NimBLEHIDDevice *hidDevice;
static NimBLECharacteristic *inputs[4];
static BleHidTarget target;
static unsigned lastGeneration;
static bool failed, releasePending;
static uint8_t mouseButtons, keys[8];
static uint32_t batteryAt, lastReportAt;
static volatile uint32_t reportsSent, reportsFailed, reportsWaited, reportMaxMs;

static bool isAndroidProfile = false;
static bool absMouse = false;
static int inputCount = 3;
static uint16_t absX = 0, absY = 0;
static bool penMode = true;

void ble_hid_set_profile(HidTarget t, bool absOn) {
  isAndroidProfile = (t == HID_TARGET_ANDROID);
  absMouse = isAndroidProfile ? true : absOn;
  inputCount = isAndroidProfile ? 4 : 3;
  penMode = isAndroidProfile;
}

bool ble_hid_is_android() { return isAndroidProfile; }
bool ble_hid_absolute() { return absMouse; }

static size_t pointerReportSize() {
  if (isAndroidProfile) return 5;
  return absMouse ? 6 : 5;
}

static void resetReports() {
  uint8_t zero[8] = {};
  inputs[0]->setValue(zero, pointerReportSize());
  inputs[1]->setValue(zero, 8);
  inputs[2]->setValue(zero, 2);
  if (inputCount > 3 && inputs[3]) inputs[3]->setValue(zero, 5);
}

class HidSubscription : public NimBLECharacteristicCallbacks {
  void onSubscribe(NimBLECharacteristic *c, NimBLEConnInfo &info, uint16_t sub) override {
    board_log("hid: input %u notify %s", (unsigned)c->getHandle(), sub & 1 ? "on" : "off");
    if (c == inputs[0]) ble_hid_subscribe(info.getConnHandle(), sub & 1);
  }
};
static HidSubscription hidSubscription;

void ble_hid_begin(NimBLEServer *server) {
  auto *hid = new NimBLEHIDDevice(server);
  hidDevice = hid;

  static uint8_t relMap[] = {
    TUD_HID_REPORT_DESC_MOUSE(HID_REPORT_ID(1)),
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(2)),
    TUD_HID_REPORT_DESC_CONSUMER(HID_REPORT_ID(3))
  };
  static uint8_t absMap[] = {
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01,
    0x85, 0x01,
    0x09, 0x01, 0xA1, 0x00,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x03,
    0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x03, 0x81, 0x02,
    0x95, 0x05, 0x81, 0x03,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31,
    0x15, 0x00, 0x26, 0xFF, 0x7F, 0x35, 0x00, 0x46, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x02, 0x81, 0x02,
    0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x35, 0x00, 0x45, 0x00, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06,
    0xC0, 0xC0,
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(2)),
    TUD_HID_REPORT_DESC_CONSUMER(HID_REPORT_ID(3))
  };
  static uint8_t androidMap[] = {
    // Report 1: Digitizer Pen (tip switch, in range, X/Y 0..32767)
    0x05, 0x0D, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x01,
    0x09, 0x20, 0xA1, 0x00,
    0x09, 0x42, 0x09, 0x32, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x02, 0x81, 0x02,
    0x95, 0x06, 0x81, 0x03,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x15, 0x00, 0x26, 0xFF, 0x7F, 0x35, 0x00, 0x46, 0xFF, 0x7F,
    0x75, 0x10, 0x95, 0x02, 0x81, 0x02,
    0xC0, 0xC0,
    // Report 4: Relative Mouse fallback
    TUD_HID_REPORT_DESC_MOUSE(HID_REPORT_ID(4)),
    // Report 2: Keyboard, Report 3: Consumer
    TUD_HID_REPORT_DESC_KEYBOARD(HID_REPORT_ID(2)),
    TUD_HID_REPORT_DESC_CONSUMER(HID_REPORT_ID(3))
  };

  if (isAndroidProfile) hid->setReportMap(androidMap, sizeof androidMap);
  else if (absMouse) hid->setReportMap(absMap, sizeof absMap);
  else hid->setReportMap(relMap, sizeof relMap);

  hid->setManufacturer(PHONE_HID_USB_MANUFACTURER);
  hid->setPnp(2, PHONE_HID_USB_VID, PHONE_HID_USB_PID, 0x0101);
  hid->setHidInfo(0, 3);

  if (isAndroidProfile) {
    // Created pointer first, mouse second: Android 6 subscribes only the first three input reports.
    static const int order[] = {0, 3, 1, 2};
    for (int i : order) inputs[i] = hid->getInputReport(i + 1);
  } else {
    for (int i = 0; i < 3; i++) inputs[i] = hid->getInputReport(i + 1);
    inputs[3] = nullptr;
  }

  resetReports();
  for (int i = 0; i < inputCount; i++) inputs[i]->setCallbacks(&hidSubscription);
  hid->getOutputReport(2)->setValue(uint8_t(0));
  hid->setBatteryLevel(0);
  batteryAt = millis();
}

void ble_hid_disconnected(uint16_t handle) { target.disconnect(handle); }
uint32_t ble_hid_session() { return target.session(); }
uint16_t ble_hid_service_handle() { return hidDevice ? hidDevice->getHidService()->getHandle() : 0; }

void ble_hid_claim(uint16_t handle, bool subscribed) {
  if (target.subscribe(handle, ble_hid_trusted(handle), subscribed)) resetReports();
}

bool ble_hid_allows(int handle) {
  return handle >= 0 && target.allows(handle, ble_hid_trusted(handle));
}

bool ble_hid_ready() {
  return ble_hid_trusted(BleHidTarget::peer(target.session()));
}

bool ble_hid_command_begin(uint32_t session) {
  if (session != target.session()) return false;
  failed = false;
  if (lastGeneration != session) {
    mouseButtons = 0;
    memset(keys, 0, sizeof keys);
    releasePending = false;
    lastGeneration = session;
  }
  return true;
}

bool ble_hid_command_ok() {
  if (failed) releasePending = true;
  return !failed;
}

static void send(int input, const void *data, size_t size) {
  if (failed || input < 0 || input >= inputCount || !inputs[input]) return;
  int handle = BleHidTarget::peer(lastGeneration);
  uint32_t start = millis();
  for (;;) {
    if (handle < 0 || target.session() != lastGeneration || !ble_hid_ready()) {
      failed = releasePending = true;
      reportsFailed++;
      return;
    }
    os_mbuf *packet = ble_hs_mbuf_from_flat(data, size);
    int rc = packet ? ble_gatts_notify_custom(handle, inputs[input]->getHandle(), packet) : BLE_HS_ENOMEM;
    if (rc == 0) {
      lastReportAt = millis();
      uint32_t took = lastReportAt - start;
      reportsSent++;
      if (took) reportsWaited++;
      if (took > reportMaxMs) reportMaxMs = took;
      return;
    }
    if (rc != BLE_HS_ENOMEM || millis() - start >= 100) {
      failed = releasePending = true;
      reportsFailed++;
      return;
    }
    vTaskDelay(1);
  }
}

void ble_hid_diag(uint32_t *sent, uint32_t *failedReports, uint32_t *waited, uint32_t *maxMs) {
  *sent = reportsSent;
  *failedReports = reportsFailed;
  *waited = reportsWaited;
  *maxMs = reportMaxMs;
  reportMaxMs = 0;
}

void ble_hid_poll(bool timedHold) {
  uint32_t now = millis();
  if (hidDevice && now - batteryAt >= 30000) {
    hidDevice->setBatteryLevel(0, true);
    batteryAt = now;
  }
  if (ble_hid_ready() && (releasePending || (!timedHold && mouseButtons && now - lastReportAt >= 5000))) {
    if (!ble_hid_command_begin(lastGeneration)) return;
    uint8_t zero[8] = {};
    if (isAndroidProfile) {
      send(0, zero, 5);
      send(1, zero, 8);
      send(2, zero, 2);
      send(3, zero, 5);
    } else {
      uint8_t up[6];
      hid_build_abs_mouse_report(up, 0, absX, absY, 0);
      if (absMouse) send(0, up, sizeof up);
      else send(0, zero, 5);
      send(1, zero, 8);
      send(2, zero, 2);
    }
    if (!failed) {
      mouseButtons = 0;
      memset(keys, 0, sizeof keys);
      releasePending = false;
    } else {
      releasePending = true;
    }
  }
}

static void sendIosAbs(int8_t wheel) {
  uint8_t r[6];
  hid_build_abs_mouse_report(r, mouseButtons, absX, absY, wheel);
  send(0, r, sizeof r);
}

static void sendAndroidPen() {
  uint8_t r[5];
  hid_build_pen_report(r, mouseButtons != 0, absX, absY);
  send(0, r, sizeof r);
}

static void sendRelMouse(int inputIdx, int8_t x, int8_t y, int8_t wheel, int8_t pan) {
  uint8_t r[5];
  hid_build_rel_mouse_report(r, mouseButtons, x, y, wheel, pan);
  send(inputIdx, r, sizeof r);
}

void BleHidMouse::move(int8_t x, int8_t y, int8_t wheel, int8_t pan) {
  if (isAndroidProfile) {
    penMode = false;
    sendRelMouse(3, x, y, wheel, pan);
    return;
  }
  if (!absMouse) {
    sendRelMouse(0, x, y, wheel, pan);
    return;
  }
  if (x || y) {
    absX = hid_abs_step_rel(absX, x);
    absY = hid_abs_step_rel(absY, y);
  }
  sendIosAbs(wheel);
}

void BleHidMouse::moveTo(long x, long y) {
  absX = hid_clamp_abs(x);
  absY = hid_clamp_abs(y);
  if (isAndroidProfile) {
    penMode = true;
    if (mouseButtons) sendAndroidPen();
    return;
  }
  sendIosAbs(0);
}

void BleHidMouse::glideTo(long x, long y, int step, int ms) {
  uint16_t tx = hid_clamp_abs(x);
  uint16_t ty = hid_clamp_abs(y);
  uint16_t x0 = absX, y0 = absY;
  long n = hid_glide_steps(x0, y0, tx, ty, step);
  for (long i = 1; i <= n && !failed; i++) {
    moveTo(hid_glide_point(x0, tx, i, n), hid_glide_point(y0, ty, i, n));
    delay(ms);
  }
}

bool BleHidMouse::held() const { return mouseButtons != 0; }

void BleHidMouse::press(uint8_t buttons) {
  mouseButtons |= buttons;
  if (isAndroidProfile) {
    if (penMode) sendAndroidPen();
    else sendRelMouse(3, 0, 0, 0, 0);
  } else {
    move(0, 0);
  }
}

void BleHidMouse::release(uint8_t buttons) {
  mouseButtons &= ~buttons;
  if (isAndroidProfile) {
    if (penMode) sendAndroidPen();
    else sendRelMouse(3, 0, 0, 0, 0);
  } else {
    move(0, 0);
  }
}

void BleHidKeyboard::press(uint8_t key) {
  if (!hid_key_press(keys, key, KeyboardLayout_en_US)) {
    failed = true;
    return;
  }
  send(1, keys, sizeof keys);
}

void BleHidKeyboard::releaseAll() {
  memset(keys, 0, sizeof keys);
  send(1, keys, sizeof keys);
}

size_t BleHidKeyboard::write(uint8_t value) {
  if (value >= 128) {
    failed = true;
    return 0;
  }
  press(value);
  if (failed) return 0;
  delay(8);
  releaseAll();
  delay(8);
  return 1;
}

void BleHidConsumer::press(uint16_t usage) {
  uint8_t r[2];
  hid_build_consumer_report(r, usage);
  send(2, r, sizeof r);
}

void BleHidConsumer::release() { press(0); }
