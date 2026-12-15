// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#pragma once
#include <atomic>
#include <cstdint>

// Low 16 bits hold (handle + 1); upper 16 bits hold generation bumped on disconnect.
class BleHidTarget {
  std::atomic<uint32_t> state{0};

public:
  uint32_t session() const { return state.load(); }
  static int peer(uint32_t session) { return int(session & 0xffffu) - 1; }

  bool subscribe(uint16_t handle, bool trusted, bool subscribed) {
    auto old = session();
    return trusted && subscribed && peer(old) < 0 &&
           state.compare_exchange_strong(old, old | (uint32_t(handle) + 1));
  }
  void disconnect(uint16_t handle) {
    auto old = session();
    if (peer(old) == handle) state.compare_exchange_strong(old, (old & 0xffff0000u) + 0x10000u);
  }
  bool allows(uint16_t handle, bool trusted) const {
    const int owner = peer(session());
    return trusted && (owner < 0 || owner == handle);
  }
};
