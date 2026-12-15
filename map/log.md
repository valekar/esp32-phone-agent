# Map log (IST, newest first)

- 2026-12-15: ESP32 compile fixed: key constants renamed HID_KEY_* to PHK_* to avoid TinyUSB clashes. Build passes: 680,543 bytes flash, 79,720 bytes RAM.
- 2026-12-15: MIT-only pivot (Plan 01 v1.1) and Phase 1 implemented: wrote `docs/research/02-licence-audit.md`, revised `docs/planning/01-final-universal-phone-agent-plan.md` to v1.1 (zero GPL, hands-only board, eyes via iOS 27+ ScreenCaptureKit / Android MediaProjection / later-phase Mac AVFoundation USB capture), created `firmware/phone_hid/` (adapted from non-airplay MIT files in `reference/upstream/` at `a1d76cc`), `firmware/flash.sh`, host unit tests `firmware/tests/run.sh`, `scripts/check-licence.sh`, and map cards `objects/firmware-phone-hid.md` + `objects/licence-boundary.md`. Not yet compiled for ESP32 (`arduino-cli` not installed).
- 2026-12-15: Drafted plan 01 and the upstream inventory. Finding: upstream `src/airplay/` is GPL-3.0, so a firmware binary that includes it is GPL-3.0 even though the repo is MIT.
- 2026-12-15: Project created with the icm-architect layout. Upstream cloned into `reference/upstream/` at a1d76cc. No code adopted yet.
