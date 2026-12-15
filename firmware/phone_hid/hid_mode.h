// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include "src/hid/hid_target.h"

void hid_mode_load();
HidTarget hid_target();
bool hid_is_android();
bool hid_ble();
bool hid_abs_boot();
bool hid_mode_changed();
void hid_mode_told();
bool hid_target_save(HidTarget target);
bool hid_mode_save(bool ble);
bool hid_abs_save(bool on);
