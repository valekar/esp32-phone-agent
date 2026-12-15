// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  char *buf;
  size_t size;
  uint32_t start, end;
} logring;

void logring_init(logring *r, char *buf, size_t size);
void logring_add(logring *r, const char *line);
uint32_t logring_read(const logring *r, uint32_t from, char *out, size_t max);

#ifdef __cplusplus
}
#endif
