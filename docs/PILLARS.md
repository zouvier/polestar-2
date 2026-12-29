# Windshield trim

[Find the windshield trim](https://zouvier.github.io/polestar-2/#parts?q=windshield%20trim) in **Parts**. Select **In context** to see the cover beside the windshield and door frame. Use **Part only** for the cover, then open the door. The two covers stay on the body. The windshield seal shares `glazing-seals-windscreen-frit`. Use the parent for surface checks and the installed STL.

Use [a matching build](../README.md#generate-the-viewer-and-verify-the-set) for sections. The exterior solids have estimated backing and returns. Verify both sides of an interface on the car before designing a mating part.

## What changed

**Earlier trim study only.** The image, profile ratios, gaps and test below belong to the [5,380-part windshield revision](VERIFICATION.md#windshield-trim-revision). They do not describe the current project surfaces.

![Earlier trim study. The revised black cover spans more of the painted strip. Blue identifies the right cover in the second row.](pillar-review.jpg)

The original strip followed the recessed roof rail. Its middle narrowed enough to show a strip of painted metal next to each door. That revision extended the cover toward the sash and folded it behind its visible edge. A dark joint and some paint remained beside the mirror. The study used separate solids for the covers, fixed frame, door sashes, glass and seals.

In that study, only two installed STL files changed among the 5,380 stock components. Six nearby painted panels also had updated vertex shading in the GLB. The windscreen geometry, panel positions, wheel options and motion tracks were unchanged. The v2.0.0 model retained the earlier covers.

| Side | Fixed component ID | Candidate reference |
| --- | --- | --- |
| Left | `glazing-seals-a-pillar-applique-l` | [31672585](https://zouvier.github.io/polestar-2/#parts?q=31672585) |
| Right | `glazing-seals-a-pillar-applique-r` | [31672586](https://zouvier.github.io/polestar-2/#parts?q=31672586) |

The [catalogue](../config/part-numbers.json) lists the supporting references. The numbers identify possible matches. Confirm the vehicle, side and finish separately.

## How to interpret the measurements

The [MY24 press gallery](https://www.caranddriver.com/photos/g42636028/2024-polestar-2-gallery/) shows a continuous dark band. In the [left](https://hips.hearstapps.com/hmg-prod/images/663198-20230124-polestar-2-my24-1674573137.jpg) and [right](https://hips.hearstapps.com/hmg-prod/images/663201-20230124-polestar-2-my24-1674573139.jpg) views, the band at halfway is roughly 96% and 98% of the average width at 20% and 80% of the distance from the cowl to the roof. Width was read perpendicular to the projected door-edge chord. The old model measured 52% in a side projection. The revised trim measured 91% and still widened toward the roof.

We also checked [dual-motor road-test views](https://www.caranddriver.com/photos/g44961950/2024-polestar-2-drive-gallery/) and [photos of a 2024 donor car](https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/local-pickup-only-front-windshield-window-glass-oem-31688222-polestar-2-2024). Reflections and perspective obscure the seam. Moving the apparent boundary by two pixels affects the side ratios. These images support changing the trim but do not resolve the true glass curvature, wall thickness or mounting locations.

The gap below is the shortest distance between the cover and the outer sash pressing within a section perpendicular to the model's rake. The section runs through the entire solid including the folded return. The numbers describe both sides of that earlier reconstruction.

| Section from cowl to roof | Previous gap | Revised gap |
| --- | ---: | ---: |
| 25% | 17.0 mm | 3.1 mm |
| 50% | 13.4 mm | 2.3 mm |
| 75% | 9.3 mm | 2.2 mm |

Across the full surfaces, the smallest sampled distance to the moving door was 1.55 mm at the closing plate with the door shut. Minimum distances to the fixed rail, glass and seal were 0.89, 1.33 and 1.55 mm. These are digital checks. They establish neither continuous clearance nor physical fit. The folded edge and nominal 1.18 mm offset are estimates. No factory clip locations are implied.

## Recheck a build

The earlier [pillar check](../tools/pillar-check.py) sampled five sections per side and 68 door poses on that revision. For the installed project, inspect the cover IDs above with **Section**. Use [registered measurements](MEASUREMENT.md) to check the actual interface.
