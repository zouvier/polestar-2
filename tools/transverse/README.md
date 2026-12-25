# Pre-test side profile comparator

Offline study for stationary C++ Polestar 2 exports. It checks changes in lateral shape against three US test cars. The input data cover MY22 and MY25. This cannot verify fit, shared attachment points, or the position of a MY24 vehicle in the lab frame.

## Run

Keep this directory together anywhere under the project, for example as `tools/transverse/`. Run with the project's Python environment, NumPy and the existing dependencies of `tools/p2_geometry.py`. No PDF, internet, SciPy or plotting library is needed at runtime. Use a fresh output directory.

```sh
.venv/bin/python -B tools/transverse/p2_transverse.py \
    --glb PATH/vehicle.glb --side left --out PATH/inspection
```

An independent location also works with `--tools PATH/TO/tools`. Omit the axle flag on a full model to use the median of the front tyres' X bounding-box centres. For a door subset supply `--front-axle-mm 860` only if that is the export's real axle X. Both door skins on that side must be present. A partial model or a missing neighbour can give false exposure. Presence of front tyres and any handles is just a partial-model warning heuristic.

Use `--dx 20 --dz -10` to compare a shifted registration, or `--side right` for a mirrored check against the **same left-side measurements**. Values are in mm. Positive shifts move the model probes aft and up. Changing offsets does not change the fixed stations chosen as the references. The optional frontal checks are independent of those registration shifts.

## Inputs

* [tests.json](tests.json) identifies each test, line, tyre, load, five heights, and exact PDF pages. [lateral.csv](lateral.csv) contains the 204 pre-test readings only. Empty cells stay empty. Entirely blank rows are omitted. Negative stations are forward of the line. The levels from 1 to 5 are sill, hip, mid-door, window sill and window top.
* [seam-photo.csv](seam-photo.csv) gives manual pixel samples from the left-side images linked below. Use the original sizes with origin at upper left. The two handwritten ticks on one tape bracket a seam. The approximate Y pixel just locates the stripe. The fractional X between ticks times 150 mm gives a local station. The procedure cannot resolve the exact tape edge, height, seam width or perspective.
* [14214.json](14214.json) contains separate MY22 frontal context. Page keys count from the first PDF page. No values from this file enter the lateral residuals.

| Report and pre-test table | Left photo, width × height in pixels |
| --- | --- |
| [15802 pp. 22–23](https://nrd-static.nhtsa.dot.gov/vehdb/15802/reports/C20255901-2025%20Polestar%20Polestar2%205Dr%20Hatchback-FMVSS%20214%20Pole-Final%20Report%20.pdf#page=23) | [005, 3000 × 2000](https://nrd-static.nhtsa.dot.gov/vehdb/15802/photos/No.%20005%20-%20Pre-Test%20Impacted%20Side%20View%20of%20Test%20Vehicle.jpg) |
| [14215 pp. 24–25](https://nrd-static.nhtsa.dot.gov/reports/vehdb/v10000/v14200/v14215R001.pdf#page=25) | [007, 6000 × 4000](https://nrd-static.nhtsa.dot.gov/photos/vehdb/v10000/v14200/v14215P007.JPG) |
| [14216 pp. 26–27](https://nrd-static.nhtsa.dot.gov/reports/vehdb/v10000/v14200/v14216R001.pdf#page=27) | [007, 3984 × 2656](https://nrd-static.nhtsa.dot.gov/photos/vehdb/v10000/v14200/v14216P007.JPG) |

## Numerical contract

X runs aft, Y right and Z up. Nominal model X = front axle X + the report's intended pre-test line aft of the axle + station + dx. Model Z = level above ground + dz. Outboard distance is −Y on the left and +Y on the right. The lab numbers are interpreted as increasing outboard from their signs and magnitudes. A constant lateral origin drops out of every difference. Do not use the raw readings as a verified half-width.

The loader checks GLB axes and static node layout. For each height it intersects every candidate triangle with a horizontal plane, then probes the resulting segments at X along a lateral line. The upper endpoint of the plane cut is open. Horizontal coplanar faces and isolated tangencies can be missed. The maximum outboard hit beyond 300 mm wins, even if glass, a grip, trim or an underlying pillar. The nearest `Panels` hit is recorded separately. The door edge guard measures X to the two extreme extents of that door section beyond 400 mm outboard. It is a 12 mm screening choice. It does not measure shortest distance to every opening in a compound panel.

**Shape change** is computed independently on the same operands for the lab and the model. Residual = model change − lab change. Positive means the model changes more toward the outside, negative more toward the inside.

| Metric | Definition |
| --- | --- |
| `along` | Level at the station minus that level at the fixed front reference. Stations 0, +150 and +900 in tests 15802, 14215 and 14216 respectively are close to model X 2200. Different doors may be compared at their exposed surfaces. |
| `across` | Level 1, 2 or 4 minus level 3 at the same station on the same door. |
| `bow` | Centre minus the mean of the two points 150 or 300 mm to either side on that door. This cancels a constant offset and a linear trend along the row. It is a chord deviation in mm, not a radius. |

For each nominally valid comparison the program samples a 5 × 5 grid of common X shifts of −40, −20, 0, +20, +40 and Z shifts of −25, −12.5, 0, +12.5, +25. `all` means all 25 retain the original exposed door identities and pass the screen. `sensitive` means at least one is excluded. `min_mm` and `max_mm` apply only to surviving combinations. Missing or invalid nominal operands never get a residual. `drift_*` repeats with independent Z choices spanning at most 12.5 mm. `independent_z_*` permits any of the five choices at each point, always using the same X offset. These are discrete sensitivity experiments. They exclude missing hits and do not bound real errors, yaw, pitch, vehicle deformation, trim differences or points between stations.

## Read the files

* `profile.svg` plots nominal differences for three selected metrics. Open points lost at least one pose. Whiskers cover common shifts only. No third-party images are embedded.
* `surface.csv` preserves all five levels for each retained row, both hit identities, outboard distances and ownership counts. `shape.csv` carries the calculations and exclusion reasons. `support.csv` checks 300 and 600 mm secants on identified cladding or quarter/roof rail only, requiring the same first-hit component at every 150 mm station in the interval. This extra file does not apply the door edge guard. A nonzero count with a blank nominal component means only displaced poses gave a usable sequence.
* `seams.csv` compares the photo estimate with leading and trailing extents or the midpoint between the two door extents. `shoulder.csv` asks at what model height the upper skin would reach the observed L4 reading relative to that test's L3 reference. It samples every 5 mm from −65 to +100 around L4, linearly brackets adjacent exposed same-door descending hits and reports only a unique crossing. This equivalent height is a diagnostic. There is no adjustment to the model or the observed tape.
* `run.json` includes parameters, component count, model and source hashes. `frontal_context` contains optional geometric checks when those parts exist. The windshield is the unique boundary of the upward-facing skin. Four sharp corners allow chord and arc lengths. Door gaps are horizontal clear spans of the projected seal and return separately. Width peaks are single-side distances. The front cover first X assumes six equally spaced lateral stations and reports a minimum across height and four fixed heights. Cockpit data use axis-aligned bounds. All of these are proxies with uncertain correspondence.

Reported decimals support repeatable mesh checks. Use whole millimetres or coarser for physical interpretation. Test measurements do not define manufacturing tolerances.
