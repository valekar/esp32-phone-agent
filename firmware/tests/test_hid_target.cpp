// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#include "../phone_hid/src/hid/hid_target.h"
#include "../phone_hid/src/hid/ptr_mode.h"
#include <cassert>
#include <cstdio>

int main() {
  HidTarget t = HID_TARGET_ANDROID;
  assert(hid_target_parse("ios", &t) && t == HID_TARGET_IOS);
  assert(hid_target_parse("android", &t) && t == HID_TARGET_ANDROID);
  assert(!hid_target_parse("ipad", &t));
  assert(!hid_target_parse("", &t));
  assert(!hid_target_parse(nullptr, &t));
  assert(strcmp(hid_target_name(HID_TARGET_IOS), "ios") == 0);
  assert(strcmp(hid_target_name(HID_TARGET_ANDROID), "android") == 0);

  // ptr_mode upstream invariants
  assert(!ptr_mode_abs_at_boot(false, false, false));
  assert(ptr_mode_abs_at_boot(true, true, false));
  assert(!ptr_mode_abs_at_boot(true, false, false));
  assert(!ptr_mode_abs_at_boot(true, true, true));
  assert(!ptr_mode_map_changed(-1, true) && !ptr_mode_map_changed(-1, false));
  assert(ptr_mode_map_changed(0, true) && ptr_mode_map_changed(1, false));

  // iOS default (fresh NVS): USB relative mouse, USB HID enabled, no BLE HID map
  HidBootConfig c = hid_resolve_boot(HID_TARGET_IOS, false, false, false);
  assert(c.target == HID_TARGET_IOS && !c.ble && !c.abs_pointer && c.usb_hid && c.ble_map_id == HID_BLE_MAP_NONE);

  // iOS USB with saved abs=true: USB AbsMouse, USB HID enabled
  c = hid_resolve_boot(HID_TARGET_IOS, false, true, true);
  assert(c.target == HID_TARGET_IOS && !c.ble && c.abs_pointer && c.usb_hid && c.ble_map_id == HID_BLE_MAP_NONE);

  // iOS BLE (even if saved_abs=true): BLE relative mouse, zero USB HID
  c = hid_resolve_boot(HID_TARGET_IOS, true, true, true);
  assert(c.target == HID_TARGET_IOS && c.ble && !c.abs_pointer && !c.usb_hid && c.ble_map_id == HID_BLE_MAP_IOS_REL);

  // Android (regardless of saved_ble / saved_abs): forced BLE, zero USB HID, pen+mouse map
  c = hid_resolve_boot(HID_TARGET_ANDROID, false, true, false);
  assert(c.target == HID_TARGET_ANDROID && c.ble && c.abs_pointer && !c.usb_hid && c.ble_map_id == HID_BLE_MAP_ANDROID_PEN);
  c = hid_resolve_boot(HID_TARGET_ANDROID, true, false, false);
  assert(c.target == HID_TARGET_ANDROID && c.ble && c.abs_pointer && !c.usb_hid && c.ble_map_id == HID_BLE_MAP_ANDROID_PEN);

  // Service Changed trigger checks across BLE maps
  assert(!hid_ble_map_changed(-1, HID_BLE_MAP_IOS_REL));
  assert(!hid_ble_map_changed(HID_BLE_MAP_IOS_REL, HID_BLE_MAP_IOS_REL));
  assert(hid_ble_map_changed(HID_BLE_MAP_IOS_REL, HID_BLE_MAP_ANDROID_PEN));
  assert(hid_ble_map_changed(HID_BLE_MAP_ANDROID_PEN, HID_BLE_MAP_IOS_REL));

  puts("test_hid_target: all target, transport, pointer mode, and BLE map transition checks passed");
  return 0;
}
