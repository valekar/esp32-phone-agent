#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Host unit tests for firmware/phone_hid pure C/C++ logic (no Arduino toolchain required).
set -euo pipefail
cd "$(dirname "$0")"

BUILD_DIR="$(mktemp -d)"
trap 'rm -rf "$BUILD_DIR"' EXIT

CXX="${CXX:-c++}"
CC="${CC:-cc}"
CFLAGS="-std=c11 -Wall -Wextra -Werror -g -fsanitize=address,undefined"
CXXFLAGS="-std=c++17 -Wall -Wextra -Werror -g -fsanitize=address,undefined"

$CC $CFLAGS -c ../phone_hid/src/hid/arbiter.c -o "$BUILD_DIR/arbiter.o"
$CC $CFLAGS -c ../phone_hid/src/hid/pace.c -o "$BUILD_DIR/pace.o"
$CC $CFLAGS -c ../phone_hid/src/log/logring.c -o "$BUILD_DIR/logring.o"
printf '#include "cmd_parse.h"\n' > "$BUILD_DIR/check_c11.c"
$CC $CFLAGS -I../phone_hid/src/hid -c "$BUILD_DIR/check_c11.c" -o "$BUILD_DIR/check_c11.o"

$CXX $CXXFLAGS test_hid_target.cpp -o "$BUILD_DIR/test_hid_target"
"$BUILD_DIR/test_hid_target"

$CXX $CXXFLAGS test_hid_reports.cpp "$BUILD_DIR/arbiter.o" "$BUILD_DIR/pace.o" "$BUILD_DIR/logring.o" -lm -o "$BUILD_DIR/test_hid_reports"
"$BUILD_DIR/test_hid_reports"

$CXX $CXXFLAGS test_cmd_parse.cpp -o "$BUILD_DIR/test_cmd_parse"
"$BUILD_DIR/test_cmd_parse"

echo "ALL HOST TESTS PASSED (3 suites, ASan+UBSan clean)"
