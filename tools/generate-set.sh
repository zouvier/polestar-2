#!/bin/sh
# Run from the project root with a fresh output path. Native and faceted
# exports take much longer than a review build. Both paths use the C++ car.
set -eu
app=${1:-build/p2}
app=$(cd "$(dirname "$app")" && pwd)/$(basename "$app")
root=${2:-out/P2-v2}
mode=${3:-full}
bin=$(dirname "$app")
python=${PYTHON:-.venv/bin/python}
if [ -e "$root" ] || [ -L "$root" ]; then
    echo "Output exists at $root. Choose a fresh location." >&2
    exit 2
fi
test -x "$app"
test -d viewer/node_modules
case "$mode" in
    full)
        test -x "$bin/p2_products"
        test -x "$bin/p2_collect"
        test -x "$bin/p2_kit_check"
        test -x "$bin/tools/faceted/p2_faceted_step"
        test -x "$bin/tools/faceted/p2_check_step"
        "$python" -c "import sys;assert sys.version_info>=(3,10)"
        "$app" generate --all-wheels --out "$root" ;;
    preview)
        "$app" generate --no-step --all-wheels --out "$root" ;;
    *) echo "usage: sh tools/generate-set.sh build/p2 NEW_DIR [full|preview]" >&2; exit 2 ;;
esac
sh tools/examples.sh "$app" "$root"
"$python" -u tools/profiles.py "$root"
"$python" -u tools/shoulders.py "$root"
"$python" -u tools/guard-check.py "$root" --generate --app "$app"
if [ "$mode" = full ]; then
    "$bin/p2_products" "$root" "$root/cad/products"
    "$python" -u tools/faceted/complete.py "$root" \
        --writer "$bin/tools/faceted/p2_faceted_step" \
        --checker "$bin/tools/faceted/p2_check_step"
    "$python" -u tools/faceted/index_parts.py "$root"
    "$python" -u tools/assemblies.py "$root" --all --writer "$bin/p2_collect" --checker "$bin/p2_kit_check"
fi
"$python" -u tools/cargo-check.py "$root"
"$python" -u tools/book.py "$root"
node viewer/build.mjs "$root"
node viewer/glb-check.mjs "$root"
printf 'Viewer ready at %s/Open model.html\n' "$root"
printf 'Use sh tools/verify-set.sh "%s" "%s" for independent checks.\n' "$app" "$root"
