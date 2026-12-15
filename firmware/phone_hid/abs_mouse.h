// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include "USBHID.h"
#include "src/hid/hid_reports.h"

class AbsMouse : public USBHIDDevice {
public:
  static const uint16_t FULL = HID_ABS_FULL;
  static const int MOVE_SCALE = HID_ABS_MOVE_SCALE;
  static const long MAX_MOVE = HID_ABS_MAX_MOVE;
  static const int MIN_STEP = HID_GLIDE_MIN_STEP;
  static const long MAX_REPORTS = HID_GLIDE_MAX_REPORTS;

  AbsMouse() { hid.addDevice(this, sizeof DESCRIPTOR); }
  void begin() { hid.begin(); }

  void moveTo(long x, long y) {
    x_ = hid_clamp_abs(x);
    y_ = hid_clamp_abs(y);
    send(0);
  }
  void glideTo(long x, long y, int step, int ms) {
    uint16_t tx = hid_clamp_abs(x);
    uint16_t ty = hid_clamp_abs(y);
    uint16_t x0 = x_, y0 = y_;
    long n = hid_glide_steps(x0, y0, tx, ty, step);
    for (long i = 1; i <= n; i++) {
      moveTo(hid_glide_point(x0, tx, i, n), hid_glide_point(y0, ty, i, n));
      delay(ms);
    }
  }
  void move(int dx, int dy, int8_t wheel = 0, int8_t = 0) {
    if (dx || dy) moveTo((long)x_ + (long)dx * MOVE_SCALE, (long)y_ + (long)dy * MOVE_SCALE);
    if (wheel) send(wheel);
  }
  void press(uint8_t b) { buttons_ |= b; send(0); }
  void release(uint8_t b) { buttons_ &= ~b; send(0); }
  bool held() const { return buttons_ != 0; }

  uint16_t _onGetDescriptor(uint8_t *buffer) override {
    memcpy(buffer, DESCRIPTOR, sizeof DESCRIPTOR);
    return sizeof DESCRIPTOR;
  }

private:
  static const uint8_t REPORT_ID = 10;
  static constexpr uint8_t DESCRIPTOR[] = {
    0x05, 0x01, 0x09, 0x02, 0xA1, 0x01,
    0x85, REPORT_ID,
    0x09, 0x01, 0xA1, 0x00,
    0x05, 0x09, 0x19, 0x01, 0x29, 0x03,
    0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x03, 0x81, 0x02,
    0x95, 0x05, 0x81, 0x03,
    0x05, 0x01, 0x09, 0x30, 0x09, 0x31,
    0x15, 0x00, 0x26, 0xFF, 0x7F, 0x35, 0x00, 0x46, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x02, 0x81, 0x02,
    0x09, 0x38, 0x15, 0x81, 0x25, 0x7F, 0x35, 0x00, 0x45, 0x00, 0x75, 0x08, 0x95, 0x01, 0x81, 0x06,
    0xC0, 0xC0,
  };

  void send(int8_t wheel) {
    uint8_t r[6];
    hid_build_abs_mouse_report(r, buttons_, x_, y_, wheel);
    hid.SendReport(REPORT_ID, r, sizeof r);
  }

  USBHID hid;
  uint8_t buttons_ = 0;
  uint16_t x_ = 0, y_ = 0;
};
