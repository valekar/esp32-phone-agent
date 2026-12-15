#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Checks that the repository remains MIT-only and clean-room compliant.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"

FAIL=0
fail() {
  echo "FAIL: $*" >&2
  FAIL=1
}

[[ -f LICENSE ]] || fail "Missing root LICENSE"
[[ -f NOTICE.upstream ]] || fail "Missing root NOTICE.upstream"
grep -q "MIT License" LICENSE || fail "Root LICENSE does not contain 'MIT License'"

FORBIDDEN_RE='airplay|fairplay|playfair|\bL?GPL\b|GNU (Lesser )?General Public License'

# Collect both git-tracked files and new untracked files (excluding documentation dirs, reference/, and this script).
FILES=()
while IFS= read -r f; do
  [[ -z "$f" ]] && continue
  case "$f" in
    docs/*|map/*|CONTEXT.md|README.md|reference/*|scripts/check-licence.sh) continue ;;
  esac
  [[ -f "$f" ]] && FILES+=("$f")
done < <(
  {
    git ls-files
    git ls-files --others --exclude-standard
  } | sort -u
)

for f in "${FILES[@]}"; do
  if grep -niE "$FORBIDDEN_RE" "$f" >/dev/null 2>&1; then
    echo "--- Forbidden term in $f ---" >&2
    grep -niE "$FORBIDDEN_RE" "$f" >&2 || true
    fail "Forbidden licence/protocol reference in $f"
  fi
done

ADAPTED_C_HEADER="// Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent"
ADAPTED_SH_HEADER="# Adapted from ESP32 iPhone Agent by Henry Yuan (MIT), https://github.com/onehumanbeing/esp32-iphone-agent"

while IFS= read -r f; do
  [[ -z "$f" ]] && continue
  if ! grep -q "SPDX-License-Identifier: MIT" "$f"; then
    fail "Missing 'SPDX-License-Identifier: MIT' in $f"
  fi
  if grep -q "Adapted from" "$f"; then
    case "$f" in
      *.sh)
        grep -Fq "$ADAPTED_SH_HEADER" "$f" || fail "Missing exact upstream MIT attribution header in $f"
        ;;
      *)
        grep -Fq "$ADAPTED_C_HEADER" "$f" || fail "Missing exact upstream MIT attribution header in $f"
        ;;
    esac
  fi
done < <(find firmware scripts -type f \( -name '*.h' -o -name '*.c' -o -name '*.cpp' -o -name '*.ino' -o -name '*.sh' \) | sort)

if (( FAIL )); then
  exit 1
fi

echo "PASS: MIT-only & clean-room licence check passed (${#FILES[@]} non-doc files scanned)"
