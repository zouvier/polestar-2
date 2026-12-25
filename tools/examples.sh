#!/bin/sh
# Select only the named installed outer sheet. A nearby trim item should
# never silently become part of these two reference surfaces.
set -eu
app=${1:-build/p2}
app=$(cd "$(dirname "$app")" && pwd)/$(basename "$app")
base=${2:-out/P2-v2}
root=${3:-"$base"}
test -s "$base/reports/parts.json"
for folder in gauges surface-examples coupons; do
    if [ -e "$root/$folder" ] || [ -L "$root/$folder" ]; then
        echo "Use a new destination for $folder" >&2
        exit 2
    fi
done
"$app" gauge --bundle "$base" --part panels-front-door-r --view right --station 1900 --start 465 --end 645 --stand-off 0.06 --out "$root/gauges/door-right"
"$app" gauge --bundle "$base" --part panels-front-door-r --view right --station 2060 --start 811 --end 991 --spacing 0.25 --stand-off 0.08 --out "$root/gauges/front-crease"
"$app" gauge --bundle "$base" --part panels-rear-door-r --view right --station 2990 --start 853 --end 1033 --spacing 0.25 --stand-off 0.08 --out "$root/gauges/rear-crease"
"$app" gauge --bundle "$base" --part panels-hood --view top --station 860 --start 400 --end 580 --stand-off 0.06 --out "$root/gauges/hood-right"
"$app" panel-patch --bundle "$base" --part panels-front-door-r --view right --region config/regions/door-right.json --out "$root/surface-examples/door-right"
"$app" panel-patch --bundle "$base" --part panels-hood --view top --region config/regions/hood-right.json --out "$root/surface-examples/hood-right"
"$app" coupon --bundle "$base" --part panels-front-door-r --view right --region config/regions/door-right.json --out "$root/coupons/door-right"
"$app" coupon --bundle "$base" --part panels-hood --view top --region config/regions/hood-right.json --out "$root/coupons/hood-right"
