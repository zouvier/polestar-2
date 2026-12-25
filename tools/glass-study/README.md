# Loose door glass and carrier study

The right side of the C++ model is the reference side. The photographs are of left-side parts. The projection uses absolute lateral positions so the two can be compared. All distances are in model millimetres. No cut lines, hole coordinates, drop limits or fitted interfaces here have been verified on a MY24 vehicle.

## Reproduce

Run in the project root with the packages in `tools/requirements-qa.txt` after generating a bundle.

```sh
python tools/glass-study/solve.py out/P2-v2
python tools/lift-check.py out/P2-v2
```

The first command reads `reports/window-lifts.json` and [recorded pixels](observations.json). It writes an SVG overlay, the inferred XYZ points in CSV and all six sensitivity cases per view in JSON under `references/glass-study/`. The second command tests the actual GLB against the stated guides and motion tracks. Pass `--cache DIRECTORY` to the first command to additionally match every original photo against [the URL and SHA256 register](sources.json). Images are not needed for the offline calculation.

## Input and calculation

The loose [front left 31688226](https://aletoparts.com/detail/front-left-door-glass-polestar-2-21-25-non-factory-tinted/) and [rear left 31688228](https://aletoparts.com/detail/rear-left-door-glass-polestar-2-21-25-non-factory-tinted/) listings show both faces of each pane against a numbered wall and floor. Black films are aftermarket. The physical glass continues beyond the film edge. The images show an earlier donor. The reverse views help check digitisation but share the same part and backdrop.

1. Image coordinates refer to 1200 × 675, except bore centroids recorded on 1920 × 1080 originals. The origin is upper left. Trace the outside edge and two apparent floor contacts. The first digitised horizontal and vertical rulers are wall coordinates. `horizontal` rows give the printed mark and its x and y. `vertical` records y centres at 5-unit intervals from `first`. Two columns of floor marks constrain perspective.
2. Assume square pixels, a centred pinhole, no distortion, perpendicular floor and backdrop, and 50 mm between five-unit marks. Fit the printed centres with a robust least-squares loss. Free parameters are focal length in scaled pixels, pitch, yaw, roll in degrees, floor-seam origin in pixels, local scale in pixels per mm, wall and floor offsets in printed units, and two floor column positions in mm. The RMS in the report refers to the fixture projections, not the glass.
3. Intersect the two contact rays with the floor. Tilt the trial cylinder about that chord until the extreme observed edge reaches the wall. Use the near or far intersection appropriate to the viewed face. Unroll along the cylinder axis and across its arc. The assumed bend radius is 1945 mm. An observed misplaced contact, lens distortion or even a non-square backdrop can shift the result.
4. Register one upper corner to an approximate in-model rail point. Use an in-plane angle of −1.1° front and −34° rear from matching the upper contour. The values `(2496, 304)` front and `(2619, 304)` rear are unrolled model coordinates. Convert back to XYZ with the model bend. The orientation and mounting offsets are assumptions. The glass holes don't participate in the camera fit.
5. Vary orientation, radius, wall gap and support location independently. This is a check of sensitivity to selected changes. It cannot bound all errors or give a manufacturing tolerance. Model geometry and observations share design inputs.

| Quantity | Face A | Reverse B | Chosen model |
|---|---:|---:|---:|
| Front pitch along the unrolled glass | 328.4 | 326.7 | 328 |
| Front fixture RMS per coordinate in px | 1.53 | 1.09 | — |
| Rear fixture RMS per coordinate in px | 1.42 | 1.18 | — |
| Rear hole X at −34° | 2944.0 | 2944.2 | ≈2944 |
| Rear hole X at −38° | 2979.6 | 2979.6 | — |

The near agreement between rear views conceals about 36 mm of sensitivity to just four degrees of registration. Do not make a bracket to these coordinates. The aperture contour remains a fit to the trial sash. Below the belt it follows the reconstructed lobes with relief at the channel ends. Bore diameter 14.8 and lateral sheet offset 4.8 mm are model choices. The photo evidence does not establish glass composition.

The rear-hole count is unresolved. [A parts illustration for 31688228](https://mamoparts.com/media/image/5f/88/5d/31688228-polestar-seitenscheibe-hintertur-links-b1.png), the [left pane](https://aletoparts.com/uploads/detail-hd/5d7/6af57e39975d7.jpeg) and the [right pane](https://aletoparts.com/uploads/detail-hd/a1d/6af57ef1c7a1d.jpeg) support one lower attachment. The [2023 NAGS catalogue, printed page 121](https://citsa.com.mx/admin/NAGS/DOC-20230711-WA0052..pdf#page=131) lists two holes for the earlier rear glass. The reconstruction uses the visible hole with a single rear slider. A verified drawing or inspection of the actual rear glass must resolve that conflict.

## Mechanism

Each [front carrier 31675630](https://aletoparts.com/detail/window-lift-mechanism-front-left-polestar-2-21-/) shows two rails, a crossed cable and four end pulleys. The [rear left 31675632](https://aletoparts.com/detail/window-lift-mechanism-rear-left-polestar-2-21-/) and [rear right](https://aletoparts.com/detail/window-lift-mechanism-rear-right-polestar-2-21-/) have one rail each. [31349757](https://aletoparts.com/detail/front-right-window-lift-motor-polestar-2-21-25/) and [31349758](https://aletoparts.com/detail/rear-left-window-lift-motor-polestar-2-21-25/) inform the motor and reduction case. The moulding, service apertures and pass-throughs follow the general layout of the photographs. The ribs, 13 front and 12 rear clamping positions per door, threaded inserts represented with smooth bores, fastener sizes and hidden stack are engineering hypotheses. The drive layouts are mirrored. A listing across several model years does not prove that the door shells or their mounts are interchangeable.

Each fixed folded guide follows the same cylinder and axial slide as its pane. The U-shaped hooks of each shoe surround the guide flanges. A pin, a flexible bush modelled without compression and an outer plate cross the glass. Front and rear arc travel are 380 and 192 mm in this model. The [MY24 manual](https://www.polestar.com/us/manual/polestar-2/2024/article/9123dd2a532821c2c0a8015129b77871/) establishes electrical operation. No manufacturer stroke is inferred. The viewer moves each pane and its clamps as rigid children of the door. The fixed cable shows routing and the sliding bore. Pulleys, drive cores and cable tension are static. There is no force, weatherproofing, safety-system or service-access simulation.

`tools/lift-check.py` inspects all 50 plate joints, 24 rail fixings, 6 glass and shoe joints and the guide flanges and cables at 101 window settings per guide. Separate collision tests examine the surrounding assembly. The checks establish internal consistency at their sample points. They do not certify OEM geometry.
