// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  long dx, dy, n, i;
} pace_t;

enum { PACE_VERSION = 3 };

void pace_start(pace_t *p, long dx, long dy, int step);
int pace_next(pace_t *p, int *sx, int *sy);

#ifdef __cplusplus
}
#endif
