// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include "hid_reports.h"
#include "hid_target.h"
#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

// Arduino USBHIDKeyboard-compatible key codes (128+bit for modifiers, 136+HID usage for non-ASCII keys).
// Prefixed with PHK_ so they never collide with TinyUSB HID_KEY_* or Arduino KEY_* macros.
enum {
  PHK_MOD_BASE = 128,
  PHK_USAGE_BASE = 136,
  PHK_LEFT_CTRL = PHK_MOD_BASE + 0,    // 0x80 (Left Control)
  PHK_LEFT_SHIFT = PHK_MOD_BASE + 1,   // 0x81 (Left Shift)
  PHK_LEFT_ALT = PHK_MOD_BASE + 2,     // 0x82 (Left Alt)
  PHK_LEFT_GUI = PHK_MOD_BASE + 3,     // 0x83 (Left GUI / Cmd)
  PHK_RETURN = PHK_USAGE_BASE + 0x28,     // 0xB0 (HID usage 0x28 Enter)
  PHK_ESC = PHK_USAGE_BASE + 0x29,        // 0xB1 (HID usage 0x29 Escape)
  PHK_BACKSPACE = PHK_USAGE_BASE + 0x2A,  // 0xB2 (HID usage 0x2A Backspace)
  PHK_TAB = PHK_USAGE_BASE + 0x2B,        // 0xB3 (HID usage 0x2B Tab)
  PHK_RIGHT_ARROW = PHK_USAGE_BASE + 0x4F,// 0xD7 (HID usage 0x4F Right Arrow)
  PHK_LEFT_ARROW = PHK_USAGE_BASE + 0x50, // 0xD8 (HID usage 0x50 Left Arrow)
  PHK_DOWN_ARROW = PHK_USAGE_BASE + 0x51, // 0xD9 (HID usage 0x51 Down Arrow)
  PHK_UP_ARROW = PHK_USAGE_BASE + 0x52    // 0xDA (HID usage 0x52 Up Arrow)
};

typedef enum {
  CMD_PING = 0,
  CMD_PACE,
  CMD_RESET,
  CMD_HOME,
  CMD_MOVE,
  CMD_ABS,
  CMD_PRESS,
  CMD_PRESS_FOR,
  CMD_RELEASE,
  CMD_FLICK,
  CMD_CLICK,
  CMD_SCROLL,
  CMD_TYPE,
  CMD_KEY,
  CMD_HOMESCREEN,
  CMD_TARGET,
  CMD_HIDMODE,
  CMD_PTRMODE,
  CMD_RESULT,
  CMD_LOGS,
  CMD_UNPAIR,
  CMD_STATUS,
  CMD_UNSUPPORTED_VIDEO,
  CMD_UNKNOWN
} HidCmdKind;

typedef struct {
  HidCmdKind kind;
  bool valid;
  const char *err;
  long a;
  long b;
  long c;
  bool has_c;
  size_t arg_offset;
  bool home_down;
  bool target_query;
  HidTarget target_val;
  bool mode_query;
  bool mode_val;  // true = ble (hidmode) or abs (ptrmode)
} HidParsedCmd;

// Splits "<id> <command...>" into decimal request ID and pointer to command start.
static inline bool hid_split_frame(const char *line, char *id_out, size_t id_cap, const char **rest_out) {
  if (!line || !id_out || id_cap < 2 || !rest_out) return false;
  while (*line == ' ' || *line == '\t' || *line == '\r' || *line == '\n') line++;
  if (!*line) return false;
  size_t id_len = 0;
  while (line[id_len] && line[id_len] != ' ' && line[id_len] != '\t' && line[id_len] != '\r' && line[id_len] != '\n') {
    if (!isdigit((unsigned char)line[id_len])) return false;
    if (id_len + 1 >= id_cap) return false;
    id_out[id_len] = line[id_len];
    id_len++;
  }
  if (id_len == 0) return false;
  id_out[id_len] = '\0';
  const char *rest = line + id_len;
  while (*rest == ' ' || *rest == '\t') rest++;
  *rest_out = rest;
  return true;
}

static inline uint8_t hid_key_name_code(const char *name, size_t len) {
  if (!name || len == 0) return 0;
  if (len == 1) return (uint8_t)name[0];
  if (len == 5 && memcmp(name, "enter", 5) == 0) return PHK_RETURN;
  if (len == 3 && memcmp(name, "esc", 3) == 0) return PHK_ESC;
  if (len == 3 && memcmp(name, "tab", 3) == 0) return PHK_TAB;
  if (len == 9 && memcmp(name, "backspace", 9) == 0) return PHK_BACKSPACE;
  if (len == 5 && memcmp(name, "space", 5) == 0) return ' ';
  if (len == 2 && memcmp(name, "up", 2) == 0) return PHK_UP_ARROW;
  if (len == 4 && memcmp(name, "down", 4) == 0) return PHK_DOWN_ARROW;
  if (len == 4 && memcmp(name, "left", 4) == 0) return PHK_LEFT_ARROW;
  if (len == 5 && memcmp(name, "right", 5) == 0) return PHK_RIGHT_ARROW;
  if (len == 3 && memcmp(name, "cmd", 3) == 0) return PHK_LEFT_GUI;
  if (len == 4 && memcmp(name, "ctrl", 4) == 0) return PHK_LEFT_CTRL;
  if (len == 3 && memcmp(name, "alt", 3) == 0) return PHK_LEFT_ALT;
  if (len == 5 && memcmp(name, "shift", 5) == 0) return PHK_LEFT_SHIFT;
  return 0;
}

static inline bool ph_slice_eq(const char *s, size_t n, const char *lit) {
  return strlen(lit) == n && memcmp(s, lit, n) == 0;
}

static inline long hid_clamp_long(long v, long lo, long hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

static inline void hid_parse_cmd(const char *line, HidParsedCmd *out) {
  if (!out) return;
  memset(out, 0, sizeof *out);
  out->kind = CMD_UNKNOWN;
  out->err = "err unknown command";
  if (!line) return;

  const char *p = line;
  while (*p == ' ' || *p == '\t') p++;
  size_t cmd_len = 0;
  while (p[cmd_len] && p[cmd_len] != ' ' && p[cmd_len] != '\t' && p[cmd_len] != '\r' && p[cmd_len] != '\n') cmd_len++;
  if (cmd_len == 0) return;

  const char *arg = p + cmd_len;
  while (*arg == ' ' || *arg == '\t') arg++;
  out->arg_offset = (size_t)(arg - line);
  size_t arg_len = strlen(arg);
  while (arg_len > 0 && (arg[arg_len - 1] == '\r' || arg[arg_len - 1] == '\n' || arg[arg_len - 1] == ' ' || arg[arg_len - 1] == '\t')) {
    arg_len--;
  }

  if (ph_slice_eq(p, cmd_len, "ping")) { out->kind = CMD_PING; out->valid = true; out->err = NULL; return; }
  if (ph_slice_eq(p, cmd_len, "pace")) { out->kind = CMD_PACE; out->valid = true; out->err = NULL; return; }
  if (ph_slice_eq(p, cmd_len, "status")) { out->kind = CMD_STATUS; out->valid = true; out->err = NULL; return; }
  if (ph_slice_eq(p, cmd_len, "unpair")) { out->kind = CMD_UNPAIR; out->valid = true; out->err = NULL; return; }
  if (ph_slice_eq(p, cmd_len, "homescreen")) { out->kind = CMD_HOMESCREEN; out->valid = true; out->err = NULL; return; }
  if (ph_slice_eq(p, cmd_len, "press")) { out->kind = CMD_PRESS; out->valid = true; out->err = NULL; return; }
  if (ph_slice_eq(p, cmd_len, "release")) { out->kind = CMD_RELEASE; out->valid = true; out->err = NULL; return; }
  if (ph_slice_eq(p, cmd_len, "click")) { out->kind = CMD_CLICK; out->valid = true; out->err = NULL; return; }

  if (ph_slice_eq(p, cmd_len, "reset")) {
    out->kind = CMD_RESET;
    if (arg_len != 0) { out->err = "err usage: reset"; return; }
    out->valid = true; out->err = NULL; return;
  }

  if (ph_slice_eq(p, cmd_len, "type")) {
    out->kind = CMD_TYPE;
    out->valid = true;
    out->err = NULL;
    return;
  }

  if (ph_slice_eq(p, cmd_len, "key")) {
    out->kind = CMD_KEY;
    if (arg_len == 0) { out->err = "err unknown key"; return; }
    out->valid = true; out->err = NULL; return;
  }

  if (ph_slice_eq(p, cmd_len, "result")) {
    out->kind = CMD_RESULT;
    if (arg_len == 0) { out->err = "err usage: result ID"; return; }
    for (size_t i = 0; i < arg_len; i++) {
      if (arg[i] == ' ' || arg[i] == '\t') { out->err = "err usage: result ID"; return; }
    }
    out->valid = true; out->err = NULL; return;
  }

  if (ph_slice_eq(p, cmd_len, "logs")) {
    out->kind = CMD_LOGS;
    out->valid = true; out->err = NULL; return;
  }

  if (ph_slice_eq(p, cmd_len, "target")) {
    out->kind = CMD_TARGET;
    if (arg_len == 0) { out->target_query = true; out->valid = true; out->err = NULL; return; }
    if (ph_slice_eq(arg, arg_len, "ios")) { out->target_val = HID_TARGET_IOS; out->valid = true; out->err = NULL; return; }
    if (ph_slice_eq(arg, arg_len, "android")) { out->target_val = HID_TARGET_ANDROID; out->valid = true; out->err = NULL; return; }
    out->err = "err usage: target [ios|android]";
    return;
  }

  if (ph_slice_eq(p, cmd_len, "hidmode")) {
    out->kind = CMD_HIDMODE;
    if (arg_len == 0) { out->mode_query = true; out->valid = true; out->err = NULL; return; }
    if (ph_slice_eq(arg, arg_len, "usb")) { out->mode_val = false; out->valid = true; out->err = NULL; return; }
    if (ph_slice_eq(arg, arg_len, "ble")) { out->mode_val = true; out->valid = true; out->err = NULL; return; }
    out->err = "err usage: hidmode [usb|ble]";
    return;
  }

  if (ph_slice_eq(p, cmd_len, "ptrmode")) {
    out->kind = CMD_PTRMODE;
    if (arg_len == 0) { out->mode_query = true; out->valid = true; out->err = NULL; return; }
    if (ph_slice_eq(arg, arg_len, "rel")) { out->mode_val = false; out->valid = true; out->err = NULL; return; }
    if (ph_slice_eq(arg, arg_len, "abs")) { out->mode_val = true; out->valid = true; out->err = NULL; return; }
    out->err = "err usage: ptrmode [abs|rel]";
    return;
  }

  if (ph_slice_eq(p, cmd_len, "stream") || ph_slice_eq(p, cmd_len, "snap") || ph_slice_eq(p, cmd_len, "res") ||
      ph_slice_eq(p, cmd_len, "fps") || ph_slice_eq(p, cmd_len, "bench") || ph_slice_eq(p, cmd_len, "net") ||
      ph_slice_eq(p, cmd_len, "own")) {
    out->kind = CMD_UNSUPPORTED_VIDEO;
    out->err = "err video/wifi disabled in hands-only MIT firmware";
    return;
  }

  long a = 0, b = 0, c = 0;
  int n = 0;
  if (arg_len > 0) n = sscanf(arg, "%ld %ld %ld", &a, &b, &c);

  if (ph_slice_eq(p, cmd_len, "home")) {
    out->kind = CMD_HOME;
    if (arg_len == 0) { out->valid = true; out->err = NULL; return; }
    if (ph_slice_eq(arg, arg_len, "down")) { out->home_down = true; out->valid = true; out->err = NULL; return; }
    if (n < 1 || a < 1 || a > 30 || (n >= 2 && (b < 0 || b > 60))) {
      out->err = "err usage: home [MS 1-30 [UP 0-60]]";
      return;
    }
    out->a = a;
    out->b = (n >= 2) ? b : -1;
    out->valid = true;
    out->err = NULL;
    return;
  }

  if (ph_slice_eq(p, cmd_len, "move") || ph_slice_eq(p, cmd_len, "flick")) {
    out->kind = ph_slice_eq(p, cmd_len, "move") ? CMD_MOVE : CMD_FLICK;
    out->a = a;
    out->b = b;
    out->c = (n >= 3) ? hid_clamp_long(c, 1, 40) : 10;
    out->has_c = (n >= 3);
    out->valid = true;
    out->err = NULL;
    return;
  }

  if (ph_slice_eq(p, cmd_len, "abs")) {
    out->kind = CMD_ABS;
    if (n < 2) { out->err = "err usage: abs X Y [STEP]"; return; }
    out->a = hid_clamp_abs(a);
    out->b = hid_clamp_abs(b);
    out->c = (n >= 3) ? hid_clamp_long(c, HID_GLIDE_MIN_STEP, HID_ABS_FULL) : 245;
    out->has_c = (n >= 3);
    out->valid = true;
    out->err = NULL;
    return;
  }

  if (ph_slice_eq(p, cmd_len, "press_for")) {
    out->kind = CMD_PRESS_FOR;
    if (n < 1 || a < 1 || a > 60000) { out->err = "err usage: press_for MS (1-60000)"; return; }
    out->a = a;
    out->valid = true;
    out->err = NULL;
    return;
  }

  if (ph_slice_eq(p, cmd_len, "scroll")) {
    out->kind = CMD_SCROLL;
    out->a = hid_clamp_rel(a);
    out->b = hid_clamp_rel(b);
    out->valid = true;
    out->err = NULL;
    return;
  }
}

typedef struct {
  const char *fw;
  HidTarget target;
  bool ble_transport;
  bool abs_pointer;
  bool hid_ready;
  unsigned long up_ms;
  const char *rst;
  unsigned heap;
  unsigned psram;
  const char *usb_state;
  const char *owner;
  const char *name;
  unsigned ble_mtu;
  uint8_t ble_phy;
  unsigned ble_peers;
} HidStatusSnapshot;

// Formats full or compact (<182 B for MTU 185) status JSON. Always includes "target":"ios"|"android", never emits "ota".
static inline size_t hid_format_status_json(char *out, size_t cap, const HidStatusSnapshot *s, bool full) {
  if (!out || cap < 32 || !s) return 0;
  const char *fw = s->fw ? s->fw : "0.1.0-mit";
  const char *tstr = hid_target_name(s->target);
  const char *rst = s->rst ? s->rst : "other";
  const char *usb = s->usb_state ? s->usb_state : "off";
  const char *owner = s->owner ? s->owner : "none";
  const char *name = s->name ? s->name : "ESP32 Agent";
  const bool android = (s->target == HID_TARGET_ANDROID);

  int n = 0;
  if (full) {
    if (android) {
      n = snprintf(out, cap,
                   "{\"fw\":\"%s\",\"tchunk\":1,\"target\":\"%s\",\"board\":\"android\",\"abs\":1,"
                   "\"hid\":\"%s\",\"up\":%lu,\"rst\":\"%s\",\"heap\":%u,\"psram\":%u,"
                   "\"usb\":\"%s\",\"owner\":\"%s\",\"name\":\"%s\","
                   "\"ble\":{\"mtu\":%u,\"phy\":%u,\"n\":%u}}",
                   fw, tstr, s->hid_ready ? "ok" : "off", s->up_ms, rst, s->heap, s->psram,
                   usb, owner, name, s->ble_mtu, (unsigned)s->ble_phy, s->ble_peers);
    } else {
      char hid_part[24] = "";
      if (s->ble_transport) snprintf(hid_part, sizeof hid_part, ",\"hid\":\"%s\"", s->hid_ready ? "ok" : "off");
      n = snprintf(out, cap,
                   "{\"fw\":\"%s\",\"tchunk\":1,\"target\":\"%s\",%s\"hidm\":\"%s\",\"ptr\":\"%s\"%s,"
                   "\"up\":%lu,\"rst\":\"%s\",\"heap\":%u,\"psram\":%u,"
                   "\"usb\":\"%s\",\"owner\":\"%s\",\"name\":\"%s\","
                   "\"ble\":{\"mtu\":%u,\"phy\":%u,\"n\":%u}}",
                   fw, tstr, s->abs_pointer ? "\"abs\":1," : "",
                   s->ble_transport ? "ble" : "usb", s->abs_pointer ? "abs" : "rel", hid_part,
                   s->up_ms, rst, s->heap, s->psram, usb, owner, name,
                   s->ble_mtu, (unsigned)s->ble_phy, s->ble_peers);
    }
  } else {
    if (android) {
      n = snprintf(out, cap,
                   "{\"fw\":\"%s\",\"tchunk\":1,\"target\":\"%s\",\"board\":\"android\",\"abs\":1,"
                   "\"hid\":\"%s\",\"up\":%lu,\"usb\":\"%s\",\"owner\":\"%s\",\"ble\":{\"mtu\":%u}}",
                   fw, tstr, s->hid_ready ? "ok" : "off", s->up_ms, usb, owner, s->ble_mtu);
    } else {
      char hid_part[24] = "";
      if (s->ble_transport) snprintf(hid_part, sizeof hid_part, ",\"hid\":\"%s\"", s->hid_ready ? "ok" : "off");
      n = snprintf(out, cap,
                   "{\"fw\":\"%s\",\"tchunk\":1,\"target\":\"%s\",%s\"hidm\":\"%s\",\"ptr\":\"%s\"%s,"
                   "\"up\":%lu,\"usb\":\"%s\",\"owner\":\"%s\",\"ble\":{\"mtu\":%u}}",
                   fw, tstr, s->abs_pointer ? "\"abs\":1," : "",
                   s->ble_transport ? "ble" : "usb", s->abs_pointer ? "abs" : "rel", hid_part,
                   s->up_ms, usb, owner, s->ble_mtu);
    }
  }
  if (n < 0 || (size_t)n >= cap) return 0;
  return (size_t)n;
}

#ifdef __cplusplus
}
#endif
