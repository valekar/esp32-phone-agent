# Getting started: buy a board and control a phone

Written 2026-12-15 from upstream ESP32 iPhone Agent (commit a1d76cc). Prices and links are upstream's; check them before buying.

## 1. What to buy (about ₹1,000–1,500 in all)

| Item | Which one | Why |
|---|---|---|
| ESP32-S3 board | **Seeed Studio XIAO ESP32S3, standard version with external antenna** (8 MB PSRAM). Not the "Sense" version. About $7 at Seeed; Indian electronics resellers also stock it (check it says ESP32S3, not ESP32C3). | The one-click web flasher supports it, and both upstream firmwares target it. The "Plus" works but must be flashed from source. |
| USB-C data cable | A short USB-C to USB-C **data** cable (not charge-only). Plus a USB-C to USB-A cable if your Mac port needs it. | Flashing from the Mac; USB mode to a USB-C iPhone. |
| Power (optional) | Any USB power bank or charger | In Bluetooth mode the board only needs power, not the phone's port. |
| Phone | iPhone 8 or newer on iOS 16.4+, or Android 6.0+ (Play build 7.0+) | A spare or test phone is best: the agent taps for real. |
| Case (optional) | 3D print `reference/upstream/hardware/case/manina-xiao-esp32s3-case.3mf` | Protects the board. |

Lightning iPhones (8 to 14): use Bluetooth mode with the board on a power bank (or a Lightning camera adapter for USB).

## 2. Fastest first experiment (no code, ~15 minutes)

**iPhone**
1. Plug the board into the Mac. In Chrome or Edge open `manina.ai/install` and flash it (about 30 s).
2. Install **Manina AI** from the App Store (or the TestFlight beta).
3. Follow the 4 in-app steps: pair over Bluetooth, Screen Mirroring to *ESP32 Agent*, turn on AssistiveTouch (it calibrates itself), pick the free AI line or paste your own vision-model key.
4. Type a goal such as "Open Settings and go to Wi-Fi" and tap Start.

**Android**
1. The Android path uses a different firmware (`android/firmware`, Bluetooth touch pen; no AirPlay, the app captures the screen itself). Flash it from source (section 3) unless the web flasher offers an Android image.
2. Install **Manina AI** from Google Play, or the open-source APK from upstream's releases (bring your own model key).
3. Settings › Board › Pair a board, confirm in Android's dialog. On Android 6 phones tap Calibrate pointer once.
4. Type a task, tap Run, allow screen capture.

**Privacy:** the free AI line sends screenshots of your phone to Manina's servers. For anything personal use the open-source build with your own model key, and read `reference/upstream/docs/privacy.md` first.

## 3. From source (what this project builds on)

On the Mac:
```bash
brew install arduino-cli
arduino-cli core install esp32:esp32@3.3.0   # upstream needs ESP32 core 3.3.x; check the exact patch version upstream uses
arduino-cli lib install "NimBLE-Arduino@2.5.1"
```
- **iPhone firmware:** `reference/upstream/hardware/flash.sh [serial port]` (always use the script; it applies the BLE buffer sizes). One image carries both USB and BLE HID; switch with `hardware/tools/hidmode.py usb|ble`.
- **Android firmware:** `reference/upstream/android/firmware/build.sh <serial port>`.
- **iOS app:** XcodeGen from `ios/project.yml`; a free Apple ID works. Copy `ios/Config/Local.xcconfig.example` to `Local.xcconfig`, set your team and bundle id.
- **Android app:** `android/` with Gradle, `oss` flavour.
- **From a coding agent instead of the phone app:** `npx -y esp32agent mcp` (board firmware 0.2.2+) drives the board over Bluetooth or Wi-Fi from the Mac.

Switching one board between iPhone and Android today means **re-flashing** it. Removing that is this project's first goal (plan 01).

## 4. What is still unknown
- Whether the web flasher offers the Android firmware: not checked.
- The exact ESP32 Arduino core patch version: check upstream's CI before installing.
