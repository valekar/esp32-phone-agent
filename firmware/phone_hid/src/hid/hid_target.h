// SPDX-License-Identifier: MIT
#pragma once
#include "ptr_mode.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  HID_TARGET_IOS = 0,
  HID_TARGET_ANDROID = 1
} HidTarget;

typedef enum {
  HID_BLE_MAP_NONE = 0,
  HID_BLE_MAP_IOS_REL = 1,
  HID_BLE_MAP_IOS_ABS = 2,
  HID_BLE_MAP_ANDROID_PEN = 3
} HidBleMapId;

typedef struct {
  HidTarget target;
  bool ble;
  bool abs_pointer;
  bool usb_hid;
  uint8_t ble_map_id;
} HidBootConfig;

static inline bool hid_target_parse(const char *s, HidTarget *out) {
  if (!s || !out) return false;
  if (strcmp(s, "ios") == 0) {
    *out = HID_TARGET_IOS;
    return true;
  }
  if (strcmp(s, "android") == 0) {
    *out = HID_TARGET_ANDROID;
    return true;
  }
  return false;
}

static inline const char *hid_target_name(HidTarget t) {
  return t == HID_TARGET_ANDROID ? "android" : "ios";
}

// Resolves boot HID transport, pointer capability, USB interface presence, and BLE map ID from NVS keys.
// Android always boots BLE-only (zero USB HID interfaces) with the 4-report pen+mouse BLE map without
// mutating saved iOS `ble` or `abs` preferences.
static inline HidBootConfig hid_resolve_boot(HidTarget target, bool saved_ble, bool abs_key_exists, bool saved_abs) {
  HidBootConfig cfg;
  cfg.target = (target == HID_TARGET_ANDROID) ? HID_TARGET_ANDROID : HID_TARGET_IOS;
  if (cfg.target == HID_TARGET_ANDROID) {
    cfg.ble = true;
    cfg.abs_pointer = true;
    cfg.usb_hid = false;
    cfg.ble_map_id = HID_BLE_MAP_ANDROID_PEN;
    return cfg;
  }
  cfg.ble = saved_ble;
  if (saved_ble) {
    cfg.abs_pointer = false;
    cfg.usb_hid = false;
    cfg.ble_map_id = HID_BLE_MAP_IOS_REL;
  } else {
    cfg.abs_pointer = ptr_mode_abs_at_boot(abs_key_exists, saved_abs, false);
    cfg.usb_hid = true;
    cfg.ble_map_id = HID_BLE_MAP_NONE;
  }
  return cfg;
}

static inline bool hid_ble_map_changed(int last_map_id, uint8_t current_map_id) {
  return last_map_id >= 0 && last_map_id != (int)current_map_id;
}

#ifdef __cplusplus
}
#endif
