<!-- SPDX-License-Identifier: MIT -->
# firmware/phone_hid — Hands-Only MIT Firmware (XIAO ESP32S3)

Adapted from [ESP32 iPhone Agent](https://github.com/onehumanbeing/esp32-iphone-agent) by Henry Yuan (MIT).
This sketch implements **hands only** (USB HID, BLE HID, and the BLE GATT command link) for both iPhone and Android on a standard 8 MB Seeed Studio XIAO ESP32S3. It contains zero Wi-Fi, zero video streaming, and zero OTA server code; screen capture ("eyes") runs on the phone (iOS 27+ or Android) or via a later-phase Mac USB capture route for iPhones below iOS 27.

## Inputs
- **BLE GATT (`6e400001-a9e8-4b1b-9c39-6d6f8a3c0000`):**
  - `...0001` (`cmd`, encrypted write / write-nr): `<id> <command>` (`ping`, `pace`, `reset`, `home`, `move`, `abs`, `press`, `press_for`, `release`, `flick`, `click`, `scroll`, `type`, `key`, `homescreen`, `target [ios|android]`, `hidmode [usb|ble]`, `ptrmode [abs|rel]`, `result ID`, `logs`, `unpair`).
  - `...0005` (`net`, encrypted read): returns `{"mode":"none","ip":""}` for upstream app compatibility and to trigger iOS pairing.
- **USB Serial (`115200` baud):** `<id> <command>` lines including `0 status` and `0 target ios|android`.
- **NVS (`hid` namespace):** `target` (`0=ios`, `1=android`), `ble`, `abs`, `changed`, `blemap`, `gen`.

## Outputs
- **`target=ios`:**
  - `hidmode=usb`: TinyUSB HID mouse (`USBHIDMouse` or `AbsMouse` ID 10) + keyboard + consumer control.
  - `hidmode=ble`: Serial-only USB + 3-input BLE HID (`0x1812`: rel mouse ID 1, keyboard ID 2, consumer ID 3).
  - Status JSON emits `"target":"ios","hidm":"usb|ble","ptr":"rel|abs"`, `"abs":1` when `abs`, `"hid":"ok|off"` in BLE mode, and omits `"board"` and `"ota"`.
- **`target=android`:**
  - Serial-only USB (zero USB HID interfaces) + 4-input BLE HID created in handle order `{0,3,1,2}` (Digitizer Pen ID 1, rel mouse ID 4, keyboard ID 2, consumer ID 3).
  - Status JSON emits `"target":"android","board":"android","abs":1,"hid":"ok|off"`.
- **BLE `...0002` (`reply`) & `...0003` (`status`):** Command replies and 1 Hz JSON heartbeat.

## Layout
- Pure host-testable C/C++ logic (compiles on macOS without Arduino): `src/hid/{hid_target.h,hid_reports.h,cmd_parse.h,ptr_mode.h,arbiter.{h,c},pace.{h,c},type_budget.h,ble_hid_target.h}` and `src/log/logring.{h,c}`.
- ESP32-S3 Arduino sketch files: `phone_hid.ino`, `hid_mode.{h,cpp}`, `hid_dual.{h,cpp}`, `ble_hid.{h,cpp}`, `ble_link.{h,cpp}`, `abs_mouse.h`, `logbuf.{h,cpp}`, `usb_id.{h,cpp}`, `nimble_cfg.h`, `version.h`.

## How to Build & Test
- **Host unit tests (macOS, no Arduino required):**
  ```bash
  firmware/tests/run.sh
  ```
- **ESP32-S3 compile & flash (requires `arduino-cli`, `esp32:esp32@3.3.12`, and `NimBLE-Arduino@2.5.1`):**
  ```bash
  firmware/flash.sh --build-only
  firmware/flash.sh /dev/cu.usbmodemXXXX
  ```
- **Verification status (2026-12-15):** Host unit tests in `firmware/tests/run.sh` run on macOS; `phone_hid.ino` has **not yet been compiled for ESP32** (`arduino-cli` not installed) and **not yet tested on real hardware**.
