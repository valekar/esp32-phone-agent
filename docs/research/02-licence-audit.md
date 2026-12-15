# 02 — Licence Audit & Clean-Room Boundary

> **Date:** 2026-12-15
> **Upstream:** `https://github.com/onehumanbeing/esp32-iphone-agent` (pinned at commit `a1d76cc81486d295c9c1f3661446edc3a7554f29` in `reference/upstream/`)
> **Policy (decided by the maintainer, 2026-12-15):** ESP32 Phone Agent is **MIT-only** — zero GPL code at all, now or later.

## 1. Upstream Area Licence Inventory

| Upstream Path | Licence | Author / Source | Used Here? | Notes & Evidence |
|---|---|---|---|---|
| `hardware/hid_bridge/` (excluding `src/airplay/`) | MIT (and MIT for `note4_battery.h`) | Henry Yuan; Zectrix Lab (`LICENSE-ZECTRIX`) | **Yes — selective** | Adapted into `firmware/phone_hid/` for HID (`hid_dual`, `ble_hid`, `abs_mouse`, `hid_mode`, `src/hid/`), BLE GATT command link (`ble_link`), ring log (`logbuf`, `src/log/`), and USB ID wrapper. Wi-Fi video, OTA, StopWatch, Note 4 dropped. |
| `hardware/hid_bridge/src/airplay/` | **GPL-3.0** | UxPlay / playfair port (`README.md:287`, `CONTRIBUTING.md:24`, `ios/IPhoneAgent/UI/AboutView.swift:138`) | **NEVER — prohibited** | Clean-room exclusion: never opened, read, listed, grepped, or copied. |
| `android/firmware/hid_bridge/` (excluding `src/airplay/`) | MIT | Henry Yuan (`android/README.md:234`, `LICENSE`) | **Yes — selective** | Adapted only the 4-input Android BLE HID pen digitizer + relative mouse report map and dispatch from `ble_hid.cpp` and `"board":"android"` status convention from `board_support.cpp`. |
| `android/firmware/hid_bridge/src/airplay/` | **GPL-3.0** | Same UxPlay / playfair port | **NEVER — prohibited** | Upstream `android/README.md:234` omits mentioning GPL-3.0 even though `android/firmware/hid_bridge/` includes `src/airplay/`. Clean-room excluded. |
| `hardware/tests/`, `hardware/tools/` | MIT | Henry Yuan (`LICENSE`, `NOTICE`) | **Yes — selective** | Pure-C/C++ HID test patterns (`test_hid_keys.cpp`, `test_ptr_mode.cpp`) and `flash.sh` build conventions adapted without AirPlay/Wi-Fi/OTA tests. |
| `ios/` | MIT | Henry Yuan (`LICENSE`, `NOTICE`; Store-only files outside public repo) | **Reference / later phase** | Notably `ios/IPhoneAgent/Video/CaptureBackend.swift` and `docs/screen-recording-device-test.md` for iOS 27+ `ScreenCaptureKit`. |
| `android/app/` | MIT | Henry Yuan (`LICENSE`, `NOTICE`) | **Reference / later phase** | Captures Android screen natively via `MediaProjection` (`capture/`). |
| `cli/` | MIT | Henry Yuan (`LICENSE`, `NOTICE`) | **Later phase** | Go CLI/MCP (`esp32agent`); will be adapted without AirPlay video paths and reading explicit `"target"` status. |
| `prompts/`, `docs/`, `harness/`, `android/harness/`, `integrations/`, `spikes/` | MIT | Henry Yuan (`LICENSE`, `NOTICE`) | **Reference / later phase** | Used as protocol/docs reference (`docs/ble-protocol.md`, `docs/hid-mode-switch.md`, `docs/bluetooth-hid.md`, `docs/screen-recording-device-test.md`). |
| `skills/` | MIT-0 | Henry Yuan (`skills/LICENSE`) | **Optional reference** | Permissive MIT No Attribution. |
| `server/` | MIT wrapper around external UxPlay | Henry Yuan (`server/README.md`) | **No** | Legacy v0.1.0 Python + UxPlay server; not used. |

### External Compile-Time Toolchains (Not Vendored in Repo)

Our repository source files are 100% MIT (`LICENSE` + `NOTICE.upstream`). When compiled for an ESP32-S3 with `arduino-cli` (`firmware/flash.sh`), the external SDKs linked into the firmware binary carry their own upstream open-source licences (cited from `reference/upstream/ios/IPhoneAgent/UI/AboutView.swift:139` and `reference/upstream/README.md:286`):
- `esp32:esp32@3.3.12`: Arduino-ESP32 core is **LGPL-2.1**, ESP-IDF is **Apache-2.0**, and TinyUSB is **MIT**.
- `NimBLE-Arduino@2.5.1`: **Apache-2.0**.

If compiled firmware binaries are ever distributed publicly, LGPL-2.1 requires allowing relinking against modified Arduino-ESP32 libraries (or later porting the sketch to pure Apache-2.0 ESP-IDF if strict static-binary permissiveness is required). Neither toolchain introduces any GPL-3.0 code.

## 2. Clean-Room Rule

1. **Never open, read, grep, list, or copy** anything under:
   - `reference/upstream/hardware/hid_bridge/src/airplay/`
   - `reference/upstream/android/firmware/hid_bridge/src/airplay/`
2. **Never write** any AirPlay, RAOP, FairPlay, or mDNS-AirPlay code in this repository.
3. **Search discipline:** Any `grep` / `rg` against `reference/upstream/` must pass `--exclude-dir=airplay`.
4. **Automated enforcement:** `scripts/check-licence.sh` checks every non-doc/non-reference file in the repo for forbidden GPL/LGPL/AirPlay/FairPlay/Playfair terms and verifies `SPDX-License-Identifier: MIT` and Henry Yuan attribution headers on all adapted files.

## 3. What We Lose and Tradeoffs of Dropping AirPlay

| Capability | With AirPlay (Upstream) | MIT-Only Hands-Only (Here) | Impact & Mitigation |
|---|---|---|---|
| **iPhone on iOS 27+** | AirPlay Screen Mirroring or `ScreenCaptureKit` | **On-device `ScreenCaptureKit`** (`CaptureBackend.swift`, `docs/screen-recording-device-test.md`) | **Better on-device path:** no Wi-Fi, hotspot, or Screen Mirroring needed. Subject to upstream-documented iOS 27 unknowns (`com.apple.developer.screen-recording` entitlement provisioning on Personal Teams, App Store Connect acceptance of `UIBackgroundModes: screen-capture`, long background runs, and iPad exclusion). |
| **iPhone below iOS 27 (iOS 16.4–26) & iPads** | AirPlay Screen Mirroring to ESP32-S3 | **Mac-side USB capture route** (later phase: iPhone connected over USB as an `AVFoundation` / CoreMediaIO capture device) | **Main tradeoff:** pre-iOS-27 iPhones and iPads lose standalone phone-only screen capture without a Mac. Planned in Phase 4 alongside the board's BLE/USB HID hands. |
| **Android 6.0+** | `MediaProjection` on phone | **`MediaProjection` on phone** (unchanged) | **Zero loss.** |
| **Phone Audio ("Listen to phone audio")** | AirPlay AAC-ELD audio stream -> `Heard` transcripts | **Removed** | AirPlay audio (`"aud"`, `hear`/`heard`) is dropped; any future audio capture must come from phone/Mac-side capture. |
| **Board RAM, Flash & Boot Simplicity** | Wi-Fi AP/STA + mDNS + RTSP + H.264 GOP buffer (~20 KB+ internal RAM pressure, ~31 KB floor) | **HID + BLE command link only** (no Wi-Fi, no video buffers, no OTA listener) | Simpler attack surface, lower power/heat, higher free internal RAM, and 100% MIT source tree. |
