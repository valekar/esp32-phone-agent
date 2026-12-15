// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>

// USB: the saved choice, relative when none. BLE (iOS): always relative, whatever was saved.
static inline bool ptr_mode_abs_at_boot(bool saved, bool abs, bool ble) {
  return !ble && saved && abs;
}

// BLE mode: the report map the central last read ("blemap", -1 none) differs from this boot's: send Service Changed.
static inline bool ptr_mode_map_changed(int last, bool abs) {
  return last >= 0 && last != (abs ? 1 : 0);
}
