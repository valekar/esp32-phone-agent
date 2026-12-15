// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

enum {
  HID_ABS_FULL = 32767,
  HID_ABS_MOVE_SCALE = 50,
  HID_ABS_MAX_MOVE = HID_ABS_FULL / HID_ABS_MOVE_SCALE + 1,
  HID_GLIDE_MIN_STEP = 64,
  HID_GLIDE_MAX_REPORTS = 250,
  HID_AC_HOME = 0x0223,
  HID_CONSUMER_EJECT = 0x00B8
};

static inline uint16_t hid_clamp_abs(long v) {
  if (v < 0) return 0;
  if (v > HID_ABS_FULL) return HID_ABS_FULL;
  return (uint16_t)v;
}

static inline int8_t hid_clamp_rel(long v) {
  if (v < -127) return -127;
  if (v > 127) return 127;
  return (int8_t)v;
}

// Scales a normalized [0.0, 1.0] coordinate to 0..32767.
static inline uint16_t hid_scale_norm(double f) {
  if (f <= 0.0) return 0;
  if (f >= 1.0) return HID_ABS_FULL;
  return (uint16_t)llround(f * (double)HID_ABS_FULL);
}

static inline uint16_t hid_abs_step_rel(uint16_t cur, int8_t delta) {
  return hid_clamp_abs((long)cur + (long)delta * HID_ABS_MOVE_SCALE);
}

static inline long hid_glide_steps(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, int step) {
  if (step < HID_GLIDE_MIN_STEP) step = HID_GLIDE_MIN_STEP;
  long dx = labs((long)x1 - (long)x0);
  long dy = labs((long)y1 - (long)y0);
  long dist = dx > dy ? dx : dy;
  long n = dist / step + 1;
  return n > HID_GLIDE_MAX_REPORTS ? HID_GLIDE_MAX_REPORTS : n;
}

static inline uint16_t hid_glide_point(uint16_t v0, uint16_t v1, long i, long n) {
  if (n <= 0 || i >= n) return v1;
  if (i <= 0) return v0;
  return hid_clamp_abs((long)v0 + ((long)v1 - (long)v0) * i / n);
}

static inline void hid_build_rel_mouse_report(uint8_t out[5], uint8_t buttons, int8_t dx, int8_t dy, int8_t wheel, int8_t pan) {
  out[0] = buttons;
  out[1] = (uint8_t)dx;
  out[2] = (uint8_t)dy;
  out[3] = (uint8_t)wheel;
  out[4] = (uint8_t)pan;
}

static inline void hid_build_abs_mouse_report(uint8_t out[6], uint8_t buttons, uint16_t x, uint16_t y, int8_t wheel) {
  out[0] = buttons;
  out[1] = (uint8_t)(x & 0xffu);
  out[2] = (uint8_t)((x >> 8) & 0xffu);
  out[3] = (uint8_t)(y & 0xffu);
  out[4] = (uint8_t)((y >> 8) & 0xffu);
  out[5] = (uint8_t)wheel;
}

// Digitizer Pen report: byte 0 bit0=Tip Switch, bit1=In Range; X and Y 0..32767 little-endian.
static inline void hid_build_pen_report(uint8_t out[5], bool touching, uint16_t x, uint16_t y) {
  out[0] = touching ? 0x03u : 0x00u;
  out[1] = (uint8_t)(x & 0xffu);
  out[2] = (uint8_t)((x >> 8) & 0xffu);
  out[3] = (uint8_t)(y & 0xffu);
  out[4] = (uint8_t)((y >> 8) & 0xffu);
}

static inline void hid_build_consumer_report(uint8_t out[2], uint16_t usage) {
  out[0] = (uint8_t)(usage & 0xffu);
  out[1] = (uint8_t)((usage >> 8) & 0xffu);
}

// Use the Arduino layout. Invalid keys and a seventh held key leave the current report intact.
static inline bool hid_key_press(uint8_t report[8], uint8_t key, const uint8_t *layout) {
  if (key >= 128 && key < 136) {
    report[0] |= 1u << (key - 128);
    return true;
  }
  uint8_t modifiers = report[0];
  uint8_t usage = key >= 136 ? key - 136 : layout[key];
  if (key < 128 && (usage & 0x80)) modifiers |= 2;
  usage &= 0x7f;
  if (!usage) return false;
  for (int i = 2; i < 8; i++) {
    if (report[i] == usage) {
      report[0] = modifiers;
      return true;
    }
  }
  for (int i = 2; i < 8; i++) {
    if (!report[i]) {
      report[i] = usage;
      report[0] = modifiers;
      return true;
    }
  }
  return false;
}
