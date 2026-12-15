// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include <Arduino.h>

void ble_begin(const String &name);
bool ble_connected();
bool ble_app_connected();
bool ble_app_active();

const char FROM_APP = 'a';

void ble_push_cmd(char origin, const char *line, size_t n);
bool ble_pop_cmd(String &line, char &origin, uint32_t wait_ms, uint32_t *recv = nullptr);
void ble_reply(const String &line, char dest = FROM_APP);
void ble_status(const String &json);
void ble_unpair();

uint16_t ble_mtu();
uint8_t ble_phy();
int ble_peers();

bool ble_hid_trusted(int handle);
bool ble_cmd_stale();
void ble_hid_subscribe(uint16_t handle, bool subscribed);
