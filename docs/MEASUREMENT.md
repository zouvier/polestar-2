# Measuring an actual interface

Use the full car to locate the part. Base a mating part on measurements of **that interface**. The reconstruction supplies no survey of hidden surfaces. Keep the component ID, model revision, side, units and trim with each comparison. The [local examples](../tools/examples.sh) and earlier v2.0.0 downloads use different revisions.

## Quick field check

1. Print the Letter sheets for the [lower door and hood](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/print-at-100-percent.pdf) and [both door creases](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/door-creases.pdf) at actual size. Check the 100 mm line and each 180 mm span. Alternatively, slice the flat `gauge.3mf` in each folder at 100%. All four strips are 4 mm thick. Check the printed length, thickness and flatness with a known reference.
2. Use a stationary car on level ground. Record load, tire pressure and size, ride position, steering angle, reference height and side. Protect the surface. Allow for any protective film or measurement fixture. Do not force, tape permanently or drive with the gauges attached.
3. Hold the lower door gauge across the **right front door**, 1,040 mm aft of the front axle, in a vertical plane perpendicular to the longitudinal axis. Its ends are 465 and 645 mm above the nominal ground. The bevel points up.
4. The hood gauge crosses the **right half of the hood** above the front axle. Its ends are 400 and 580 mm from the vehicle centerline. The bevel points toward the right fender.
5. Check the creases on the right at X2060 (1,200 mm aft of the front axle) and X2990 (605 mm ahead of the rear axle). Hold both strips vertically, bevel up. The front spans Z811–991 and the rear Z853–1033. Start with each strip clear of the panel. Align to the height marks before bringing it in.
6. Photograph the orientation, mark first contact, measure gaps along the edge and repeat the placement. Do not rock the gauge until it fits. Agreement along one strip cannot validate adjacent surfaces, material thickness, hidden clips or loading.

In a [local build](../README.md#generate-the-viewer-and-verify-the-set), look under `gauges/` for `door-right`, `hood-right`, `front-crease` and `rear-crease`. Each folder includes a flat print, DXF, `gauge-in-place-mm.stl` at model coordinates and `profile.json` with the transform and samples. A STEP-enabled build also writes `gauge-in-place.step`.

Each edge follows the outermost projection across the full 4 mm strip. The profile includes the limiting points and diagnostic rays on three planes. Sample spacing is at most 0.50 mm on the lower door and hood and 0.25 mm on the creases. The installed copies have numerical offsets of 0.06 mm and 0.08 mm respectively. The flat prints keep the same profile. These offsets provide no allowance for shrinkage, paint, adhesive or real fitting clearance.

## A measurement brief for a part or scan shop

- Record part number and revision, model year, build date, market, side, fitted packs and any prior modifications. Use an identifier local to the project. Record whether trim was on the car or free of preload.
- Capture the visible surface, back face, edges, tabs, lands, fastener seats, holes and slots. Include the surrounding overlap, approach direction and removal path. Add adjoining panels and moving envelopes if they affect the part.
- Provide native raw measurements, a millimeter STL of the unfilled surface, datum locations and axis directions, an independent check length, equipment and calibration record, stated uncertainty, repeat measurements and photographs. Mark unobserved regions. Avoid closing holes, enforcing symmetry or smoothing away lips.
- Use stable, accessible targets that span the area. Keep at least one independent check feature out of registration. For holes, record measured center, axis, diameter, depth, seat or thread form, stack thickness and tool clearance. Preserve slot length and orientation separately. A slot is not a circular hole.
- Agree on allowable error for each function before accepting a fit. Include uncertainty from measurement, registration, part variation, manufacturing, printing, temperature and service loads. No universal tolerance can cover a console tray, a body clip and a wheel.
- For brake, structural, wheel, suspension, restraint, high-voltage and sensor areas, obtain the appropriate manufacturer data and qualified engineering review. The vehicle's [collision repair information](https://rts.i-car.com/oem-information/polestar.html) and [bumper guidance](https://rts.i-car.com/images/pdf/oem-info/polestar/position-statements/78560.pdf) are starting points.

## Coordinate contract

All C++ survey commands expect **millimeters**. X starts at the front extremity and increases rearward. Y runs from center toward vehicle right. Z increases upward from stock ground. Left and right are as seated in the vehicle. A raw STL has no units. Confirm its scale from a known distance.

| Station | X | Absolute Y | Z |
| --- | ---: | ---: | ---: |
| Front wheel centers | 860 | 801 | 345 estimated |
| Rear wheel centers | 3,595 | 800.5 | 345 estimated |
| Front mounting-face centers | 860 | 851 inferred | 345 estimated |
| Rear mounting-face centers | 3,595 | 853.5 inferred | 345 estimated |

These nominal anchors are for placement. They are not a measured car coordinate system. When comparing two vehicles, establish independent common datums away from the feature under test. Using the tested holes to define registration can conceal movement.

The GLB stores meters in the order (X, Z, −Y). To recover vehicle millimeters from a GLB position `(x, y, z)`, use `(1000x, −1000z, 1000y)`. The component STL and assembly 3MF already use the installed millimeter frame. Use the original pose for comparisons. **Explode** changes only the display.

## C++ workflow

Run commands from the project root. Write raw data to a separate folder such as `private/`, which this project ignores. Keep the originals. Use new output paths for every run. Copy the exact headers in [examples](../examples). Give each row a unique identifier using letters, numbers, underscores, periods or hyphens. Use decimal points with no thousands separators. Leave no blanks inside numeric fields. The compact CSV reader expects unquoted fields.

The CSV files in [examples](../examples) supply headers. The data in `tests/fixtures` are synthetic regression cases. The panel examples below come from the reconstructed model. Neither source supplies measurements from a car.

### 1. Establish the frame

For data already in the model frame, omit `--frame` where allowed. Otherwise, supply one of two JSON formats.

- [Three targets](../tests/fixtures/synthetic-datums.json) use `units` set to `mm`, `source` and `target`, each an array of three XYZ triples. Point one fixes the origin, point two the first direction and point three the plane. This is a rigid ordered construction. Inspect the reported residuals and check a fourth independent point.
- [Hub frame](../tests/fixtures/synthetic-hub-frame.json) uses `units`, `front_left`, `front_right`, `rear_left`, `rear_right` and `above`. The four XYZ triples refer to wheel mounting-face centers. The last is a check point above the hub plane. Axle midpoints set X. Average across-car direction sets Y after orthogonalization. The front midpoint is anchored to (860, 0, 345). Do not substitute the face of a cosmetic wheel cap.

Neither method scales or stretches data to force agreement. A hub registration uses the assumed hub height and removes pitch. Preserve a separate ground reference for ride-height work.

```sh
build/p2 align --file private/raw-mm.stl --frame private/targets.json --out private/registered
```

This accepts binary little-endian STL in mm, including open surface scans. It rewrites triangle positions and normals, retains connectivity and counts degenerate triangles. Inspect `registered-mm.json`. Open `registered-mm.stl` in the offline viewer under **Compare**. Set the comparison layer and use **Frame part**, **Frame all** or **Section**. The viewer applies no automatic registration, clearance or collision verdict.

### 2. Probe the surface

```sh
build/p2 compare --points private/points.csv --frame private/targets.json --out private/residuals.json
build/p2 gauge --view right --station 1900 --start 465 --end 645 \
  --scan private/registered/registered-mm.stl --out private/door-scan-gauge
```

For `compare` choose `front`, `rear`, `left`, `right`, `top` or `bottom` in the **car** frame. The default probes the installed assembly. To isolate the right front door, add `--bundle review-model --part panels-front-door-r`. For a mixed survey, append `component_id` to the CSV header and supply the part ID on every row. Specify the part when a ray meets more than one component. Use `--envelope` only to study the initial styling surface. Positive means the observation lies farther outward. A missed ray stays null. The results include signed mean, RMS, absolute 95th percentile and worst absolute distance. Nearly tangent rays can magnify small surface differences. Hidden geometry needs its own survey.

The gauge command accepts an optional registered scan. Without one it samples the selected parts or the full installed car. Prefer one named part for placement checks. It uses the following axes.

| View | Station | Start to end | Outward |
| --- | --- | --- | --- |
| left / right | X | Z | −Y / +Y |
| front / rear | Y | Z | −X / +X |
| top / bottom | X | Y | +Z / −Z |

The gauge spans 15 to 1,000 mm, `--thickness` accepts 1 to 15 mm and `--spacing` accepts 0.1 to 5 mm. These are generator limits. Choose a strip that sees a single surface. The command rejects missing samples and abrupt depth changes. For a measured scan, inspect its density, boundaries and hidden faces before sampling. Fine tessellation cannot restore details missing from the original scan.

### 3. Build measured CAD references

```sh
build/p2 mounts --points private/mounts.csv --frame private/targets.json --out private/features
build/p2 patch --points private/grid.csv --frame private/targets.json --out private/surface
```

`mounts` imports circular features as centers, normalized directions and diameters. A 10 mm direction wire is a visual axis marker only. Its length carries no depth information. JSON reports offsets relative to the first feature. With STEP support, import the labeled circles directly beside the vehicle.

`patch` requires a complete rectangular grid of zero-based integer u,v indices with at least 2 × 2 and at most 200 × 200 samples. Keep a consistent direction and split curved surfaces into locally smooth regions. The output includes a 3D DXF grid and, with STEP support, an open bilinear surface. The C++ writer reopens the STEP file and measures every input knot. Interpolation between samples is an assumption. Preserve IDs and uncertainty in the original survey.

### Convert a scan to STEP

For a scanned mating surface, use `scan-patch` after registration. Select a single continuous face in an XYZ box. Split the area at recesses, seams or holes. Supply holes separately through `mounts`. This tool creates an **open reference surface**. It adds no thickness, offsets, clip geometry or assumed back face.

```sh
build/p2 scan-patch --scan private/registered/registered-mm.stl \
  --region private/region.json --out private/new-surface
```

Start from [door-right.json](../config/regions/door-right.json) or [hood-right.json](../config/regions/hood-right.json). Use your own minimum and maximum XYZ corners in mm. Choose `xy` for depth in Z, `xz` for depth in Y, or `yz` for depth in X. Both depth limits must include the intended face and exclude other layers. The sheet's direction follows the two grid axes. Check the surface normal before applying a CAD offset.

`spacing_mm` is the largest requested sampling interval on either axis. The tool reduces the interval to reach both edges of the rectangle. The maximum grid is 200 × 200. The setting `max_error_mm` applies **only** to the allowable approximation of the input triangles along the depth axis. Set it using your own error budget. The example value of 0.1 mm carries no claim about the vehicle or scan accuracy.

The converter checks interior triangle neighbors, projected coverage and overlapping depths. It stops on missing coverage, unmatched interior edges, folds or excessive deviation. Nonconforming edges and duplicate triangles can trigger rejection even on an apparently smooth scan. Review the source or choose another crop. Preserving a genuine hole matters more than obtaining an unbroken sheet.

Inspect `deviation.json`, then load `survey-patch.step` alongside the vehicle. The report identifies the largest depth difference and its location on the input mesh. A matching file still inherits registration error, noise, any prior hole filling and scanner uncertainty. Compare independent physical points before relying on it. The package also contains `sampled-grid.csv`, `survey-grid.dxf` and `survey-patch.json`. The portable build skips STEP.

**Practice with the reconstruction** by running the same conversion on the right front outer pressing. This will produce a small CAD surface you can inspect without obtaining a scan first.

```sh
build/p2 panel-patch --bundle review-model --part panels-front-door-r --view right \
  --region config/regions/door-right.json --out out/practice-door
```

The [v2.0.0 examples](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-reference.zip) surround the lower door and hood gauges on the earlier model. For a local build, see `surface-examples/door-right` and `surface-examples/hood-right`. Use a fresh destination for every conversion.

In the checked examples, the door grid had 8,281 points and the hood grid had 1,369. The largest depth differences from the panel triangles were about 0.0124 mm and 0.0339 mm, respectively. These figures measure the conversion of the model to a grid.

### Compare a pair of printed surfaces

A coupon pairs the selected outer surface with its inverse. The designed gap is zero. Both example crops span 180 × 180 mm with 3.2 mm of minimum backing per half. The door uses X and Z with depth along Y. The hood uses X and Y with depth along Z. The [coupon generator](../src/coupon.cpp) clips the original triangles. The grid pitch and approximation limit in the region files apply only to the CAD patch.

In the local viewer, choose **Compare → Overlay** and select **Right door · 1:1 sample pair** or **Hood · 1:1 sample pair**. The amber surface follows the panel. The blue half is its inverse. Choose **Bring together** to see the zero-gap model, then **Separate**. **Positive 3MF** and **Negative 3MF** download the individual halves.

To make a separate practice pair from the installed right front door, run this command from the project root.

```sh
build/p2 coupon --bundle review-model --part panels-front-door-r --view right \
  --region config/regions/door-right.json --out trial-door-coupon
```

1. Check the source ID, view and region in `coupon.json`. Each pair has seven files. The two `*-in-place-mm.stl` files preserve the model coordinates.
2. Use `positive.3mf` and `negative.3mf` or their matching flat STLs. Print each separately at 100% with the curved surface up. The negative has two underside dots. Flip it around local X and align the first dots at the same corner.
3. Compare the assembled height with `mated_height_mm`. The example heights round to 24.955 mm for the door and 56.125 mm for the hood. Record rocking, gaps, warp and process settings. Use the pair only on the bench with a prototype. Keep it off the vehicle. Printer bias, material behavior and scan error remain separate unknowns.

A normal preview or full generation already puts both pairs in `review-model/coupons/`. To check those examples together, run `.venv/bin/python tools/coupon-check.py review-model --app build/p2`. The check reimports the panel STLs as registered scans and compares the coupon surfaces, installed transforms and paired faces. See the [print checks](VERIFICATION.md#stock-assembly-and-display-print).

### 4. Check a 2022 pattern against 2024

```sh
build/p2 compare-mounts \
  --baseline private/2022.csv --baseline-frame private/2022.json \
  --candidate private/2024.csv --candidate-frame private/2024.json \
  --out private/change.json
```

Use the same feature ID on corresponding holes. Differences are candidate minus baseline. Compare center shifts, axial and lateral components, diameter changes and normal angles. Check the independent center-to-center distances for every matched pair. Those spacings survive rigid translations and rotations. Matching spacings alone cannot rule out reflection or a moved pattern. Inspect unmatched features and any change in access or panel curvature. At most 256 matched features are compared per region.

`compare-mounts` returns status 2 if no features match. `compare` returns 2 if no rays hit or if any ray misses an installed selection. In both cases, inspect the report for missing data. A successful run reports differences. Physical fit remains unverified.
