// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { ARB_NONE = -1, ARB_APP = 0, ARB_CLI = 1 };

typedef struct {
  int pressed;
} arb_state;

void arb_init(arb_state *s);
int arb_owner(bool app, bool cli);
const char *arb_owner_name(int owner);
bool arb_allowed(int side, bool app);
void arb_after(arb_state *s, int side, const char *cmd, bool ok);
bool arb_gone(arb_state *s, int side);

#ifdef __cplusplus
}
#endif
