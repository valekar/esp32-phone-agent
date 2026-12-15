// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

enum { TYPE_BUDGET_MS = 4000, TYPE_USB_EVERY = 16 };

typedef enum { TYPE_GO = 0, TYPE_STOP_BUDGET = 1, TYPE_STOP_ASLEEP = 2 } type_stop_t;

static inline type_stop_t type_before_char(int index, uint32_t elapsed_ms, int usb_ok) {
  if (index > 0 && (index % TYPE_USB_EVERY) == 0 && !usb_ok) return TYPE_STOP_ASLEEP;
  if (elapsed_ms >= (uint32_t)TYPE_BUDGET_MS) return TYPE_STOP_BUDGET;
  return TYPE_GO;
}

static inline int type_reply(char *out, size_t n, int typed, int total, type_stop_t why) {
  if (why == TYPE_GO) return snprintf(out, n, "ok");
  const char *reason = why == TYPE_STOP_ASLEEP ? "asleep" : "budget";
  return snprintf(out, n, "err typed %d of %d: %s", typed, total, reason);
}
