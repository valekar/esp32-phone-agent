# Object: `firmware/phone_hid/` — MIT Hands-Only Firmware

- **Owns:** `firmware/phone_hid/`, `firmware/flash.sh`, `firmware/tests/`
- **Upstream basis:** Adapted selectively from MIT files in `reference/upstream/hardware/hid_bridge/` (`v0.2.18`) and `reference/upstream/android/firmware/hid_bridge/` (`v0.2.10` 4-input BLE pen+mouse map) at commit `a1d76cc`. Zero Wi-Fi, zero video, zero AirPlay, zero OTA.
- **Target hardware:** Standard 8 MB Seeed Studio XIAO ESP32S3 (`esp32:esp32@3.3.12`, `NimBLE-Arduino@2.5.1`, `default_8MB`).

## Pure vs ESP32 Split
- **Pure host-testable C/C++ (`firmware/phone_hid/src/`):**
  - `src/hid/hid_target.h`, `src/hid/ptr_mode.h`: `target ios|android` NVS boot resolution and BLE report-map change detection (`Service Changed` trigger).
  - `src/hid/hid_reports.h`: coordinate clamping (`0..32767`), normalized scaling, bounded glide steps (`MIN_STEP=64`, `MAX_REPORTS=250`), report builders (rel mouse, abs mouse, pen digitizer, consumer, 8-byte keyboard).
  - `src/hid/cmd_parse.h`: `<id> <cmd>` framing, command parsing/validation, key-name mapping, and full/compact status JSON formatting (always includes `"target":"ios"|"android"`, omits `"ota"`).
  - `src/hid/arbiter.{h,c}`, `src/hid/pace.{h,c}`, `src/hid/type_budget.h`, `src/hid/ble_hid_target.h`, `src/log/logring.{h,c}`.
- **ESP32-S3 Arduino sketch (`firmware/phone_hid/`):** `phone_hid.ino`, `hid_mode.{h,cpp}`, `hid_dual.{h,cpp}`, `ble_hid.{h,cpp}`, `ble_link.{h,cpp}`, `abs_mouse.h`, `logbuf.{h,cpp}`, `usb_id.{h,cpp}`, `nimble_cfg.h`, `version.h`.

## Runtime `target` Contract
- **`ios` (default):** `hidmode` (`usb` default or `ble`) + `ptrmode` (`rel` default or `abs` on USB). Emits `"target":"ios","hidm":"usb|ble","ptr":"rel|abs"` and omits `"board"`.
- **`android`:** Boots BLE-only (zero USB HID interfaces), exposes 4-input report map `{0,3,1,2}` (pen ID 1, rel mouse ID 4, keyboard ID 2, consumer ID 3), and emits `"target":"android","board":"android","abs":1,"hid":"ok|off"`. Preserves saved iOS `hid/ble` and `hid/abs` NVS keys.

## Checks & Unproven Items
- **Host tests (proven on macOS):** `firmware/tests/run.sh` (compiles with `c++` / `cc`, `-Wall -Wextra -Werror -fsanitize=address,undefined`).
- **Unproven:** `firmware/phone_hid/phone_hid.ino` has **not yet been compiled for ESP32** (`arduino-cli` not installed) and has **not yet been flashed or tested on real hardware**.
