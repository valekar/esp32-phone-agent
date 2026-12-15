// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
// SPDX-License-Identifier: MIT
#include "hid_mode.h"
#include "hid_dual.h"
#include <Preferences.h>

static HidTarget bootTarget = HID_TARGET_IOS;
static bool bleMode, changed, absSaved;

void hid_mode_load() {
  Preferences p;
  p.begin("hid", false);
  uint8_t rawTarget = p.isKey("target") ? p.getUChar("target", 0) : 0;
  bootTarget = (rawTarget == (uint8_t)HID_TARGET_ANDROID) ? HID_TARGET_ANDROID : HID_TARGET_IOS;
  bool savedBle = p.getBool("ble", false);
  bool hasAbs = p.isKey("abs");
  bool savedAbs = hasAbs ? p.getBool("abs", false) : false;

  HidBootConfig cfg = hid_resolve_boot(bootTarget, savedBle, hasAbs, savedAbs);
  bleMode = cfg.ble;
  absSaved = savedAbs;
  changed = p.getBool("changed", false);
  if (changed) p.putBool("changed", false);

  if (bootTarget == HID_TARGET_IOS && !savedBle && !hasAbs) {
    p.putBool("abs", cfg.abs_pointer);
  }
  if (!p.isKey("gen")) p.putUChar("gen", 3);

  if (cfg.ble) {
    int last = p.isKey("blemap") ? (int)p.getUChar("blemap") : -1;
    if (hid_ble_map_changed(last, cfg.ble_map_id)) changed = true;
    if (last != (int)cfg.ble_map_id) p.putUChar("blemap", cfg.ble_map_id);
  }
  p.end();
}

HidTarget hid_target() { return bootTarget; }
bool hid_is_android() { return bootTarget == HID_TARGET_ANDROID; }
bool hid_ble() { return bleMode; }
bool hid_abs_boot() { return hid_is_android() ? true : (!bleMode && absSaved); }
bool hid_mode_changed() { return changed; }
void hid_mode_told() { changed = false; }

bool hid_target_save(HidTarget target) {
  Preferences p;
  if (!p.begin("hid", false)) return false;
  uint8_t val = (target == HID_TARGET_ANDROID) ? (uint8_t)HID_TARGET_ANDROID : (uint8_t)HID_TARGET_IOS;
  bool ok = p.putUChar("target", val) == 1;
  if (ok && target != bootTarget) p.putBool("changed", true);
  p.end();
  return ok;
}

bool hid_abs_save(bool on) {
  Preferences p;
  if (!p.begin("hid", false)) return false;
  bool ok = p.putBool("abs", on) == 1;
  p.end();
  return ok;
}

bool hid_mode_save(bool ble) {
  Preferences p;
  if (!p.begin("hid", false)) return false;
  bool ok = p.putBool("ble", ble) == 1;
  if (ok && ble != bleMode) p.putBool("changed", true);
  p.end();
  return ok;
}
