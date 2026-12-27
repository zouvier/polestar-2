# Inspect full mesh sections beside the seam gauge

Run from the project root with the same closed, static P2 export, Python 3.11+ and NumPy used by `tools/seams.py`. Keep the two scripts together. No network, viewer or rebuild is involved.

```sh
python3 tools/seam_sections_test.py
python3 tools/seam_sections.py model/vehicle.glb > sections.json
python3 tools/seam_sections.py model/vehicle.glb --group lamp-hood --controls
```

The default includes all **diagnostic** and **excluded** stations. Add `--controls` for measured neighbors. Repeat `--group` to limit the run. Verify the GLB hash and component count against the intended full export. A partial model can omit an occluder.

Each original `gauge` row comes directly from `seams.record`. Its status, reason and absent fields remain authoritative. A normal recut uses the original fitted frame, even when a later visibility veto prevented a reading. If the solver could not construct that plane, the supplemental cut is the **original axial guide** at the unchanged seed. Compare planes explicitly.

## What the two profiles mean

- `full_profiles` uses every complete triangle intersection segment of each named component on that plane. `nearest_loops` keeps one closed contour on each part, chosen independently by shortest distance to the frame origin. A plane can cut another branch far away. Inspect both locations before attributing either result to the seam. A nearby contour is a locator assumption. Neither mode infers the identity of a cover or trim piece.
- `minimum.distance` is the shortest straight-line distance between section boundaries, including hidden returns. It uses true segment intersections and endpoint projections on the entire surviving segment pairs. Their bounding boxes only prune candidates beyond a known upper bound. This does not establish separation elsewhere in 3D, containment, collision-free travel or fit.
- `profile_support.du` subtracts the greatest A coordinate from the least B coordinate along the across direction. Positive values leave a projected interval between those profiles. Negative values mean overlap in this view. Other parts may cover that interval. The reported `distance` in this block joins those two extrema and may be much longer than the minimum. Neither is a visible gap or the gauge's 1 mm setback opening.
- `xyz` is in vehicle millimeters, rearward, right and up. `uv` is across and outward from the reported center. Signed components are B minus A. A positive `dv` puts the second witness farther out. This differs from the gauge's A-minus-B shoulder step. `triangle` is the zero-based face index in the component's GLB primitive. `dot_out` uses one incident triangle at a corner. Exact ties may admit other witnesses.

Only connections use endpoint keys rounded to seven decimal places in mm. Distance calculations use the unrounded sections. The helper reports `unknown` for empty, through-vertex, unresolved or ambiguous sections. A full result can survive rejection of a nearest loop. No offset plane is substituted. Check for distant extrema and closely aligned silhouettes, where small view changes can move the supporting point substantially. The extension does not certify topology, exterior visibility, tolerances or actual vehicle dimensions. Follow [the gauge rules](SEAMS.md) for exterior comparisons.
