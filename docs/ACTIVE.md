# Active plans

| Plan | Status | Next step |
|---|---|---|
| [01 — Universal phone agent](planning/01-final-universal-phone-agent-plan.md) | **v1.1 (MIT-only, hands-only board).** Phase 1 implemented: `docs/research/02-licence-audit.md`, `firmware/phone_hid/`, `firmware/flash.sh`, `firmware/tests/run.sh` (host ASan+UBSan passing), `scripts/check-licence.sh` (passing). **Not yet compiled for ESP32 (`arduino-cli` not installed) or tested on real hardware.** | Acquire XIAO ESP32S3, install `arduino-cli` (`esp32:esp32@3.3.12` + `NimBLE-Arduino@2.5.1`), run `firmware/flash.sh --build-only` (Phase 2); confirm §9 open decisions |

**2026-12-15 10:55 IST — ESP32 build passes.** `firmware/flash.sh --build-only` (arduino-cli 1.6.0, esp32:esp32@3.3.12, NimBLE-Arduino 2.5.1) exits 0: sketch 680,543 bytes (20% of 3,342,336), globals 79,720 bytes (24%). Host tests and licence check pass. Not yet flashed or tried on a phone.
