#!/usr/bin/env bash
# Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent
# SPDX-License-Identifier: MIT
# Build and flash firmware/phone_hid for XIAO ESP32S3 (ESP32 core 3.3.x, NimBLE-Arduino 2.5.1).
# Usage:
#   firmware/flash.sh --build-only [--debug] [--name NAME]
#   firmware/flash.sh [port] [--debug] [--name NAME]
set -euo pipefail
cd "$(dirname "$0")"

FQBN="esp32:esp32:esp32s3:USBMode=default,CDCOnBoot=cdc,FlashSize=8M,PSRAM=opi,PartitionScheme=default_8MB"
ports() { for p in /dev/cu.usbmodem* /dev/ttyACM*; do [[ -e $p ]] && echo "$p"; done; return 0; }

PORT=""
DEFS=" -DHID_DUAL=1 -DHID_TRANSPORT_BLE=1"
NAMED=0
BUILD_ONLY=0
NAME_NEXT=0
OUTPUT="build/phone_hid"

for a in "$@"; do
  if (( NAME_NEXT )); then
    [[ $a =~ ^[A-Za-z0-9]+$ ]] || { echo "--name takes one word of letters and digits" >&2; exit 1; }
    DEFS+=" -DBOARD_NAME=$a"
    NAME_NEXT=0
    NAMED=1
    continue
  fi
  case "$a" in
    --name) NAME_NEXT=1 ;;
    --debug) DEFS+=" -DDEBUG_SERIAL=1" ;;
    --build-only) BUILD_ONLY=1 ;;
    --*) echo "Unknown option: $a" >&2; exit 1 ;;
    *) PORT="$a" ;;
  esac
done

if (( NAME_NEXT )); then
  echo "--name requires an argument" >&2
  exit 1
fi

if ! command -v arduino-cli >/dev/null 2>&1; then
  echo "arduino-cli is not installed. Install arduino-cli with esp32:esp32@3.3.12 and NimBLE-Arduino@2.5.1 before compiling." >&2
  exit 1
fi

if (( !NAMED && !BUILD_ONLY )); then
  DEFS+=" -DBOARD_NAME_RESET=1"
fi

[[ $PWD != *" "* ]] || { echo "Build path cannot contain spaces for -include: $PWD" >&2; exit 1; }
DEFS+=" -include $PWD/phone_hid/nimble_cfg.h"

FLAGS=(
  --build-property "compiler.cpp.extra_flags=$DEFS"
  --build-property "compiler.c.extra_flags=$DEFS"
  --build-property "compiler.c.elf.extra_flags=-Wl,--wrap=tinyusb_init"
)

arduino-cli compile -b "$FQBN" "${FLAGS[@]}" --output-dir "$OUTPUT" phone_hid
(( BUILD_ONLY )) && exit 0

BEFORE=$(ports)
PORT=${PORT:-$(head -n 1 <<<"$BEFORE")}
[[ -n $PORT ]] || { echo "No board found (/dev/cu.usbmodem* or /dev/ttyACM*)" >&2; exit 1; }

stty -f "$PORT" 1200 2>/dev/null || stty -F "$PORT" 1200 2>/dev/null || true
new_ports() { comm -13 <(sort <<<"$BEFORE") <(ports | sort); }
for _ in $(seq 120); do
  sleep 0.5
  [[ -n $(new_ports) ]] && break
done
sleep 1
NEW=$(new_ports)
case $(grep -c . <<<"$NEW" || true) in
  0) [[ -e $PORT ]] || { echo "$PORT disappeared after reset and no new port appeared" >&2; exit 1; } ;;
  1) PORT="$NEW" ;;
  *) echo "Multiple ports appeared after reset; specify port explicitly:" $NEW >&2; exit 1 ;;
esac

arduino-cli upload -b "$FQBN" -p "$PORT" --input-dir "$OUTPUT" phone_hid
