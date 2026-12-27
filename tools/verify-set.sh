#!/bin/sh
# Read back a fresh complete or preview bundle. Run in the worktree root.
# Writes reports and screenshots. Do not run against a sealed delivery.
set -eu
app=${1:-build/p2}
app=$(cd "$(dirname "$app")" && pwd)/$(basename "$app")
root=${2:-out/P2-v2}
python=${PYTHON:-.venv/bin/python}
bin=$(dirname "$app")
test -x "$app"
test -f "$root/Open model.html"
if [ -e "$root/SHA256SUMS" ]; then
    echo 'A sealed set is read-only. Run verification on the staged output.' >&2
    exit 2
fi
mkdir -p "$root/reports/tests"
"$bin/p2_sheets" 3 "$root/reports/tests/sheet-check.json"
"$python" -u tools/survey-check.py "$app" "$root"
"$python" -u tools/guard-check.py "$root"
"$python" -u tools/shoulders.py "$root" --verify-only
"$python" -u tools/probe-check.py "$root" --app "$app"
"$python" -u tools/coupon-check.py "$root" --app "$app"
for check in trim aperture rear-seat cargo front-belt weatherstrip seat-track column axle front-axle wheel-end brake-mount sill lift sash pillar panel-joints stay chin liner mirror parking wiper lug inflation arch shield front-cover header visor display duct rear-cover beam \
    tower pad selector cabin driver footwell pack disconnect gate catch bonnet pressing damper carrier console console-loom door-latch hinge joint door-card reach travel ground installed parts motion; do
    printf '\nChecking %s\n' "$check"
    "$python" -u "tools/$check-check.py" "$root"
done
"$python" -u tools/book.py "$root" --verify-only
node viewer/glb-check.mjs "$root"
node viewer/roundtrip.mjs "$root"
node viewer/check.mjs "$root" "$root/previews/viewer"
node viewer/controls-check.mjs "$root" "$root/previews/controls"
node viewer/survey-check.mjs "$root" "$root/previews/survey" "$app"
"$python" -u tools/surface-check.py "$root"
node viewer/stress.mjs "$root"
if [ -s "$root/reports/step.json" ]; then
    "$bin/p2_door_sweep" "$root" "$root/reports/paired-doors.json"
    "$python" -u tools/hood-check.py "$root"
    "$python" -u tools/faceted/index_parts.py "$root" --verify
    "$python" -u tools/assemblies.py "$root" --verify
    "$bin/p2_interference" "$root" "$root/reports/native-static.json" "${P2_JOBS:-3}"
    "$bin/p2_native" "$root"
    "$python" -u tools/section-check.py "$root"
    "$python" -u tools/representation.py "$root"
    "$python" -u tools/validate.py "$root" --references-only
    "$python" -u tools/validate.py "$root"
fi
