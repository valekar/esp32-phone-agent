# What this system is

## The loop
An agent on the phone (or on a Mac) looks at the phone's screen, asks a vision model for the next step, and tells
the ESP32-S3 board to do it. The board is a real accessory to the phone: a USB or Bluetooth mouse, keyboard or
touch pen. No jailbreak, root, adb or Accessibility service is needed.

| Part | iPhone (upstream `hardware/`, `ios/`) | Android (upstream `android/`) |
|---|---|---|
| Eyes | Screen Mirroring (AirPlay) to the board, which forwards H.264 over TCP :7201 | The app captures the screen itself (MediaProjection) |
| Hands | USB or BLE HID mouse + keyboard; AssistiveTouch turns clicks into taps | BLE HID touch pen + mouse + keyboard |
| Brain | iOS app (Swift) runs planner + actor models | Android app (Kotlin) runs the same loop |
| Firmware | `hardware/hid_bridge` (AirPlay receiver + HID) | `android/firmware/hid_bridge` (HID only, no AirPlay) |
| From a computer | `esp32agent` CLI / MCP over BLE or Wi-Fi | Same CLI; upstream Manina CLI uses adb |

## What "universal" means here (decided 2026-12-15)
**MIT only, no GPL.** Upstream's AirPlay receiver (`src/airplay/`, GPL-3.0) is never read, copied or reimplemented
(clean-room rule, enforced by `scripts/check-licence.sh`). So:
- **The board is only the hands:** `firmware/phone_hid/`, one image, `target ios|android` saved on the board.
- **The phone supplies the eyes:** iOS 27+ ScreenCaptureKit, Android MediaProjection. iPhones below iOS 27 need a
  Mac capture route (later phase). No AirPlay audio.
- Licence details: `docs/research/02-licence-audit.md`. Plan: `docs/planning/01-final-universal-phone-agent-plan.md` v1.1.

## Status
See `docs/ACTIVE.md`.
