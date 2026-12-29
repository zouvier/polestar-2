# What the model knows

The target is the **2024 Polestar 2 Long range Dual motor with Pilot, Plus and Performance packs**. The model uses US references and left-hand drive. Market, build month, VIN-specific parts, tire make, load, installed options and suspension settings have not been checked against a particular car.

The project team created the [exterior](THIRD-PARTY.md#project-exterior). The body shape, hidden construction, mounting points and material response are estimates. The references below give published dimensions and context. A precise coordinate on the digital model does not establish accuracy on a car.

## Body and cabin

| Nominal reference | Millimeters | Evidence and use |
| --- | ---: | --- |
| Length | 4,606 | [US model year 2024 manual](https://www.polestar.com/us/manual/polestar-2/2024/article/600bb602685314bdc0a80151151322eb/) |
| Front overhang / wheelbase / rear overhang | 860 / 2,735 / 1,011 | [MY24 dimension drawing, p. 29](https://www.polestar.com/dato-assets/11286/1699550860-polestar-2-my24-broschure-09112023.pdf#page=29) and [Performance drawing, p. 57](https://www.polestar.com/dato-assets/11286/1697112395-fleet_polestar-2_brochure_my24_eu_230904.pdf#page=57). The three dimensions sum to the published length. |
| Width / mirrors deployed | 1,859 / 1,985 | [US manual](https://www.polestar.com/us/manual/polestar-2/2024/article/600bb602685314bdc0a80151151322eb/). Keep the two width definitions separate. |
| Performance height | 1,473 | Same manual. Includes antenna at curb weight plus one occupant. The 1,479 figure is for cars without Performance. |
| Track, front / rear | 1,602 / 1,601 | Same manual. Wheel center planes on the nominal car. |
| Clearance, front / rear | 146 / 161 | Same manual, Performance at curb weight plus one person. The model uses two centerline shield samples as proxies. The documentation does not locate all low points. |
| Cargo floor width / length / folded length | 939 / 1,020 / 1,776 | Same manual. The model has an illustrative floor with seats up. The [cargo article](https://www.polestar.com/us/manual/polestar-2/2024/article/826d29f202b789b2c0a80151285659cb/) gives different widths at the side panels and pockets. Do not use this rectangular floor as a liner pattern. |

**Parked model.** The stock GLB runs from X = −35.597 to +4,582.627 mm, a length of 4,618.224 mm. Its mirrors span 1,928.297 mm. With mirrors excluded, the rear tires set the width at 1,855.000 mm. Excluding both mirrors and wheels leaves 1,837.060 mm across the body. The highest point is the panoramic glass at Z = 1,441.678 mm, above the antenna. The nominal front plane stays at X = 0. Keep this [coordinate frame](MEASUREMENT.md#coordinate-contract) when comparing files.

Use `reports/dimensions.json` and the five-page `dimensions.pdf` in the [reference pack](../README.md#pick-a-file) to compare the mesh and the published values. The two [cargo examples](CABIN.md#cargo-floor-section) intersect the closed liftback. Nominal floor dimensions do not establish usable space.

The [EU fleet brochure](https://www.polestar.com/dato-assets/11286/1697112395-fleet_polestar-2_brochure_my24_eu_230904.pdf) supplies appearance references for the closed SmartZone, lights, panoramic roof, Performance wheels, front brake styling, valve caps, gold belts and cabin. The screen diagonals are 11.15 and 12.3 inches on p. 48. The bezels, aspect ratios and positions are estimates. The earlier [design filing USD924730S1, figures 3 to 7](https://patents.google.com/patent/USD924730S1/en) gives context on the original proportions. The model uses the facelift nose.

A 2,736 mm value in the fleet brochure's table differs from its dimensioned drawing. The model uses 2,735 mm from the US manual and both dimensioned drawings. Conflicting plan annotations do not override the manual's width and track.

### How the drawing was used

The earlier procedural study in `src/body.cpp` used ten cubic B-spline patches shaped using longitudinal elevations, plan outlines and photographs. The drawing provides no complete transverse sections. The two fitted wheel centers in the side illustration correspond to about 345 mm above the page's ground line. The model uses 345 mm. The nominal free radius from 245/40 R20 is 352 mm, so the illustrated posture involves a 7 mm difference. Actual static loaded radii remain unknown.

In that technical study, `tools/illustration.py` checked 46 longitudinal stations against the same page used during fitting. One pixel represents roughly 4.7 mm vertically and 4.9 mm laterally. The test includes silhouette features such as handles, antennas, mirrors and edge strokes. Its results in `reports/illustration.json` describe agreement with a drawing. They give no error bound for the project exterior or hidden features.

| Exact input | SHA-256 |
| --- | --- |
| [EU fleet PDF](https://www.polestar.com/dato-assets/11286/1697112395-fleet_polestar-2_brochure_my24_eu_230904.pdf) | `a4cfd575d59a69d52552bf97dc2988fc9419937bb84984f89bf835c4f1a1af9b` |
| [German MY24 PDF](https://www.polestar.com/dato-assets/11286/1699550860-polestar-2-my24-broschure-09112023.pdf) | `dcb933b25af10a2833a527e88ed40133029c8195a68183a0021f2110bf633b04` |

## Wheels and brakes

Polestar publishes the front and rear widths and offsets in its [MY24 wheel table](https://www.polestar.com/uk/manual/polestar-2/2024/article/2bdfa513685a4481c0a80151642cf7b2/). It expressly excludes the standard 19-inch and standard 20-inch wheels for the large Performance brakes. The [US tire table](https://www.polestar.com/us/manual/polestar-2/2024/article/a415e1d76853121dc0a80151286aa2f4/) includes 245/40 R20. A matching size alone cannot demonstrate spoke or barrel clearance.

| ID | Front / rear rim width in inches | Front / rear ET in mm | Tire | Basis |
| --- | ---: | ---: | --- | --- |
| `factory20` | 8 / 9 | 50 / 53 | 245/40 R20 | Factory Performance baseline. The forged face is reconstructed from the [MY24 wheel photograph, p. 46](https://www.polestar.com/dato-assets/11286/1697112395-fleet_polestar-2_brochure_my24_eu_230904.pdf#page=46). |
| `square20` | 8.5 / 8.5 | 48 / 48 | 245/40 R20 | [Team 1EV EXL115](https://evsportline.com/collections/team-1ev-wheels/products/1ev-exl115-20-polestar-2-fully-forged-lightweight-wheel-and-tire-package-set-of-4) dimensions. Generic split face. |
| `study19` | 8.5 / 8.5 | 42 / 42 | 245/45 R19 | [Mann Engineering SL6](https://www.mann-engineering.com/collections/speedline-excludes-pff7s/products/speedline-corse-sl6-vettore-19x8-5-et42-5x108-set-of-4) dimensions. Tire combination and radial face are hypothetical. |
| `study21` | 8.5 / 9 | 50 / 53 | 245/35 R21 | [2023 BST-only dimensions](https://www.polestar.com/uk/manual/polestar-2/2023/article/2bdfa513685a4481c0a80151642cf7b2/). Generic comparison on the PPP body. |

Any vendor fit statement applies only to that vendor's exact product. The generic faces have no such validation. Wheel lips, spokes, well liners, steering sweep, damper envelope, tire shoulders, tread and deflection are unmeasured. The visual and display wheels have no manufacturing hole or seat definition.

The calculation holds the inferred mounting faces at absolute Y of 851.0 front and 853.5 rear, from half the published track plus stock ET. It assumes parallel planes with zero alignment angles. Center position is face minus ET. Bead planes are center plus or minus half the nominal bead width. The [EXL115 listing](https://evsportline.com/collections/team-1ev-wheels/products/1ev-exl115-20-polestar-2-fully-forged-lightweight-wheel-and-tire-package-set-of-4) also lists a 5 × 108 pattern and 63.4 mm wheel bore. Neither is a tolerance specification.

- [Brembo 09.D841.33](https://www.bremboparts.com/europe/en/catalogue/disc/09-D841-33) and [09.D841.43](https://www.bremboparts.com/europe/en/catalogue/disc/09-D841-43) are replacement references. The [front section drawing](https://www.bremboparts.com/en/media/product/images/1920-1920-Fix/952a7521-f7fb-499c-b20c-5472c7e368f2) gives a 375 × 35 mm disc, height 48, five 15.8 holes on 108 PCD, 172.5 / 164.5 hat diameters and 7 flange. The model uses the midpoint of the 63.547 to 63.660 mm disc pilot interval. This is a separate feature from the wheel bore.
- [Brembo 09.C939.21](https://www.bremboparts.com/europe/en/catalogue/disc/09-C939-21) provides the rear reference, 340 × 20 mm and height 43. Its hat, hole details and profile transitions are simplified. [Polestar's general specifications](https://www.polestar.com/global/polestar-2/specifications/) are a secondary cross-check only.
- The brake and wheel meshes illustrate external shapes. The [five installed STEP sets](VERIFICATION.md#native-cad-and-component-meshes) cover the hood, carpet and related hardware. Use `sections/wheels/` for the right front and right rear stock wheel sections. The earlier independent disc CAD studies omit vent passages, materials, manufacturing radii, tolerances, retainers and balance features. Fit checks require a validated Performance brake clearance template and an actual wheel section.

## Can 2022 coordinates carry over?

**Some interfaces have good cross-year evidence.** There is no general interchangeability rule. The [2022 US manual](https://www.polestar.com/us/manual/polestar-2/2022/article/600bb602685314bdc0a80151151322eb/) and [2024 US manual](https://www.polestar.com/us/manual/polestar-2/2024/article/600bb602685314bdc0a80151151322eb/) agree on length, width, wheelbase and tracks. They give different Performance heights, 1,477 and 1,473 mm respectively. The height difference alone does not locate a changed body point.

| Area | Evidence | Permitted inference for modeling |
| --- | --- | --- |
| Motors | The [2022 US table](https://www.polestar.com/us/manual/polestar-2/2022/article/4fa6060e68531365c0a8015104582226/) gives EAD 3.1 permanent-magnet synchronous motors on both axles. The [2024 US table](https://www.polestar.com/us/manual/polestar-2/2024/article/4fa6060e68531365c0a8015104582226/) lists an asynchronous front motor and a permanent-magnet synchronous rear motor. | The change extends beyond the grille. Identifying a different drive unit does not establish which body holes changed. |
| Sill and aero parts | CSR lists [SS658 side skirts](https://csr-automotive.com/seitenschweller-fuer-polestar-2-ss658) through the facelift and [CSL822 front lip](https://csr-automotive.com/csr-frontlippe-frontspoiler-mit-abe-fuer-polestar-2-csl822) from 2020. The [HSB117 rear window spoiler](https://csr-automotive.com/csr-dachspoiler-heckscheibenblende-mit-ttg-fuer-polestar-2-hsb117) listing stops at 2023. | These are vendor applications for particular products. Adhesive or adaptable fasteners can work across differences in geometry. A listing end date does not prove that a mounting point changed. |
| Mudflaps | [2022](https://www.polestar.com/us/manual/polestar-2/2022/article/03fc7b070649fcccc0a801513f993bc8/) and [2024](https://www.polestar.com/us/manual/polestar-2/2024/article/03fc7b070649fcccc0a801513f993bc8/) specify front kit 32341467 and rear kit 32341471. Both describe possible screw-hole offset. | Same accessory kits. Exact centers and variation remain open. |
| UK towbar | The [2022](https://www.polestar.com/uk/manual/polestar-2/2022/article/fb621c8c02d1580bc0a801511e34d428/) and [2024](https://www.polestar.com/uk/manual/polestar-2/2024/article/fb621c8c02d1580bc0a801511e34d428/) tables agree on A through I. | A 1082, B 83, C 6, D 145, E 67, F 8 degrees, G 380, H 1048, I 524. Lengths in mm. The diagrams could not be retrieved reliably. These remain UK table entries with no assumed conversion to US XYZ. |
| Rear hitch | [Torklift X6030S](https://torkliftcentral.com/trailer-hitches/rear-mounted-receiver-hitches/ecohitch/polestar/polestar-2-trailer-hitch-by-ecohitchr-stainless-steel) lists both years. [Westfalia instructions](https://www.westfalia-automotive.com/fileadmin/pdf/ahv/320-volvo/a320187691102.pdf#page=8) and [Brink installation drawings](https://etowbars.com/pdfs/Polestar-2-Towbar-detachable.pdf#page=3) show interfaces. | Useful mounting context. No complete hardpoint survey. The [older accessory sheet](https://polestar-fans.fra1.digitaloceanspaces.com/original/3X/4/a/4a550bdd11ecf518732f4232f7057fb607fa3abf.pdf#page=44) measures a 2021 trim operation. |
| Front cover | [2024 parts diagram](https://sweden-parts.pl/schemat/zderzak-przedni-p-033108601300-20900c8af8a588396) and [2021–24 supplier](https://www.paintedoemparts.com/product-page/painted-2021-2024-polestar-2-front-tow-hook-cover-genuine-oem) point to 39795011. | A lead for a single cover. The perimeter and tabs are unmeasured. The grille and sensor surrounds require separate verification. |
| Bumper hardware | [Bracket 31663668](https://aletoparts.com/detail/front-bumper-bracket-left-polestar-2-21-/) and [reinforcement 32262382](https://aletoparts.com/detail/polestar-2-front-bumper-reinforcement-21-25-dented/) appear on 2022 donor listings. | MY24 PPP applicability unconfirmed. No mounting holes were placed from those listings. |
| Roof rack | [Thule fitting kit 145261](https://www.thule.com/-/s/approved/std.lang.all/00/01/5560740001.pdf?rev=2.3#page=2) and [Polestar load carrier guidance](https://www.polestar.com/us/manual/polestar-2/2024/article/a7a28377c8895798c0a801512be7171f/). | Rack adjustment dimensions do not locate the contacts. The modeled [inserts and web holes](STRUCTURE.md#mounting-holes-and-fasteners) are offset. |

## Further geometry sources investigated

- [I-CAR's Polestar repair index](https://rts.i-car.com/oem-information/polestar.html) points to [Polestar Tech Hub](https://polestartechhub.com/). The relevant next document is a model-year and VIN-applicable dimensional repair sheet or fixture drawing with datum definitions. The [bumper position statement](https://rts.i-car.com/images/pdf/oem-info/polestar/position-statements/78560.pdf) matters for sensor-adjacent work.
- A [commercial body-dimension listing](https://cargeometry.org/polestar/2091-polestar-2-2021-2027-body-dimensions.html) advertises several years. Its public example represents a 2022 AWD car. Its contents and MY24 applicability were not verified.
- [Front tow cover scan listing](https://cults3d.com/en/3d-model/tool/polestar-2-front-tow-eye-cover-exact-3d-scan-printable), [rear cover project](https://makerworld.com/en/models/2783659-polestar-2-rear-tow-cover-model) and [fit discussion](https://www.reddit.com/r/Polestar/comments/1t5mvo1/measurements_for_a_3d_print_repair/), [owner console bin](https://www.printables.com/en/model/978727-polestar-2-bin-for-the-central-console) and [owner discussion](https://www.reddit.com/r/Polestar/comments/1evg34q/bin_for_the_center_console_of_the_polestar_2_3d/) are local leads only. None was imported or treated as a manufacturer measurement.

The available references provide no verifiable complete MY24 PPP engineering surface set, measured full-car scan, coordinate register or original Performance caliper clearance template. This is a statement about the evidence obtained. A supplier, repair database or specialist may hold additional data. No private service records were used.
