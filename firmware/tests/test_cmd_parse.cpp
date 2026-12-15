// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
// Simulate TinyUSB hid.h macros included before cmd_parse.h
#define HID_KEY_RETURN 0x9E
#define HID_KEY_LEFT_CTRL 0xE0
#include "../phone_hid/src/hid/cmd_parse.h"
#include <cassert>
#include <cstdio>
#include <cstring>

int main() {
  // Frame splitting
  char id[16];
  const char *rest = nullptr;
  assert(hid_split_frame("42 move 10 -20 8", id, sizeof id, &rest));
  assert(strcmp(id, "42") == 0 && strcmp(rest, "move 10 -20 8") == 0);
  assert(hid_split_frame("0 status", id, sizeof id, &rest));
  assert(strcmp(id, "0") == 0 && strcmp(rest, "status") == 0);
  assert(!hid_split_frame("abc ping", id, sizeof id, &rest));
  assert(!hid_split_frame("", id, sizeof id, &rest));

  // Command parsing
  HidParsedCmd pc{};
  hid_parse_cmd("ping", &pc);
  assert(pc.valid && pc.kind == CMD_PING);

  hid_parse_cmd("reset extra", &pc);
  assert(!pc.valid && pc.kind == CMD_RESET);

  hid_parse_cmd("target", &pc);
  assert(pc.valid && pc.kind == CMD_TARGET && pc.target_query);
  hid_parse_cmd("target android", &pc);
  assert(pc.valid && pc.kind == CMD_TARGET && !pc.target_query && pc.target_val == HID_TARGET_ANDROID);
  hid_parse_cmd("target ios", &pc);
  assert(pc.valid && pc.kind == CMD_TARGET && !pc.target_query && pc.target_val == HID_TARGET_IOS);
  hid_parse_cmd("target windows", &pc);
  assert(!pc.valid && pc.kind == CMD_TARGET);

  hid_parse_cmd("hidmode ble", &pc);
  assert(pc.valid && pc.kind == CMD_HIDMODE && !pc.mode_query && pc.mode_val);
  hid_parse_cmd("ptrmode abs", &pc);
  assert(pc.valid && pc.kind == CMD_PTRMODE && !pc.mode_query && pc.mode_val);

  hid_parse_cmd("abs 16000 32767 120", &pc);
  assert(pc.valid && pc.kind == CMD_ABS && pc.a == 16000 && pc.b == 32767 && pc.c == 120);
  hid_parse_cmd("abs -10 50000 10", &pc);
  assert(pc.valid && pc.kind == CMD_ABS && pc.a == 0 && pc.b == 32767 && pc.c == HID_GLIDE_MIN_STEP);
  hid_parse_cmd("abs 100", &pc);
  assert(!pc.valid && pc.kind == CMD_ABS);

  hid_parse_cmd("press_for 60001", &pc);
  assert(!pc.valid && pc.kind == CMD_PRESS_FOR);
  hid_parse_cmd("press_for 1500", &pc);
  assert(pc.valid && pc.kind == CMD_PRESS_FOR && pc.a == 1500);

  hid_parse_cmd("home down", &pc);
  assert(pc.valid && pc.kind == CMD_HOME && pc.home_down);
  hid_parse_cmd("home 4 10", &pc);
  assert(pc.valid && pc.kind == CMD_HOME && pc.a == 4 && pc.b == 10);
  hid_parse_cmd("home 0 10", &pc);
  assert(!pc.valid && pc.kind == CMD_HOME);

  hid_parse_cmd("stream on", &pc);
  assert(!pc.valid && pc.kind == CMD_UNSUPPORTED_VIDEO);

  // Key name lookup and HID usage verification (even when TinyUSB HID_KEY_* macros exist)
  assert(hid_key_name_code("cmd", 3) == PHK_LEFT_GUI);
  assert(hid_key_name_code("ctrl", 4) == PHK_LEFT_CTRL);
  assert(hid_key_name_code("alt", 3) == PHK_LEFT_ALT);
  assert(hid_key_name_code("shift", 5) == PHK_LEFT_SHIFT);
  assert(hid_key_name_code("enter", 5) == PHK_RETURN);
  assert(hid_key_name_code("esc", 3) == PHK_ESC);
  assert(hid_key_name_code("backspace", 9) == PHK_BACKSPACE);
  assert(hid_key_name_code("tab", 3) == PHK_TAB);
  assert(hid_key_name_code("up", 2) == PHK_UP_ARROW);
  assert(hid_key_name_code("down", 4) == PHK_DOWN_ARROW);
  assert(hid_key_name_code("left", 4) == PHK_LEFT_ARROW);
  assert(hid_key_name_code("right", 5) == PHK_RIGHT_ARROW);
  assert(hid_key_name_code("h", 1) == 'h');
  assert(hid_key_name_code("unknown", 7) == 0);
  uint8_t dummy_layout[128] = {}, krep[8] = {};
  assert(hid_key_press(krep, PHK_RETURN, dummy_layout) && krep[2] == 0x28);
  assert(hid_key_press(krep, PHK_ESC, dummy_layout) && krep[3] == 0x29);
  assert(hid_key_press(krep, PHK_UP_ARROW, dummy_layout) && krep[4] == 0x52);
  assert(hid_key_press(krep, PHK_LEFT_GUI, dummy_layout) && krep[0] == 0x08);

  // Status JSON formatting (explicit "target", no "ota", compact <= 182 B)
  char json[512];
  HidStatusSnapshot s{};
  s.fw = "0.1.0-mit";
  s.up_ms = 12345;
  s.rst = "power-on";
  s.heap = 120000;
  s.psram = 8000000;
  s.usb_state = "ok";
  s.owner = "none";
  s.name = "ESP32 Agent 1A2B";
  s.ble_mtu = 185;
  s.ble_phy = 1;
  s.ble_peers = 1;

  // iOS USB abs
  s.target = HID_TARGET_IOS;
  s.ble_transport = false;
  s.abs_pointer = true;
  assert(hid_format_status_json(json, sizeof json, &s, true) > 0);
  assert(strstr(json, "\"target\":\"ios\"") != nullptr);
  assert(strstr(json, "\"hidm\":\"usb\"") != nullptr);
  assert(strstr(json, "\"ptr\":\"abs\"") != nullptr);
  assert(strstr(json, "\"abs\":1") != nullptr);
  assert(strstr(json, "\"board\"") == nullptr);
  assert(strstr(json, "\"ota\"") == nullptr);

  // Android BLE
  s.target = HID_TARGET_ANDROID;
  s.ble_transport = true;
  s.abs_pointer = true;
  s.hid_ready = true;
  s.usb_state = "off";
  assert(hid_format_status_json(json, sizeof json, &s, true) > 0);
  assert(strstr(json, "\"target\":\"android\"") != nullptr);
  assert(strstr(json, "\"board\":\"android\"") != nullptr);
  assert(strstr(json, "\"abs\":1") != nullptr);
  assert(strstr(json, "\"hid\":\"ok\"") != nullptr);
  assert(strstr(json, "\"hidm\"") == nullptr);
  assert(strstr(json, "\"ota\"") == nullptr);

  size_t clen = hid_format_status_json(json, sizeof json, &s, false);
  assert(clen > 0 && clen <= 182);
  assert(strstr(json, "\"target\":\"android\"") != nullptr);

  puts("test_cmd_parse: all framing, command parsing, key mapping, and status JSON checks passed");
  return 0;
}
