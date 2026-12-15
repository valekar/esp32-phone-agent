// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#include "hid_dual.h"
#include "hid_mode.h"
#include "USBHIDMouse.h"
#include "USBHIDKeyboard.h"
#include "USBHIDConsumerControl.h"
#include "abs_mouse.h"
#include "src/hid/hid_target.h"
#include <new>
#include <nvs.h>
#include <nvs_flash.h>

static HidBootConfig bootCfgAtInit() {
  nvs_handle_t h;
  uint8_t rawTarget = 0, rawBle = 0, rawAbs = 0;
  bool absSaved = false;
  if (nvs_flash_init() != ESP_OK || nvs_open("hid", NVS_READONLY, &h) != ESP_OK) {
    return hid_resolve_boot(HID_TARGET_IOS, false, false, false);
  }
  nvs_get_u8(h, "target", &rawTarget);
  nvs_get_u8(h, "ble", &rawBle);
  absSaved = (nvs_get_u8(h, "abs", &rawAbs) == ESP_OK);
  nvs_close(h);
  HidTarget t = (rawTarget == (uint8_t)HID_TARGET_ANDROID) ? HID_TARGET_ANDROID : HID_TARGET_IOS;
  return hid_resolve_boot(t, rawBle == 1, absSaved, rawAbs == 1);
}

alignas(USBHIDMouse) static uint8_t relStore[sizeof(USBHIDMouse)];
alignas(AbsMouse) static uint8_t absStore[sizeof(AbsMouse)];
alignas(USBHIDKeyboard) static uint8_t kbdStore[sizeof(USBHIDKeyboard)];
alignas(USBHIDConsumerControl) static uint8_t ccStore[sizeof(USBHIDConsumerControl)];
static USBHIDMouse *relDev;
static AbsMouse *absDev;
static USBHIDKeyboard *usbKeyboardDev;
static USBHIDConsumerControl *usbConsumerDev;
static HidBootConfig preBootCfg;
static struct PickDevices {
  PickDevices() {
    preBootCfg = bootCfgAtInit();
    if (!preBootCfg.usb_hid) return;  // Serial-only USB in Android or iOS-BLE mode
    if (preBootCfg.abs_pointer) absDev = new (absStore) AbsMouse();
    else relDev = new (relStore) USBHIDMouse();
    usbKeyboardDev = new (kbdStore) USBHIDKeyboard();
    usbConsumerDev = new (ccStore) USBHIDConsumerControl();
  }
} pickDevices;

static USBHIDMouse *usbMouse;
static USBHIDKeyboard *usbKeyboard;
static USBHIDConsumerControl *usbConsumer;
static BleHidMouse bleMouse;
static BleHidKeyboard bleKeyboard;
static BleHidConsumer bleConsumer;

void hid_dual_begin() {
  if (relDev) relDev->begin();
  if (absDev) absDev->begin();
  if (usbKeyboardDev) usbKeyboardDev->begin();
  if (usbConsumerDev) usbConsumerDev->begin();
  ble_hid_set_profile(hid_target(), preBootCfg.abs_pointer);
  if (hid_ble() || !preBootCfg.usb_hid) return;
  usbMouse = relDev;
  usbKeyboard = usbKeyboardDev;
  usbConsumer = usbConsumerDev;
}

static bool usbInput() { return usbKeyboard != nullptr; }
bool hid_abs() { return preBootCfg.abs_pointer; }
bool hid_set_abs(bool on) { return hid_abs_save(on); }

void DualMouse::move(int8_t x, int8_t y, int8_t wheel, int8_t pan) {
  if (usbInput() && absDev) absDev->move(x, y, wheel, pan);
  else if (usbMouse) usbMouse->move(x, y, wheel, pan);
  else bleMouse.move(x, y, wheel, pan);
}
void DualMouse::press(uint8_t b) {
  if (usbInput() && absDev) absDev->press(b);
  else if (usbMouse) usbMouse->press(b);
  else bleMouse.press(b);
}
void DualMouse::release(uint8_t b) {
  if (usbInput() && absDev) absDev->release(b);
  else if (usbMouse) usbMouse->release(b);
  else bleMouse.release(b);
}
void DualMouse::moveTo(long x, long y) {
  if (usbInput()) { if (absDev) absDev->moveTo(x, y); }
  else bleMouse.moveTo(x, y);
}
void DualMouse::glideTo(long x, long y, int step, int ms) {
  if (usbInput()) { if (absDev) absDev->glideTo(x, y, step, ms); }
  else bleMouse.glideTo(x, y, step, ms);
}
bool DualMouse::held() const { return usbInput() ? absDev && absDev->held() : bleMouse.held(); }

size_t DualKeyboard::press(uint8_t k) {
  if (usbKeyboard) return usbKeyboard->press(k);
  bleKeyboard.press(k);
  return 1;
}
void DualKeyboard::releaseAll() {
  if (usbKeyboard) usbKeyboard->releaseAll();
  else bleKeyboard.releaseAll();
}
size_t DualKeyboard::write(uint8_t v) { return usbKeyboard ? usbKeyboard->write(v) : bleKeyboard.write(v); }

void DualConsumer::press(uint16_t u) {
  if (usbConsumer) usbConsumer->press(u);
  else bleConsumer.press(u);
}
void DualConsumer::release() {
  if (usbConsumer) usbConsumer->release();
  else bleConsumer.release();
}
