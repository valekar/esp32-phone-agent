// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include <Arduino.h>

void board_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
void board_log_keep(const char *line);
void relayLine(const char *msg);
String board_log_page(const String &arg);
