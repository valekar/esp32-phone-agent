---
plan_id: 01
plan_status: active
catalog_note: "MIT-only plan (v1.1) for one hands-only ESP32-S3 HID firmware (target ios|android) and unified phone/Mac capture + CLI/MCP control; Phase 1 firmware + host tests implemented, ESP32 compile and real-hardware verification pending."
---

# Plan 01 — Universal ESP32-S3 Phone Agent (MIT-Only, Hands-Only Board)

> **Version:** 1.1
> **Date:** 2026-12-15
> **Goal:** Build a 100% MIT-licensed universal phone agent with zero GPL code: one ESP32-S3 "hands-only" HID firmware (`firmware/phone_hid/`) for both iPhone and Android switched at run time (`target ios|android`), paired with on-phone screen capture (iOS 27+ `ScreenCaptureKit`, Android `MediaProjection`) and a later-phase Mac USB capture route (`AVFoundation`) for iPhones below iOS 27.
> **Status:** Active — Phase 1 firmware (`firmware/phone_hid/`), host unit tests (`firmware/tests/`), and licence gate (`scripts/check-licence.sh`) implemented; ESP32 compilation (`arduino-cli`) and real-hardware testing pending.

## Change Log

- **v1.1 (2026-12-15):** Pivoted to **MIT-only** per the maintainer's decision (zero GPL code now or later). Dropped all AirPlay / Wi-Fi video / FairPlay / RAOP / upstream OTA code. Scoped the ESP32-S3 board to **hands only** (USB + BLE HID + BLE command link in `firmware/phone_hid/`), added runtime `target ios|android` with explicit `"target"` status JSON, moved pre-iOS-27 eyes to a later-phase Mac-side USB `AVFoundation` capture route, added Clean-Room Requirement **TR-09**, added `docs/research/02-licence-audit.md`, and implemented Phase 1 + host tests.
- **v1.0 (2026-12-15):** Initial plan adopting upstream `hardware/hid_bridge` (`v0.2.18`) + Android `ble_hid.cpp` including `src/airplay/` (superseded due to GPL-3.0 in `src/airplay/`).

## Contents

0. [Final Goal and Success State](#0-final-goal-and-success-state)
1. [Requirements](#1-requirements)
2. [Diagnosis and Evidence](#2-diagnosis-and-evidence)
3. [Target Architecture](#3-target-architecture)
4. [UI and Workflow Contracts](#4-ui-and-workflow-contracts)
5. [Implementation Details](#5-implementation-details)
6. [Migration and Rollback](#6-migration-and-rollback)
7. [Implementation Checklist](#7-implementation-checklist)
8. [Acceptance and Verification](#8-acceptance-and-verification)
9. [Open Decisions and Limits](#9-open-decisions-and-limits)

## 0. Final Goal and Success State

After all phases complete:
- **One MIT-only hands-only firmware (`firmware/phone_hid/`):** Compiles once under `esp32:esp32@3.3.12` + `NimBLE-Arduino@2.5.1` (`default_8MB`) and flashes onto a standard 8 MB Seeed Studio XIAO ESP32S3. Contains zero Wi-Fi video, zero AirPlay, and zero GPL code.
- **Runtime phone-target switching (`target ios|android`):** Persisted in NVS (`hid/target`, defaulting to `ios`), selectable over BLE `cmd` or USB serial (`0 target ios|android`), rebooting in ~1 s and sending BLE Service Changed on reconnect so GATT/HID caches refresh.
  - `target=ios`: Upstream iOS USB HID (`rel` or `ptrmode abs`) or BLE HID (3-report relative mouse, keyboard, consumer), emitting `"target":"ios","hidm":"usb|ble","ptr":"rel|abs"` and omitting `"board"`.
  - `target=android`: BLE-only HID (zero USB HID interfaces on host) exposing the 4-input report map (report 1 Digitizer Pen 0–32767, report 4 relative mouse, report 2 keyboard, report 3 consumer, created in order `{0,3,1,2}`), emitting `"target":"android","board":"android","abs":1,"hid":"ok|off"`.
- **Eyes come from the phone (or Mac for iOS < 27):**
  - **iOS 27+ iPhones:** On-device `ScreenCaptureKit` (`reference/upstream/docs/screen-recording-device-test.md`, `ios/IPhoneAgent/Video/CaptureBackend.swift`).
  - **Android 6.0+:** On-device `MediaProjection` (`reference/upstream/android/app/`).
  - **iPhones below iOS 27 (iOS 16.4–26) & iPads:** Later-phase Mac-side USB capture route (iPhone plugged into the Mac via USB as an `AVFoundation` / CoreMediaIO capture device while the board supplies BLE HID).
- **Scope metadata (project rule):** Touches **iPhone (iOS 27+ on-device; iOS 16.4–26 via Mac USB capture)** and **Android (Android 6.0+)** paths with one unified firmware (`firmware/phone_hid/`). **Not yet compiled for ESP32 (`arduino-cli` not installed) and not yet tested on a real board or phone.** Every adapted file preserves MIT attribution (`LICENSE`, `NOTICE.upstream`, per-file header) and is logged in `map/log.md`.

**Non-goals for Plan 01:**
- Any AirPlay, RAOP, FairPlay, or mDNS-AirPlay implementation (strictly prohibited).
- Supporting 16 MB experimental boards (`--note4`, `--stopwatch`) before the 8 MB XIAO ESP32S3 path is proven.
- Bypassing iOS AssistiveTouch, iOS screen-recording consent, or Android MediaProjection consent dialogs.

## 1. Requirements

| ID | Priority | Requirement | Evidence / Source |
|---|---|---|---|
| **BR-01** | P0 | Entire ESP32 Phone Agent repository uses **MIT-only** source code with zero GPL code at any point, now or later. | Maintainer decision (2026-12-15); `docs/research/02-licence-audit.md` |
| **BR-02** | P0 | One 8 MB ESP32-S3 hands-only firmware image (`firmware/phone_hid/`) drives both iPhone and Android HID without re-flashing via runtime `target ios\|android`. | `CONTEXT.md:16-19`, `docs/research/01-upstream-inventory.md` |
| **BR-03** | P0 | Switching `target` is explicit, persisted in NVS without overwriting saved iOS `hidmode`/`ptrmode`, and recoverable over USB serial (`0 target ios\|android`). | `reference/upstream/docs/hid-mode-switch.md:21-22` |
| **BR-04** | P0 | Screen capture ("eyes") runs on-device on iOS 27+ (`ScreenCaptureKit`) and Android (`MediaProjection`), and via Mac USB `AVFoundation` capture in a later phase for pre-iOS-27 iPhones. | `reference/upstream/docs/screen-recording-device-test.md`, `ios/IPhoneAgent/Video/CaptureBackend.swift` |
| **BR-05** | P1 | Preserve upstream MIT attribution (`LICENSE`, `NOTICE.upstream`, per-file `Adapted from ...` + `SPDX-License-Identifier: MIT`); never edit `reference/upstream/`. | `CLAUDE.md:28-29`, `reference/upstream/NOTICE` |
| **BR-06** | P1 | Document hardware BOM and verify real-board compilation and end-to-end phone execution once hardware and `arduino-cli` are available. | `docs/getting-started.md:5-47` |
| **TR-01** | P0 | `firmware/phone_hid/` targets `esp32:esp32@3.3.12` + `NimBLE-Arduino@2.5.1` (`default_8MB`) with zero Wi-Fi/video buffers and zero upstream OTA code that pulls AirPlay. | `reference/upstream/.github/workflows/ci.yml:115-127`, `firmware/flash.sh` |
| **TR-02** | P0 | Upstream BLE command GATT service (`6e400001-...-0000` with `cmd`, `reply`, `status`, plus `video`/`net` compatibility stubs) and all HID commands (`ping`, `pace`, `reset`, `home`, `move`, `abs`, `press`, `press_for`, `release`, `flick`, `click`, `scroll`, `type`, `key`, `homescreen`, `result`, `logs`, `unpair`) remain supported. | `reference/upstream/docs/ble-protocol.md:7-56` |
| **TR-03** | P0 | In `target=ios`, USB HID (`rel` or `ptrmode abs`) and BLE HID (3-report relative) match upstream `v0.2.18` behavior; status JSON includes `"target":"ios"`, `"hidm"`, `"ptr"`, optional `"abs":1`, and omits `"board"` and `"ota"`. | `reference/upstream/hardware/hid_bridge/hid_bridge.ino:586-669` |
| **TR-04** | P0 | In `target=android`, firmware boots BLE-only (zero USB HID interfaces), exposes the 4-input BLE HID map (report 1 Digitizer Pen 0–32767, report 4 rel mouse, report 2 kbd, report 3 consumer, created in order `{0,3,1,2}`), and emits `"target":"android","board":"android","abs":1,"hid":"ok\|off"`. | `reference/upstream/android/firmware/hid_bridge/ble_hid.cpp:51-82`, `board_support.cpp:71-72` |
| **TR-05** | P0 | Switching `target`, `hidmode`, or `ptrmode` sets `changed=true` in NVS and triggers `sendServiceChangedIndication()` on the next encrypted BLE reconnect. | `reference/upstream/hardware/hid_bridge/ble_link.cpp:325-333`, `hid_mode.cpp:10-46` |
| **TR-06** | P0 | Pure logic (command parsing, target/hidmode resolution, HID report building, coordinate scaling, pace, arbiter, typing budget, logring) compiles cleanly on macOS with `c++` (`-fsanitize=address,undefined`) and passes `firmware/tests/run.sh`. | `firmware/phone_hid/src/`, `firmware/tests/run.sh` |
| **TR-07** | P1 | Later-phase `cli/` (`esp32agent`) routes strictly on `st["target"] == "android"` (fallback `st["board"] == "android"`), eliminating upstream's `"abs":1` collision and removing AirPlay decoding. | `reference/upstream/cli/internal/daemon/android.go:44-53` |
| **TR-08** | P1 | Later-phase Mac capture bridge captures pre-iOS-27 iPhones over USB (`AVFoundation` / CoreMediaIO) and feeds frames to the agent while the board drives HID. | `docs/research/02-licence-audit.md` |
| **TR-09** | P0 | **Clean-room & MIT-only licence gate:** Never open, read, grep, list, or copy `reference/upstream/{hardware,android/firmware}/hid_bridge/src/airplay/`; never write AirPlay, RAOP, FairPlay, or mDNS-AirPlay code; `scripts/check-licence.sh` enforces zero GPL/LGPL/AirPlay/FairPlay/Playfair occurrences outside `docs/` and `reference/`, plus `SPDX-License-Identifier: MIT` and upstream attribution headers on all adapted files. | `docs/research/02-licence-audit.md`, `scripts/check-licence.sh` |

### Effect on Permissions, Personal Data, Running Cost, and Public Surface
- **Permissions:** No jailbreak, root, adb, or Android AccessibilityService. iOS 27+ requires AssistiveTouch ON, Bluetooth pairing, and `ScreenCaptureKit` screen-sharing consent. Pre-iOS-27 iPhone (Mac route) requires AssistiveTouch ON, Bluetooth/USB HID pairing, and macOS USB device trust / screen-recording permission for the Mac capture tool. Android requires Bluetooth pairing, `BLUETOOTH_CONNECT`, foreground service (`mediaProjection` + `connectedDevice`), and per-task `MediaProjection` consent.
- **Personal data:** Screenshots go only to whichever vision model endpoint the user configures (local VLM or own API key). Never test on phones logged into banking/sensitive apps.
- **Running cost:** Hardware is one-time (~$7 XIAO ESP32S3 + USB-C data cable — UNVERIFIED live INR pricing). Inference cost is $0 with a local VLM or standard API token pricing for ~20–40 vision calls/task.
- **Public surface:** Public repository; nothing further pushed or published without the maintainer's approval. Repo source is 100% MIT (`LICENSE`, `NOTICE.upstream`) with zero GPL-3.0. Note: compiled `.bin` images link against Espressif's Arduino-ESP32 core (LGPL-2.1) and ESP-IDF / NimBLE-Arduino (Apache-2.0); see `docs/research/02-licence-audit.md`.

## 2. Diagnosis and Evidence

Evidence lives in `docs/research/01-upstream-inventory.md` (upstream `a1d76cc` technical audit) and `docs/research/02-licence-audit.md` (MIT-only licence audit & AirPlay removal tradeoffs).

### Key Findings
1. **Upstream `src/airplay/` is GPL-3.0 (UxPlay / playfair) in both firmware trees:** Both `hardware/hid_bridge/` and `android/firmware/hid_bridge/` include `src/airplay/` and start AirPlay unconditionally in `hid_bridge.ino`. Everything else in `hardware/hid_bridge/` and `android/firmware/hid_bridge/` is MIT (Henry Yuan / Zectrix Lab).
2. **Board-side AirPlay is removable without losing HID or the BLE command link:** On iOS 27+ (`CaptureBackend.swift`, `docs/screen-recording-device-test.md`) and Android (`MediaProjection`), the phone captures its own screen, so the board only needs USB/BLE HID + BLE GATT (`cmd`, `reply`, `status`). Pre-iOS-27 iPhones can be captured on a Mac over USB (`AVFoundation`) in a later phase.
3. **iOS + Android HID unify cleanly:** Android's functional delta over iOS `ble_hid.cpp` is ~60 lines (4-input report map `{0,3,1,2}`: pen ID 1 + rel mouse ID 4 + kbd ID 2 + consumer ID 3, plus pen/mouse dispatch). Unifying them behind NVS `hid/target` (`ios|android`) takes zero AirPlay and zero Wi-Fi code.
4. **Upstream `"abs":1` detection collision:** Checking `st["abs"] == 1` alone misclassifies iOS USB `ptrmode abs` as Android; emitting `"target":"ios"|"android"` explicitly resolves this.

### Capability Matrix

| Capability | Upstream iOS (`v0.2.18`) | Upstream Android (`v0.2.10`) | Plan 01 v1.1 (`firmware/phone_hid/`) |
|---|---|---|---|
| Repo Licence | MIT + **GPL-3.0** (`src/airplay/`) | MIT + **GPL-3.0** (`src/airplay/`) | **100% MIT source (zero GPL)** |
| iOS USB HID (`rel` + `abs`) | Yes | No | Yes (`target=ios, hidmode=usb`) |
| iOS BLE HID (`rel`) | Yes | No (pen map) | Yes (`target=ios, hidmode=ble`) |
| Android BLE HID (pen + mouse) | No | Yes | Yes (`target=android`) |
| Runtime `target ios\|android` | No | No | Yes (NVS `hid/target` + reboot + Service Changed) |
| AirPlay / Wi-Fi video | Yes (GPL-3.0) | Yes (GPL-3.0, unused) | **Removed** (eyes on phone / Mac USB route) |
| Host Unit Tests (no Arduino) | Partial (`src/` C modules) | None | Yes (`firmware/tests/run.sh`, ASan+UBSan) |

### Current-State vs Target Transition

```mermaid
flowchart TD
    Up_iOS["Upstream hardware/hid_bridge (MIT + GPL-3.0 AirPlay)"] -->|"Drop AirPlay/Wi-Fi/OTA; extract pure HID + BLE"| FW["firmware/phone_hid/ (100% MIT Hands-Only)"]
    Up_And["Upstream android/firmware/hid_bridge (MIT + GPL-3.0 AirPlay)"] -->|"Adopt 4-input BLE pen+mouse map only"| FW
    Up_Air["Upstream src/airplay/ (GPL-3.0)"] -.->|"CLEAN-ROOM EXCLUDED"| X["Never read, listed, grepped, or copied"]
    FW -->|"Host C++ tests"| Tests["firmware/tests/run.sh (ASan + UBSan)"]
    FW -->|"Licence gate"| Gate["scripts/check-licence.sh"]
```

## 3. Target Architecture

```mermaid
flowchart TD
    Agent["Agent / App / CLI (Later Phases)"] -->|"BLE cmd/reply/status or USB serial"| Board["XIAO ESP32S3: firmware/phone_hid/ (100% MIT Hands-Only)"]
    Board -->|"target=ios (USB rel/abs or BLE rel)"| iPhone["iPhone"]
    Board -->|"target=android (BLE Pen + Mouse + Kbd + Consumer)"| Android["Android Phone"]
    iPhone -->|"iOS 27+: ScreenCaptureKit (on-device)"| Eyes_iOS27["On-phone eyes"]
    iPhone -->|"iOS < 27 / iPad: USB cable (Phase 4)"| MacCap["Mac AVFoundation USB Capture -> Agent"]
    Android -->|"Android 6+: MediaProjection (on-device)"| Eyes_And["On-phone eyes"]
```

### Target Repository Tree

```text
esp32-phone-agent/
├── CLAUDE.md / CONTEXT.md / LICENSE / NOTICE.upstream
├── docs/
│   ├── ACTIVE.md
│   ├── getting-started.md
│   ├── research/
│   │   ├── 01-upstream-inventory.md
│   │   └── 02-licence-audit.md                    # Phase 1: Licence inventory & AirPlay tradeoff
│   └── planning/
│       └── 01-final-universal-phone-agent-plan.md # v1.1 MIT-only plan
├── firmware/                                      # Phase 1: MIT-only hands-only firmware
│   ├── flash.sh                                   # arduino-cli build/flash + nimble_cfg.h
│   ├── phone_hid/
│   │   ├── CONTEXT.md                             # Inputs, outputs, build instructions
│   │   ├── phone_hid.ino                          # Sketch: BLE GATT + USB/BLE HID + serial CLI
│   │   ├── version.h / nimble_cfg.h / usb_id.{h,cpp}
│   │   ├── abs_mouse.h / hid_mode.{h,cpp} / hid_dual.{h,cpp}
│   │   ├── ble_hid.{h,cpp} / ble_link.{h,cpp} / logbuf.{h,cpp}
│   │   └── src/
│   │       ├── hid/{arbiter.{h,c},pace.{h,c},ptr_mode.h,type_budget.h,ble_hid_target.h,hid_target.h,hid_reports.h,cmd_parse.h}
│   │       └── log/logring.{h,c}
│   └── tests/                                     # Phase 1: Mac host tests (no Arduino)
│       ├── run.sh
│       ├── test_hid_target.cpp
│       ├── test_hid_reports.cpp
│       └── test_cmd_parse.cpp
├── scripts/
│   └── check-licence.sh                           # Phase 1: Clean-room & SPDX/attribution checker
├── cli/                                           # Phase 3 (planned): MIT Go CLI/MCP
├── mac_capture/                                   # Phase 4 (planned): AVFoundation USB capture
├── map/                                           # Edit map cards + log
└── reference/upstream/                            # Read-only upstream clone (a1d76cc)
```

## 4. UI and Workflow Contracts

### Supported Mode Matrix (`firmware/phone_hid/`)

| `target` (NVS `hid/target`) | `hidmode` (NVS `hid/ble`) | `ptrmode` (NVS `hid/abs`) | USB Descriptor | BLE HID Report Map | Status JSON Key Fields |
|---|---|---|---|---|---|
| `ios` (default) | `usb` (default) | `rel` (default) or `abs` | CDC + Mouse (`rel` or `AbsMouse`) + Kbd + Consumer | Off (no `0x1812` adv) | `"target":"ios","hidm":"usb","ptr":"rel\|abs"`, `"abs":1` iff `abs`, **no `"board"`**, **no `"ota"`** |
| `ios` | `ble` | `rel` (forced per `ptr_mode.h`) | CDC serial only | 3 inputs: rel mouse (1), kbd (2), consumer (3) | `"target":"ios","hidm":"ble","ptr":"rel","hid":"ok\|off"`, **no `"board"`**, **no `"ota"`** |
| `android` | Forced `ble` at runtime (`hid/ble` preserved) | Pen + rel mouse | CDC serial only | 4 inputs `{0,3,1,2}`: pen (1), mouse (4), kbd (2), consumer (3) | `"target":"android","board":"android","abs":1,"hid":"ok\|off"`, **no `"hidm"`**, **no `"ota"`** |

### User Journeys
1. **Switch `ios` → `android`:** Disconnect iPhone BT (if previously bonded), send `target android` over BLE `cmd` or `0 target android` over USB serial. Board writes `hid/target=1`, sets `hid/changed=true`, replies `ok android, restarting`, reboots in ~0.5 s into Android 4-input BLE pen+mouse mode, and sends Service Changed on reconnect.
2. **Switch `android` → `ios`:** Disconnect Android BT, send `target ios` (or `0 target ios` over USB serial). Board restores saved `hid/ble` (`usb` or `ble`) and `hid/abs` (`rel` or `abs`) and sends Service Changed on reconnect.
3. **USB serial recovery:** `0 status`, `0 target ios|android`, `0 hidmode usb|ble`, `0 ptrmode rel|abs`, `0 unpair` always work over USB serial regardless of BLE bonding state.

## 5. Implementation Details

### Phase 1 File Mapping (`firmware/phone_hid/`)
- `src/hid/hid_target.h`: `HidTarget`, `HidBleMapId`, `hid_resolve_boot()`, `hid_ble_map_changed()`, `hid_target_parse()`, `hid_target_name()`.
- `src/hid/hid_reports.h`: coordinate clamping (`0..32767`), normalized float scaling, relative-to-abs stepping, bounded glide steps (`MIN_STEP=64`, `MAX_REPORTS=250`), report byte builders (rel mouse, abs mouse, pen digitizer, consumer, 8-byte keyboard via `hid_key_press`).
- `src/hid/cmd_parse.h`: `<id> <cmd>` frame splitter, verb/range parser (`hid_parse_cmd`), key name lookup (`hid_key_name_code`), and full/compact status JSON formatter (`hid_format_status_json`, explicitly emitting `"target"` and keeping compact status <= 182 B).
- `hid_mode.{h,cpp}` & `hid_dual.{h,cpp}`: NVS `"hid"` persistence (`"target"`, `"ble"`, `"abs"`, `"changed"`, `"blemap"`, `"gen"`) and pre-`app_main()` static USB descriptor selection (zero USB HID interfaces in `android` or `ios` BLE).
- `ble_hid.{h,cpp}`: unified 3-input iOS (rel/abs) and 4-input Android (pen ID 1 + mouse ID 4 + kbd ID 2 + consumer ID 3 in `{0,3,1,2}` order) BLE HID service with `BleHidTarget` session isolation and 5 s idle-press release.
- `ble_link.{h,cpp}`: lean hands-only BLE GATT (`0000` service with `cmd`/`reply`/`status` plus minimal `video`/`net` compatibility stubs), 3-minute pairing window, `blephone` trusted-phone list, Service Changed on `hid_mode_changed()`, PSRAM queues, and 1 s status heartbeat.
- `phone_hid.ino`: command dispatch, watchdog-safe `typeText()`, `press_for` timeout, last-8 `result` cache, `arbiter` single-controller policy, and non-blocking USB serial `0 ...` commands.

### Later Phases (Phases 3–4, Planned Only)
- **App updates (Phase 3):** Build iOS app with Xcode 27+ `ScreenCaptureKit` enabled (`IA_SCREEN_CAPTURE=1`) and surface `target ios|android` UI in iOS/Android settings.
- **MIT `cli/` (Phase 3):** Adopt MIT `reference/upstream/cli/` without H.264/AirPlay packages; detect target unambiguously from `st["target"]` (`"ios"` vs `"android"`).
- **Mac USB Capture Route (Phase 4):** Add `mac_capture/` using macOS `AVFoundation` / CoreMediaIO (`AVCaptureDevice` / `AVCaptureSession` for connected USB iPhones) so iOS 16.4–26 iPhones and iPads can stream screenshots to the agent over USB while the ESP32-S3 handles BLE HID.

## 6. Migration and Rollback

- **Read-only upstream:** `reference/upstream/` remains unmodified at `a1d76cc`.
- **NVS compatibility:** Existing NVS keys (`hid/ble`, `hid/abs`, `hid/changed`, `hid/blemap`, `hid/gen`, `blephone/a`) remain compatible; missing `hid/target` defaults to `0` (`ios`).
- **No accidental upstream OTA:** Status JSON omits `"ota"`, and the firmware includes no Wi-Fi OTA listener.
- **Board rollback:** Flash via USB-C using `firmware/flash.sh` (or another sketch) at any time; `default_8MB` partition layout is standard.

## 7. Implementation Checklist

### Phase 1 — MIT-Only Audit, Plan v1.1 & Hands-Only Firmware (Current Deliverable)
- [x] **1.1** Write `docs/research/02-licence-audit.md` documenting every upstream area's licence, the clean-room rule, and AirPlay removal tradeoffs.
- [x] **1.2** Revise Plan 01 to v1.1 (`docs/planning/01-final-universal-phone-agent-plan.md`).
- [x] **1.3** Create `firmware/phone_hid/` (pure logic in `src/`, Arduino ESP32-S3 sketch, `CONTEXT.md`, and `firmware/flash.sh`) with Henry Yuan MIT attribution + `SPDX-License-Identifier: MIT`, zero Wi-Fi video, and zero GPL code.
- [x] **1.4** Create host unit tests in `firmware/tests/` and `firmware/tests/run.sh` (compiled with macOS `c++` + ASan/UBSan) and verify they pass.
- [x] **1.5** Create `scripts/check-licence.sh` and verify it passes alongside `grep -rniE "airplay|fairplay|playfair|GPL" firmware scripts`.
- [x] **1.6** Create `map/objects/firmware-phone-hid.md` and `map/objects/licence-boundary.md`, update `map/CLAUDE.md`, `map/log.md`, and `docs/ACTIVE.md`.

### Phase 2 — ESP32 Toolchain Compile & Hardware Baseline
- [ ] **2.1** Acquire Seeed Studio XIAO ESP32S3 (standard, 8 MB flash + 8 MB OPI PSRAM, external antenna) and USB-C data cable.
- [ ] **2.2** Install `arduino-cli`, `esp32:esp32@3.3.12`, and `NimBLE-Arduino@2.5.1`; run `firmware/flash.sh --build-only` and record binary size vs `default_8MB`.
- [ ] **2.3** Flash `firmware/phone_hid/` onto the board and verify USB serial `0 status` and `0 target ios|android` switching.

### Phase 3 — App & MIT CLI Control Layer
- [ ] **3.1** Verify iOS 27+ `ScreenCaptureKit` capture build (`docs/screen-recording-device-test.md`) and Android `MediaProjection` compatibility with `firmware/phone_hid/` (`target` status field).
- [ ] **3.2** Adopt `cli/` (`esp32agent`) in MIT-only form (no AirPlay paths), reading `st["target"]` and adding `esp32agent target [ios|android]`.

### Phase 4 — Mac-Side USB Capture Route (Pre-iOS-27 iPhones & iPads)
- [ ] **4.1** Implement Mac `AVFoundation` / CoreMediaIO USB iPhone frame capture (`mac_capture/`) and wire it to `cli/` so pre-iOS-27 iPhones work with `target=ios` BLE HID.

### Phase 5 — Real-Board & Real-Phone Verification & Closeout
- [ ] **5.1** Verify end-to-end tasks on real iPhone (`target ios`: USB rel/abs, BLE rel) and real Android (`target android`: BLE pen+mouse) without re-flashing.
- [ ] **5.2** Update `docs/getting-started.md`, `CONTEXT.md`, `docs/ACTIVE.md`, `map/`, and move Plan 01 to `docs/completed/`.

## 8. Acceptance and Verification

| Req ID | Verification Method | Evidence Location |
|---|---|---|
| BR-01, BR-05, TR-09 | `scripts/check-licence.sh` + clean-room grep | `docs/research/02-licence-audit.md`, `scripts/check-licence.sh` |
| TR-06 | `firmware/tests/run.sh` (ASan + UBSan on macOS `c++`) | `firmware/tests/` |
| BR-02, BR-03, TR-01..TR-05 | `firmware/flash.sh --build-only` + Phase 2 & 5 real-hardware runs | Pending Phase 2/5 |
| BR-04, TR-07, TR-08 | Phase 3 & 4 app/CLI/Mac capture verification | Pending Phase 3/4 |

### Actual Checks Run (2026-12-15)
- `firmware/tests/run.sh`: passed (`ALL HOST TESTS PASSED (3 suites, ASan+UBSan clean)`).
- `scripts/check-licence.sh`: passed (`PASS: MIT-only & clean-room licence check passed (58 non-doc files scanned)`).
- `grep -rniE "airplay|fairplay|playfair|GPL" firmware scripts`: matched only `scripts/check-licence.sh:19` (`FORBIDDEN_RE=...`).
- **Not run:** `firmware/phone_hid/phone_hid.ino` has **not been compiled for ESP32** (`arduino-cli` is not installed on this Mac) and has **not been tested on a real ESP32-S3 board or phone**.

## 9. Open Decisions and Limits

### Open Decisions for the maintainer
1. **USB VID/PID for `firmware/phone_hid/usb_id.h`:** Upstream uses Espressif VID `0x303A` / PID `0x841F` (granted to Manina AI in `espressif/usb-pids#493`). Our Phase 1 `usb_id.h` keeps default Espressif VID/PID unless overridden via build flags (`-DPHONE_HID_USB_VID` / `-DPHONE_HID_USB_PID`), avoiding unauthorized reuse of Manina's PID while still overriding `product_name` / `manufacturer_name`. Confirm whether to request our own PID or keep default.
2. **Pre-iOS-27 iPhone priority:** Confirm whether iOS 27+ `ScreenCaptureKit` is sufficient for initial iPhone testing, or whether Phase 4 Mac `AVFoundation` USB capture should be prioritized immediately after Phase 2.
3. **Compiled binary distribution & Arduino-ESP32 LGPL-2.1:** Repo source is 100% MIT, while `arduino-cli` links Arduino-ESP32 (LGPL-2.1). Confirm that local/personal flashing is the Plan 01 target and any future public `.bin` release will either satisfy LGPL-2.1 relinking or port to pure Apache-2.0 ESP-IDF.

### Top Risks & Limits
- **Sketch not yet ESP32-compiled:** Syntax/API compatibility against `esp32:esp32@3.3.12` and `NimBLE-Arduino@2.5.1` is unverified until `arduino-cli` is installed in Phase 2.
- **iOS 27 `ScreenCaptureKit` unknowns:** Upstream documented potential App Store Connect rejection of `UIBackgroundModes: screen-capture` and Personal Team provisioning limits for `com.apple.developer.screen-recording` (`reference/upstream/docs/screen-recording-device-test.md:101-106`).
- **BLE GATT/HID cache stickiness across targets:** Real iOS and Android phones must confirm `sendServiceChangedIndication()` refreshes the HID report map cleanly without re-pairing.
- **Pre-iOS-27 iPhones require a Mac:** Without AirPlay, iPhones below iOS 27 cannot run a standalone phone-only loop until Mac USB capture (Phase 4) is built.

## Closeout

Keep `plan_id: 01`. Upon completion of Phase 5, update `plan_status` to `completed`, `docs/ACTIVE.md`, `map/` cards, and `map/log.md`, and move this file to `docs/completed/01-final-universal-phone-agent-plan.md`.
