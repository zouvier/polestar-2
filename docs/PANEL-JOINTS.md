# Door trim, rear lamps and front bumper

[Inspect the door cladding](https://zouvier.github.io/polestar-2/#parts?q=door%20cladding) or [find the outer tail lamp covers](https://zouvier.github.io/polestar-2/#parts?q=outer%20tail%20lamp%20cover). Choose **In context** to see the neighboring parts. Open a door and its lower trim travels with it. The sill and wheel flares stay on the car. Open the liftback and the outer lamps stay on the rear quarters. The left lamp carrier, pod edge and inboard return share `tail-lamps-outer-tail-lamp-cover-l`. Use the [parent ID](VERIFICATION.md#stock-assembly-and-display-print) for its section or STL. Check [both left door edges](MEASUREMENT.md#compare-the-left-door-edges) in the sample from the same build.

## What changed

**Earlier 5,380-part study only.** These matched browser views show the [earlier door trim and lamp revision](VERIFICATION.md#door-trim-and-lamp-revision). The left column shows the [preceding online model](https://github.com/zouvier/polestar-2/commit/6cd1eded1e0567f3a86b5b3eefdeab2179c8ac7e). The right column shows that revision with the same camera and Magnesium paint. The measurements below belong to that comparison. The current exterior has different surfaces and shared details.

| Before | After |
| --- | --- |
| ![Front wheel flare extends past the door break. Background shows through and the label is distorted.](joints/front-before.png) | ![Front trim follows the door break. A hinge post backs the joint and the label is legible.](joints/front-after.png) |
| ![Lower trim joint is offset to the right of the painted door joint.](joints/center-before.png) | ![The trim joint follows the painted door joint down to the sill.](joints/center-after.png) |
| ![Open strips above and below the outer lamp reveal internal parts.](joints/lamp-before.png) | ![The dark perimeter follows the quarter panel above the lamp and bumper below.](joints/lamp-after.png) |

The center comparison used full detail. The front and lamp comparisons used that revision’s preview.

## How the pieces met in the earlier study

**Doors.** Each molding had its own end profile. A bevel gave the next door room to open. The fixed sill turned inward around the clips. Some painted metal remained visible at the bottom of the joint.

**Rear lamps.** That study separated the lens, dark masks, backing and adjacent panels. The masks extended behind the lens edges to screen the cavity. A narrow gap remained around the housing and beside the moving liftback.

**Front bumper.** The fog lamp surrounds returned toward the painted cover and the intake duct. At a section 565 mm from the centerline, the modeled upper and lower gaps fell from about 5.25 mm each to 1.61 and 1.36 mm.

## Earlier section measurements

These values came from cuts through that earlier model. For the doors, compare the center of each trim opening with the center of the corresponding body opening along the length of the car. At the rear arch the fixed flare supplies the rear edge. For the lamps, measure the shortest distance between the two profiles in the section.

| Model measurement in mm | Previous | Revised |
| --- | ---: | ---: |
| Absolute trim offset at the front fender, Z = 328 mm | 7.682 | 0.144 |
| Absolute trim offset between doors, Z = 328 mm | 11.355 | 0.755 |
| Absolute trim offset at the rear arch, Z = 328 mm | 1.675 | <0.001 |
| Upper mask to rear quarter, 745 mm from the centerline | 6.57 | 0.50 |
| Lower mask to bumper, 745 mm from the centerline | 6.37 | 0.60 |

The earlier [section check](../tools/panel-joints-check.py) sampled 17 trim sections per side plus the rear lamp openings, fog surrounds and duct. For the current build, use [the installed sections](VERIFICATION.md#seams-and-roof-openings) and compare in the same coordinate frame.

## Evidence and limits

The [2024 Car and Driver gallery](https://www.caranddriver.com/photos/g44961950/2024-polestar-2-drive-gallery/), [Polestar model-year brochure](https://www.polestar.com/dato-assets/11286/1697112395-fleet_polestar-2_brochure_my24_eu_230904.pdf) and [photos of a removed left sill](https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/left-driver-side-rocker-panel-side-skirt-trim-molding-31672591-polestar-2-2024) informed the visible edges and how the pieces separate. Market, trim and camera angle vary. The hidden returns, mounting positions and motion paths are estimates.

**Physical fit remains unverified.** In the earlier study, the moving front molding approached the fixed sill to about 0.21 mm at a modeled 67° opening. This cannot predict clearance on the current surfaces or the car. Measure the actual interface before designing a mating part.
