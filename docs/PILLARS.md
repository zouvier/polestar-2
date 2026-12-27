# Windshield trim

[Inspect both covers](https://zouvier.github.io/polestar-2/#parts?q=windshield%20trim) in **Parts**. Select **In context** to see how one sits against the windshield and door frame. Choose **Part only** to inspect the folded edge or download the installed STL in millimetres. Each cover stays on the body when the door opens.

![Matched views before and after. The middle of the black cover now spans the exposed paint. Blue identifies the right cover in the second row.](pillar-review.jpg)

## What changed

These views and figures describe the [earlier windshield trim revision](VERIFICATION.md#windshield-trim-revision). For the current source, inspect the full mesh in a [local build](../README.md#generate-the-viewer-and-verify-the-set). The [reduced preview](VERIFICATION.md#seams-and-roof-openings) simplifies the windshield edges.

The original strip followed the recessed roof rail. Its middle narrowed enough to show a strip of painted metal next to each door. The revised cover extends toward the sash and folds back behind its visible edge. A dark joint and a small area of paint beside the mirror remain. The two covers, fixed frame, door sashes, glass and seals are separate solids.

Only two installed STL files changed among the 5,380 stock components. Six nearby painted panels also have updated vertex shading in the GLB. The windscreen geometry, panel positions, wheel options and motion tracks are unchanged. The [v2.0.0 downloads](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0) retain the earlier covers.

| Side | Fixed component ID | Candidate reference |
| --- | --- | --- |
| Left | `glazing-seals-a-pillar-applique-l` | [31672585](https://zouvier.github.io/polestar-2/#parts?q=31672585) |
| Right | `glazing-seals-a-pillar-applique-r` | [31672586](https://zouvier.github.io/polestar-2/#parts?q=31672586) |

The [catalogue](../config/part-numbers.json) lists the supporting references. The numbers identify possible matches. Confirm the vehicle, side and finish separately.

## How to interpret the measurements

The [MY24 press gallery](https://www.caranddriver.com/photos/g42636028/2024-polestar-2-gallery/) shows a continuous dark band. In the [left](https://hips.hearstapps.com/hmg-prod/images/663198-20230124-polestar-2-my24-1674573137.jpg) and [right](https://hips.hearstapps.com/hmg-prod/images/663201-20230124-polestar-2-my24-1674573139.jpg) views, the band at halfway is roughly 96% and 98% of the average width at 20% and 80% of the distance from the cowl to the roof. Width was read perpendicular to the projected door-edge chord. The old model measured 52% in a side projection. The revised one measures 91%. The band still widens toward the roof.

We also checked [dual-motor road-test views](https://www.caranddriver.com/photos/g44961950/2024-polestar-2-drive-gallery/) and [photos of a 2024 donor car](https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/local-pickup-only-front-windshield-window-glass-oem-31688222-polestar-2-2024). Reflections and perspective obscure the seam. Moving the apparent boundary by two pixels affects the side ratios. These images support changing the trim but do not resolve the true glass curvature, wall thickness or mounting locations.

The gap below is the shortest distance between the cover and the outer sash pressing within a section perpendicular to the model's rake. The section runs through the entire solid including the folded return. The numbers describe both sides of the reconstruction.

| Section from cowl to roof | Previous gap | Revised gap |
| --- | ---: | ---: |
| 25% | 17.0 mm | 3.1 mm |
| 50% | 13.4 mm | 2.3 mm |
| 75% | 9.3 mm | 2.2 mm |

Across the full surfaces, the smallest sampled distance to the moving door was 1.55 mm at the closing plate with the door shut. Minimum distances to the fixed rail, glass and seal were 0.89, 1.33 and 1.55 mm. These are digital checks. They establish neither continuous clearance nor physical fit. The folded edge and nominal 1.18 mm offset are estimates. No factory clip locations are implied.

## Recheck a build

Run `.venv/bin/python tools/pillar-check.py review-model` after [generating the model](../README.md#generate-the-viewer-and-verify-the-set). It reads the GLB and motion table, checks both closed solids, compares five sections per side and evaluates five neighboring moving parts through 68 poses per door, from 0° to 67°. The report is `reports/pillar-check.json`. The test limits apply to this design only.

Use the [measurement workflow](MEASUREMENT.md) to register a scan or verify the actual interface before designing a mating part.
