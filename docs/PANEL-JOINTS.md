# Door trim, rear lamps and front bumper

[Inspect the door cladding](https://zouvier.github.io/polestar-2/#parts?q=door%20cladding) or [find the outer tail lamp covers](https://zouvier.github.io/polestar-2/#parts?q=outer%20tail%20lamp%20cover). Choose **In context** to see the neighboring parts. Open a door and its lower trim travels with it. The sill and wheel flares stay on the car. Open the liftback and the outer lamps stay on the rear quarters.

## What changed

These matched browser views show the [earlier door trim and lamp revision](VERIFICATION.md#door-trim-and-lamp-revision). The left column shows the [preceding online model](https://github.com/zouvier/polestar-2/commit/6cd1eded1e0567f3a86b5b3eefdeab2179c8ac7e). The right column shows that revision with the same camera and Magnesium paint. The measurements below belong to that comparison. For a fresh export, use the [closed seam and motion checks](VERIFICATION.md#seams-and-roof-openings).

| Before | After |
| --- | --- |
| ![Front wheel flare extends past the door break. Background shows through and the label is distorted.](joints/front-before.png) | ![Front trim follows the door break. A hinge post backs the joint and the label is legible.](joints/front-after.png) |
| ![Lower trim joint is offset to the right of the painted door joint.](joints/center-before.png) | ![The trim joint follows the painted door joint down to the sill.](joints/center-after.png) |
| ![Open strips above and below the outer lamp reveal internal parts.](joints/lamp-before.png) | ![The dark perimeter follows the quarter panel above the lamp and bumper below.](joints/lamp-after.png) |

The center comparison uses full detail. The front and lamp comparisons use the initial preview. The preview now includes the two hinge posts, keeps the raised lettering on both front doors and retains more triangles around thin edges. The selectable originals supply measurements and STL downloads.

## How the pieces meet

**Doors.** Each molding has its own end profile. A bevel gives the next door room to open. The fixed sill turns inward around the clips. At the bottom of the joint you can still see some painted metal, especially when looking squarely at a light-colored car.

**Rear lamps.** The lens, dark upper and lower masks, backing and adjacent panels remain separate. The masks extend behind the edges of the lens to screen the cavity. A narrow gap remains around the housing and beside the moving liftback.

**Front bumper.** The fog lamp surrounds return toward the painted cover and the intake duct. At a section 565 mm from the centerline, the modeled upper and lower gaps fell from about 5.25 mm each to 1.61 and 1.36 mm.

## Reproduce the measurements

These values come from cuts through the full-size model. For the doors, compare the center of each trim opening with the center of the corresponding body opening along the length of the car. At the rear arch the fixed flare supplies the rear edge. For the lamps, measure the shortest distance between the two profiles in the section.

| Model measurement in mm | Previous | Revised |
| --- | ---: | ---: |
| Absolute trim offset at the front fender, Z = 328 mm | 7.682 | 0.144 |
| Absolute trim offset between doors, Z = 328 mm | 11.355 | 0.755 |
| Absolute trim offset at the rear arch, Z = 328 mm | 1.675 | <0.001 |
| Upper mask to rear quarter, 745 mm from the centerline | 6.57 | 0.50 |
| Lower mask to bumper, 745 mm from the centerline | 6.37 | 0.60 |

Use an installed model generated with the [build instructions](../README.md#generate-the-viewer-and-verify-the-set). Run the check from the repository root.

```sh
.venv/bin/python tools/panel-joints-check.py review-model
```

The [section check](../tools/panel-joints-check.py) samples 17 trim sections per side plus the rear lamp openings, fog surrounds and duct. It saves `reports/panel-joints-check.json`. The [browser check](../viewer/stream-check.mjs) also traces sightlines through the reduced preview at both front door gaps. See the [verification record](VERIFICATION.md) for the model identity and assembly checks.

## Evidence and limits

The [2024 Car and Driver gallery](https://www.caranddriver.com/photos/g44961950/2024-polestar-2-drive-gallery/), [Polestar model-year brochure](https://www.polestar.com/dato-assets/11286/1697112395-fleet_polestar-2_brochure_my24_eu_230904.pdf) and [photos of a removed left sill](https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/left-driver-side-rocker-panel-side-skirt-trim-molding-31672591-polestar-2-2024) informed the visible edges and how the pieces separate. Market, trim and camera angle vary. The hidden returns, mounting positions and motion paths are estimates.

**Physical fit remains unverified.** The numbers above describe this reconstruction. Clearance between a moving front molding and the fixed sill approaches 0.21 mm at a modeled 67° opening. The print process, real mounting points and panel movement can change that clearance. Measure the actual vehicle before designing a mating part. The original [v2.0.0 downloads](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0) retain the older geometry.
