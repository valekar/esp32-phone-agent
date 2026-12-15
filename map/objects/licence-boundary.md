# Object: MIT-Only Licence Boundary & Clean-Room Rule

- **Owns:** `docs/research/02-licence-audit.md`, `scripts/check-licence.sh`, and MIT attribution invariants across `firmware/` and `scripts/`.
- **Policy (maintainer decision, 2026-12-15):** ESP32 Phone Agent uses **MIT-only** source code — zero GPL code at any time, now or later.

## Clean-Room Rule
1. **Never open, read, grep, list, or copy** anything under `reference/upstream/hardware/hid_bridge/src/airplay/` or `reference/upstream/android/firmware/hid_bridge/src/airplay/` (GPL-3.0, UxPlay / playfair).
2. **Never write** AirPlay, RAOP, FairPlay, or mDNS-AirPlay code in this repository.
3. Always pass `--exclude-dir=airplay` when searching `reference/upstream/`.
4. Every adapted upstream file starts with:
   - `// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent` (or `# Adapted from ...` in `.sh`)
   - `SPDX-License-Identifier: MIT`

## Automated Gate
- Run `scripts/check-licence.sh`: verifies root `LICENSE` + `NOTICE.upstream`, fails on GPL/LGPL/AirPlay/FairPlay/Playfair terms in any non-doc file (`docs/`, `map/`, `CONTEXT.md`, `reference/` excluded), and verifies `SPDX-License-Identifier: MIT` + upstream attribution headers in `firmware/` and `scripts/`.
- **Toolchain caveat (not vendored in repo):** Compiling with `arduino-cli` links external `esp32:esp32@3.3.12` (Arduino-ESP32 is LGPL-2.1, ESP-IDF is Apache-2.0) and `NimBLE-Arduino@2.5.1` (Apache-2.0). See `docs/research/02-licence-audit.md`.
