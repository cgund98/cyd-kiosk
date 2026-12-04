#!/usr/bin/env bash
#
# Audit relative links in the mdBook sources under docs/ and README.md.
#
# docs/proposals/ is skipped on purpose: a proposal may cite a file that has
# since moved, and that must not fail CI. docs/book/ is build output.
#
# A "relative link" is a markdown link whose target is not http(s), mailto:,
# tel:, or a bare #fragment. Each target is resolved against the page's
# directory and must name an existing file (a #fragment is ignored). Run by
# `make docs-check`; exits non-zero on any broken link.
set -uo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="$ROOT/docs"

broken=0

files=()
while IFS= read -r f; do files+=("$f"); done < <(
  find "$SRC" -name '*.md' -not -path "$SRC/proposals/*" -not -path "$SRC/book/*" | sort
)
[ -f "$ROOT/README.md" ] && files+=("$ROOT/README.md")
[ -f "$ROOT/AGENTS.md" ] && files+=("$ROOT/AGENTS.md")

for file in "${files[@]}"; do
  dir="$(dirname "$file")"
  while IFS= read -r entry; do
    [ -n "$entry" ] || continue
    lineno="${entry%%:*}"
    match="${entry#*:}"

    target="${match#](}"
    target="${target%)}"

    target="${target%%[[:space:]]*}"
    target="${target#<}"
    target="${target%>}"

    case "$target" in
      ""|\#*|http://*|https://*|mailto:*|tel:*) continue ;;
    esac

    base="${target%%#*}"
    [ -n "$base" ] || continue

    if resolved="$(cd "$dir" 2>/dev/null && cd "$(dirname "$base")" 2>/dev/null && pwd)"; then
      resolved="$resolved/$(basename "$base")"
      case "$resolved" in
        "$ROOT"/*) ;;
        *) continue ;;
      esac
    fi

    if [ -z "${resolved:-}" ] || [ ! -e "$resolved" ]; then
      printf '%s:%s: broken link -> %s\n' "${file#"$ROOT"/}" "$lineno" "$target"
      broken=$((broken + 1))
    fi
  done < <(grep -noE '\]\([^)]*\)' "$file")
done

if [ "$broken" -ne 0 ]; then
  printf '\n%s broken relative link(s).\n' "$broken"
  exit 1
fi
printf 'All relative doc links resolve.\n'
