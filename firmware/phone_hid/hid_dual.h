// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include <Arduino.h>
#include "ble_hid.h"

void hid_dual_begin();
bool hid_abs();
bool hid_set_abs(bool on);

class DualMouse {
public:
  void begin() {}
  void move(int8_t x, int8_t y, int8_t wheel = 0, int8_t pan = 0);
  void press(uint8_t buttons);
  void release(uint8_t buttons);
  void moveTo(long x, long y);
  void glideTo(long x, long y, int step, int ms);
  bool held() const;
};

class DualKeyboard {
public:
  void begin() {}
  size_t press(uint8_t key);
  void releaseAll();
  size_t write(uint8_t value);
};

class DualConsumer {
public:
  void begin() {}
  void press(uint16_t usage);
  void release();
};
