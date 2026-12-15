// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#include "../phone_hid/src/hid/hid_reports.h"
#include "../phone_hid/src/hid/ble_hid_target.h"
#include "../phone_hid/src/hid/arbiter.h"
#include "../phone_hid/src/hid/pace.h"
#include "../phone_hid/src/hid/type_budget.h"
#include "../phone_hid/src/log/logring.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
  // Coordinate clamping and scaling
  assert(hid_clamp_abs(-5) == 0);
  assert(hid_clamp_abs(0) == 0);
  assert(hid_clamp_abs(16384) == 16384);
  assert(hid_clamp_abs(99999) == 32767);
  assert(hid_clamp_rel(-200) == -127);
  assert(hid_clamp_rel(200) == 127);
  assert(hid_scale_norm(-0.5) == 0);
  assert(hid_scale_norm(0.0) == 0);
  assert(hid_scale_norm(0.5) == 16384);
  assert(hid_scale_norm(1.0) == 32767);
  assert(hid_scale_norm(1.5) == 32767);
  assert(hid_abs_step_rel(1000, -30) == 0);
  assert(hid_abs_step_rel(32000, 30) == 32767);
  assert(hid_abs_step_rel(1000, 10) == 1500);

  // Glide step bounds (watchdog caps)
  assert(hid_glide_steps(0, 0, 32767, 32767, 1) == 250);
  assert(hid_glide_steps(0, 0, 1000, 0, 245) == 5);
  assert(hid_glide_point(100, 500, 0, 4) == 100);
  assert(hid_glide_point(100, 500, 2, 4) == 300);
  assert(hid_glide_point(100, 500, 4, 4) == 500);

  // HID report builders
  uint8_t rel[5] = {};
  hid_build_rel_mouse_report(rel, 0x01, -10, 25, -2, 3);
  assert(rel[0] == 0x01 && (int8_t)rel[1] == -10 && (int8_t)rel[2] == 25 && (int8_t)rel[3] == -2 && (int8_t)rel[4] == 3);

  uint8_t absm[6] = {};
  hid_build_abs_mouse_report(absm, 0x01, 0x1234, 0x5678, -1);
  assert(absm[0] == 0x01 && absm[1] == 0x34 && absm[2] == 0x12 && absm[3] == 0x78 && absm[4] == 0x56 && (int8_t)absm[5] == -1);

  uint8_t pen[5] = {};
  hid_build_pen_report(pen, true, 0x7FFF, 0x0102);
  assert(pen[0] == 0x03 && pen[1] == 0xFF && pen[2] == 0x7F && pen[3] == 0x02 && pen[4] == 0x01);
  hid_build_pen_report(pen, false, 0x0010, 0x0020);
  assert(pen[0] == 0x00 && pen[1] == 0x10 && pen[2] == 0x00 && pen[3] == 0x20 && pen[4] == 0x00);

  uint8_t cc[2] = {};
  hid_build_consumer_report(cc, HID_AC_HOME);
  assert(cc[0] == 0x23 && cc[1] == 0x02);
  hid_build_consumer_report(cc, HID_CONSUMER_EJECT);
  assert(cc[0] == 0xB8 && cc[1] == 0x00);

  // Keyboard report packing & 6-key rollover guard
  uint8_t layout[128] = {}, kbd[8] = {};
  layout['h'] = 0x0b;
  layout['H'] = 0x8b;
  assert(hid_key_press(kbd, 0x83, layout));
  assert(hid_key_press(kbd, 'h', layout));
  assert(kbd[0] == 8 && kbd[2] == 0x0b);
  memset(kbd, 0, sizeof kbd);
  assert(hid_key_press(kbd, 'H', layout));
  assert(kbd[0] == 2 && kbd[2] == 0x0b);
  for (int i = 0; i < 8; i++) kbd[i] = (uint8_t)i;
  assert(!hid_key_press(kbd, 'h', layout));

  // BleHidTarget session isolation
  BleHidTarget target;
  assert(!target.allows(1, false));
  assert(!target.subscribe(2, false, true));
  assert(target.subscribe(1, true, true));
  uint32_t s1 = target.session();
  assert(target.allows(1, true) && !target.allows(2, true));
  target.disconnect(1);
  assert(BleHidTarget::peer(target.session()) == -1);
  assert(target.subscribe(1, true, true) && target.session() != s1);

  // Pace exactness
  pace_t pace;
  pace_start(&pace, 103, -47, 10);
  long sx_sum = 0, sy_sum = 0;
  int sx = 0, sy = 0;
  while (pace_next(&pace, &sx, &sy)) { sx_sum += sx; sy_sum += sy; }
  assert(sx_sum == 103 && sy_sum == -47);

  // Arbiter, typing budget, logring
  arb_state arb;
  arb_init(&arb);
  assert(arb_allowed(ARB_CLI, false) && !arb_allowed(ARB_CLI, true));
  arb_after(&arb, ARB_APP, "press", true);
  assert(arb_gone(&arb, ARB_APP) && !arb_gone(&arb, ARB_APP));

  assert(type_before_char(0, 0, 0) == TYPE_GO);
  assert(type_before_char(16, 100, 0) == TYPE_STOP_ASLEEP);
  assert(type_before_char(1, TYPE_BUDGET_MS, 1) == TYPE_STOP_BUDGET);
  char treply[64];
  type_reply(treply, sizeof treply, 16, 40, TYPE_STOP_ASLEEP);
  assert(strcmp(treply, "err typed 16 of 40: asleep") == 0);

  char lbuf[32], lout[64];
  logring lr;
  logring_init(&lr, lbuf, sizeof lbuf);
  logring_add(&lr, "boot ok");
  logring_read(&lr, 0, lout, sizeof lout);
  assert(strcmp(lout, "boot ok\\n") == 0);

  puts("test_hid_reports: all HID reports, scaling, glide, pace, arbiter, budget, and logring checks passed");
  return 0;
}
