# Sourced only by the explicit native diagnostic branches. Existing Python
# checks take a path to one executable. Keep their positional CLI intact.
test -x "$app"
export P2_NATIVE_APP="$app"
shim=$(mktemp -d)
trap 'if [ -f "$shim/p2" ]; then unlink "$shim/p2"; fi; rmdir "$shim"' EXIT
app="$shim/p2"
printf '%s\n' '#!/bin/sh' \
    'case "$1" in' \
    '  generate|gauge|panel-patch|coupon|compare|clearance|phone|pose|extract|reach|section|wheels)' \
    '    for arg in "$@"; do if [ "$arg" = --scan ]; then exec "$P2_NATIVE_APP" "$@"; fi; done' \
    '    set -- "$@" --technical-input ;;' \
    'esac' \
    'exec "$P2_NATIVE_APP" "$@"' > "$app"
chmod 700 "$app"
