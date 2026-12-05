#!/usr/bin/env bash
# Checks the kiosk's include rules. A comment in a header is not a rule; this is.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
src="$root/kiosk/src"
status=0

fail() {
  printf '%s\n' "$1" >&2
  status=1
}

# includes_in prints the includes in a directory that name one of the given
# prefixes, as they appear in a #include directive.
includes_in() {
  local dir="$1"
  shift
  local pattern='#include[[:space:]]*[<"]('
  local first=1
  for prefix in "$@"; do
    if [[ $first -eq 1 ]]; then
      first=0
    else
      pattern+='|'
    fi
    pattern+="$prefix"
  done
  pattern+=')/'
  grep -rnE "$pattern" "$dir" --include='*.h' --include='*.cpp' 2>/dev/null || true
}

# expect_clean reports the includes a layer must not have. An empty result is a
# pass; anything else names the layer, the rule, and the offending lines.
expect_clean() {
  local layer="$1"
  local rule="$2"
  shift 2
  local matches
  matches=$(includes_in "$src/$layer" "$@")
  if [[ -n "$matches" ]]; then
    fail "$layer/ must not include ${rule}:
$matches"
  fi
}

# 1. domain/ is I/O-free: no platform header, no other layer.
expect_clean domain "another layer" app mqtt board ui storage ports
if matches=$(grep -rnE '#include[[:space:]]*[<"](Arduino|WiFi|PubSubClient|lvgl|TFT_eSPI|Preferences|ESPmDNS)' \
  "$src/domain" --include='*.h' --include='*.cpp' 2>/dev/null || true); then
  [[ -z "$matches" ]] || fail "domain/ must not include a platform header:
$matches"
fi

# 2. wire/ parses and encodes; it does not read or write the state domain/ keeps.
# A decoded value, a failure and an intent request are data, so those headers are
# fine. The store, the model and the overlay queue are not.
expect_clean wire "the store, the model or the overlay queue" \
  domain/store.h domain/model.h domain/overlay.h domain/intent.h

# 3. ui/ paints; it never publishes and never parses.
expect_clean ui "another layer" mqtt wire app

# 4. One file per utility view, and they do not know each other. The factory is the
# only file that names more than one, so a new type cannot reach into another
# type's widgets.
for file in "$src"/ui/views/*.h "$src"/ui/views/*.cpp; do
  base=$(basename "$file")
  case "$base" in
    content.h | factory.cpp) continue ;;
  esac
  stem="${base%.*}"
  matches=$(grep -nE '#include[[:space:]]*"ui/views/' "$file" |
    grep -v '"ui/views/content.h"' | grep -v "\"ui/views/${stem}.h\"" || true)
  if [[ -n "$matches" ]]; then
    fail "ui/views/$base may only include ui/views/content.h, not another view:
$matches"
  fi
done

# 5. The transport knows bytes, not utilities.
expect_clean mqtt "a utility, a payload or the store" \
  domain/store.h domain/model.h domain/event.h domain/value.h wire/decode wire/registry

if [[ $status -ne 0 ]]; then
  printf '\nkiosk layer check failed\n' >&2
  exit 1
fi

printf 'kiosk layers are clean\n'
