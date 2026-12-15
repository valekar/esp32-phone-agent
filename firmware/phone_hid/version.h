// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once

#define FW_VERSION "0.1.0-mit"

#define BOARD_NAME_STR2(x) #x
#define BOARD_NAME_STR(x) BOARD_NAME_STR2(x)
#ifdef BOARD_NAME
#define BOARD_NAME_TEXT BOARD_NAME_STR(BOARD_NAME)
#else
#define BOARD_NAME_TEXT "ESP32 Agent"
#endif
