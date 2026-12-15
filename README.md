# ESP32 Phone Agent

One ESP32-S3 board that lets an AI agent use a real phone, **iPhone or Android**, like a person. The board is the
agent's hands: it pairs with the phone as a Bluetooth (or USB) mouse, touch pen and keyboard and taps, swipes and
types. The phone's own app records the screen and asks a vision model what to do next. No jailbreak, root or adb.

**Based on [ESP32 iPhone Agent](https://github.com/onehumanbeing/esp32-iphone-agent) by Henry Yuan** (MIT).
Files adapted from it carry its notice; see `LICENSE` and `NOTICE.upstream`.

## Status
Early. The universal firmware (`firmware/phone_hid/`) compiles for the XIAO ESP32S3 and its host tests pass. It has
**not yet been tested on a real board or phone**. The phone apps come next (see `docs/planning/`).

## What is different from upstream
- **One firmware for both phones.** Pick the phone at run time over serial or Bluetooth: `0 target ios` or
  `0 target android`. The board saves it and restarts. No re-flashing.
- **MIT only.** Upstream's AirPlay receiver is GPL-3.0; this project does not use, copy or reimplement it.
  The board no longer receives the screen. The phone records it itself (iOS 27+ ScreenCaptureKit, Android
  MediaProjection). iPhones below iOS 27 will need a Mac capture route (planned). `scripts/check-licence.sh` enforces this.

## Hardware
- Seeed Studio XIAO ESP32S3, standard version with external antenna (8 MB PSRAM), not "Sense".
- A USB-C **data** cable. Optional: a power bank for Bluetooth mode.
- Full guide: [docs/getting-started.md](docs/getting-started.md).

## Build and flash
```bash
brew install arduino-cli
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.3.12
arduino-cli lib install "NimBLE-Arduino@2.5.1"
cd firmware
./flash.sh --build-only   # compile only
./flash.sh                # compile and flash a connected board
tests/run.sh              # host unit tests (no board needed)
```

## Licence
MIT (`LICENSE`). A compiled firmware image also contains the Arduino-ESP32 core (LGPL-2.1) and NimBLE-Arduino
(Apache-2.0); the source and build script here let anyone rebuild it. Details: `docs/research/02-licence-audit.md`.
