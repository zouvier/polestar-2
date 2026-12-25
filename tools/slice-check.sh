#!/bin/sh
# File and layer check only. Does not connect to a printer or retain G-code.
set -eu
if [ "$#" -lt 2 ]; then
  echo "usage: sh tools/slice-check.sh /path/to/PrusaSlicer file.3mf [...]" >&2
  exit 2
fi
slicer="$1"
shift
mkdir -p tmp
run=$(mktemp -d "$PWD/tmp/slice.XXXXXX")
trap 'rm -rf "$run"' EXIT
export HOME="$run"
export LC_ALL=C
mkdir -p "$run/settings"
"$slicer" --help | head -1
echo 'Simulation only. 250x210 mm, 0.4 mm nozzle, 0.20 mm layers, 3 perimeters, 12% infill, supports enabled.'
for path in "$@"; do
  "$slicer" --datadir "$run/settings" --info "$path" > "$run/info"
  cat "$run/info"
  grep -q 'manifold = yes' "$run/info"
  grep -Eq 'number_of_parts = +1$' "$run/info"
  "$slicer" --datadir "$run/settings" --export-gcode --no-binary-gcode \
    --threads 6 --center 125,105 --bed-shape 0x0,250x0,250x210,0x210 \
    --nozzle-diameter 0.4 --filament-diameter 1.75 --first-layer-height 0.2 --layer-height 0.2 \
    --perimeters 3 --fill-density 12% --support-material \
    --output "$run/check.gcode" "$path" > "$run/log" 2>&1 || { cat "$run/log" >&2; exit 1; }
  grep -Ei 'warning|error|invalid|failed' "$run/log" || true
  layers=$(grep -c '^;LAYER_CHANGE' "$run/check.gcode")
  test "$layers" -gt 0
  printf 'sliced layers = %s\n' "$layers"
  rm "$run/check.gcode"
done
