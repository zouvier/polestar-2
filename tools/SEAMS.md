# Inspect exterior seams in the closed model

Run `seams.py` on the full, closed `vehicle.glb` produced by this project. Python 3.11 or newer and NumPy are sufficient. No build, viewer, network, saved reference or installed geometry package is required. Output goes to stdout. All dimensions describe the reconstruction.

```sh
python3 tools/seams.py --self-test
python3 tools/seams_test.py
python3 tools/seams.py path/to/vehicle.glb
python3 tools/seams.py path/to/vehicle.glb --group hatch-quarter --pitch 5 --format csv
```

For a comparison, generate both reports with the **same script and station selection**. Any matching export can be the reference. Change the order to reverse the signed differences.

```sh
python3 tools/seams.py before/vehicle.glb --format json > before.json
python3 tools/seams.py after/vehicle.glb --compare before.json
python3 tools/seams.py after/vehicle.glb --compare before.json --format json > changes.json
```

Use repeated `--group` options to select pairs. The default samples 296 stations on 13 pairs across the two sides. `--pitch N` adds stations every N whole millimeters from the first guide on each pair, with linear interpolation of the search coordinates. All default stations remain. The optional denser run costs more time. `bumper-fender` follows the diagonal from the headlamp toward the front arch. The guide points stay inside the two corners to leave room to sample each shoulder. The synthetic tests build their own tiny GLBs in a temporary directory. They require no vehicle files.

## Reading a row

- The vehicle frame is in mm. X increases rearward from the nose, Y to vehicle right and Z above the nominal ground. L and R are as seated. `absY` is unsigned. Each side is cut independently. `component_A` and `component_B` give the exact order.
- `gap` is the projected opening **at a 1 mm setback** from each fitted outside shoulder. A recessed mask or return may occupy that span. It says nothing about minimum solid clearance or travel.
- `step` is A minus B at the opening midpoint, along the local outward normal. A positive value means A is proud of B. `tilt` is the difference in fitted shoulder angles in degrees. With strongly divergent shoulders, a single flushness value can be misleading.
- `center_*` and `lip_A_*`, `lip_B_*` locate the solution. `along_*` follows the seam toward increasing station, `across_*` points from A to B, and `normal_*` points out. A normal cut may shift the center slightly off the guide plane. `seed_distance` measures the offset from the guide inside one model. `center_movement` is the Euclidean separation of the two recovered centers across models.
- `step_at_65` compares direct first hits 6.5 mm back on either side. `back_25`, `back_50`, `back_75` and the matching `depth_*` report the first surface within 12 mm below the interpolated shoulders at three positions across the opening. Blank or null means no such hit.
- `gap_05` and `gap_15` vary the setback to 0.5 and 1.5 mm. `gap_fit_dev` is the maximum absolute change under alternate shoulder bands of 3–8 and 5–10 mm or tangent spans of ±4 and ±10 mm. `step_dev` and `tilt_dev` cover all six changes. Each probe changes one choice. Failed probes contribute no number. These describe estimator sensitivity, with no statistical confidence or physical error bound.

Only **measured** rows enter table ranges and signed `delta_*` comparisons. A **diagnostic** row has absolute tilt above 15°, a fit residual above 0.10 mm or a missing sensitivity probe, including a lip jump over 4 mm. A pair of usable rows with either one diagnostic gets only `diagnostic_delta_*` values. **Excluded** rows carry the failed check and guide, with no measurement or delta. Inspect all status changes. Exit status zero means the report ran, even if every row was excluded. The thresholds screen the estimator. They have no standing as manufacturing tolerances.

## How the gauge finds the surfaces

1. Read the declared P2 metre frame (X, Z, −Y), verify a single local buffer, static scene, component identities and position bounds. Check the reported hash and inventory separately against the intended export. Subsets can omit occluders. The reader expects indexed triangles with float positions, no transforms or deformation, and consistent outward winding.
2. Cut at the guide station and ±7 mm along the station axis. In each cut, find opposing outward edges in a symmetric ±40 mm across by ±14 mm outward search box. The face normal must have dot product above 0.5 with the initial outward direction. Reject missing, reversed or crop-limited extrema. Recenter on their midpoint. Neither model supplies a location to the other.
3. Start with a 5–10 mm band and iterate the fitted lips. The final shoulder line on each panel uses 21 uniformly spaced first hits 4–9 mm back from its lip. Bisect the two fitted directions. Clip the outward section segments to the prescribed setback and follow only the projected span connected to that shoulder. The opening must be positive and below 22 mm for this local estimator.
4. The chord through the two neighboring centers estimates seam direction. Reject a direction projecting less than 0.4 onto the station axis or a midpoint departure above 3 mm (`stencil_bend`). Recut perpendicular to the chord and repeat the fit.
5. Check first hits against all candidate installed parts at 0.1 mm and every 0.25 mm from 0.25 to 9 mm inboard on both panels. Reject another frontmost skin, a height discrepancy over 0.02 mm, or a hit less than 0.97 mm below the shoulder reference at any quarter point in the opening. Lenses count as surfaces regardless of transparency. Sensitivity probes reuse the geometry without rechecking assembly visibility.

The gauge samples a tessellation. A defect can lie between stations or rays. A different search feature, local angle, tessellation or return can change the reading. Check coordinates, normal rotation and center movement before attributing a delta to one part. See `docs/MEASUREMENT.md` for the separate work needed to evaluate a real interface.
