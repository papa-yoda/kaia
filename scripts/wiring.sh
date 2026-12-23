#!/usr/bin/env bash
# Render WireViz sources in design/wiring/ to design/wiring/build/ (PNG + SVG).
# Usage: bash scripts/wiring.sh [NAME ...]   (no names = every *.yml source)
set -euo pipefail
cd "$(dirname "$0")/.."
src=design/wiring
out=$src/build

command -v wireviz >/dev/null || {
  echo "wireviz not found; install with: uv tool install wireviz" >&2
  exit 1
}
command -v dot >/dev/null || {
  echo "Graphviz dot not found (wireviz needs it); install graphviz" >&2
  exit 1
}

mkdir -p "$out"
if [ "$#" -eq 0 ]; then
  shopt -s nullglob
  set -- "$src"/*.yml
  if [ "$#" -eq 0 ]; then
    echo "no wiring sources in $src" >&2
    exit 1
  fi
fi

files=()
for arg in "$@"; do
  case "$arg" in
    *.yml) f=$arg ;;
    *) f=$src/$arg.yml ;;
  esac
  [ -f "$f" ] || {
    echo "wiring source not found: $f" >&2
    exit 1
  }
  files+=("$f")
done

wireviz -f ps -o "$out" "${files[@]}"
echo "Rendered to $out/"
