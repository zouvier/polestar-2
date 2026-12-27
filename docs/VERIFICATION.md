# V2 verification record

Use this record with a [local build](../README.md#generate-the-viewer-and-verify-the-set). The [hosted viewer](https://zouvier.github.io/polestar-2/) can run a different revision. The [v2.0.0 downloads](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0) retain their [original checks](#v200-stock-assembly). Measurements below describe the reconstruction. Physical fit remains unverified.

[Print and CAD](#stock-assembly-and-display-print) · [Motion limits](#clearance-and-movement-limits) · [Seams](#seams-and-roof-openings) · [Related units](#related-assembly-views) · [Parking looms](#parking-sensor-harnesses) · [Wiring](#wiring-lookup) · [Catalog](#part-number-lookup) · [Repeat the checks](#repeating-checks)

## Stock assembly and display print

The stock `vehicle.glb` has **5,634 parts in 129 assemblies** and **24,722,272 triangles**. The layers contain 3,809 exterior parts, 1,577 cabin parts and 248 wheel and brake parts. All 5,599 previous IDs remain. Join files by `component_id`. Row positions can change.

The 35 additions are [12 cargo floor pieces](CABIN.md#cargo-floor-section), [four front extension keepers, four drive shelf parts and three plate light bridges](STRUCTURE.md#mounting-holes-and-fasteners), [eight rear liner seats](STRUCTURE.md#rear-damper-protection-and-access) and [four lamp leads](#rear-lamp-leads). Of the additions, only the two upper lamp leads move on a track. They follow the liftback. In all, 1,703 parts move on 61 tracks. **Explode** uses separate display paths.

Twelve existing meshes changed shape. They are the hood, liftback, windshield seal, four extension pins, four flap spacers and plate light cassette. Only the shading changed on the roof leading panel and the two rear quarter and roof rail panels.

The checked local `--no-step` export used the US MY24 left-hand-drive Long range Dual motor with Pilot, Plus and Performance, `factory20` wheels, Magnesium paint and Zinc Nappa. The SHA-256 of `vehicle.glb` was `c655f4c2b3ead033107cec8da27b8099461ac891d1cc3c3e781b93c7248acdbd`. The model and viewer can be generated separately. Use matching input files.

| File or check | What it shows |
| --- | --- |
| `parts/P2-assembled-mm.3mf` | One build item groups 5,634 mesh objects in 129 assemblies. Keep their installed positions in millimeters. The mesh `partnumber` is the model ID. To try another wheel setup, replace all 248 stock wheel and brake parts with one 244-part set from `parts/wheels/`. That gives 5,630 installed parts. The alternate 3MFs contain only the replacement layers. |
| Component STLs | `parts/stl/` contains 5,634 stock files. The three alternate sets under `parts/wheels/` add 732 files for a total of 6,366 component STLs. Use millimeters and preserve the common origin. |
| `print/factory20-full-mm` and `print/factory20-1to24` | Each has an STL and a 3MF. The stock display model has one solid, fixed wheels and 314,244 triangles. Its spans including mirrors round to 4,606 × 1,985 × 1,473 mm at full size and 191.917 × 82.708 × 61.375 mm at 1:24. |
| Display prints | All seven files in `print/` match the 5,599-part build byte for byte. The single solid omits the 35 additions. Use the [display check](../tools/validate.py) for scale and mesh checks. |

The SHA-256 of the stock assembly 3MF is `1743df7c67c6e9cc9b043f5aa68e91a9a432d446446a59de1b58b3b0ffecffdd`. The `volume_mm3` values in `parts/parts.csv` total 1,004,515,105 mm³ rounded to the nearest cubic millimeter. That sum covers the separate components. Use the display file and your slicer for a material estimate.

The [3MF archive test](../tests/print_archive.cpp) checks small packages and write failures. The [parts check](../tools/parts-check.py) compares STLs and assemblies with the GLBs. Use the [glTF checks](../viewer/glb-check.mjs) for the vehicle and layers and the [offline file check](../viewer/roundtrip.mjs) for STL readback. Agreement between digital files gives no manufacturing tolerance.

### Two bench checks at full size

The 50 samples in the [local build](../tools/generate-set.sh) comprise 26 gauge files, ten surface files and 14 coupon files. The digital checks cover the four [right-side strips](MEASUREMENT.md#quick-field-check), both surface grids, both coupon pairs and all three US Letter pages in the [profile sheets](../tools/profiles.py) and [crease sheet](../tools/shoulders.py). Find them in `gauges/print-at-100-percent.pdf` and `gauges/door-creases.pdf`. Use the sheets from the same build. The small car illustrations can change even when the profile outlines match.

In the earlier 5,572-part build, the four strips met their [directional gap targets](MEASUREMENT.md#read-the-gauge-offsets) on the installed STL and GLB meshes. All four gaps were smaller than requested against the smooth STEP faces. These comparisons use the strips at their model coordinates. The printed edges set no physical gap.

The [left door sample](MEASUREMENT.md#compare-the-left-door-edges) keeps the gap between adjacent skin edges. In `parts/door-gap-proof/origin.json` the minimum separation over both crops is 2.220 mm rounded. Moving the pieces independently changes that gap.

The [right door and hood coupons](MEASUREMENT.md#compare-a-pair-of-printed-surfaces) pair each surface with its inverse at zero designed gap. The earlier [coupon check](../tools/coupon-check.py) compared each flat STL with its 3MF and repeated the test from the exported panel STL. Each pair covered 32,400 mm². The largest absolute difference between the halves stayed below 0.000002 mm on the door and 0.000004 mm on the hood. These are digital comparisons. No physical print was tested.

The 14 coupon files and five left door samples matched byte for byte between the 5,572-part and 5,599-part builds. The STL and 3MF triangles matched for both door edges and all four flat coupon halves in that comparison. Agreement in a small sample cannot establish the shape of the rest of the hood.

The [contact test](../tests/contact.cpp) checks each coupon half independently. Rounding away shallow door bends changed the two volumes in opposite directions, so their sum could still pass. The [generator](../src/coupon.cpp) retains the bends and checks the exported precision.

The [display model](../src/print.cpp) combines the shells of the antenna hull before joining it to the roof. The [reference test](../tests/tests.cpp) checks the outer profile and internal boundaries along six rays. The [seat test](../tests/antenna_seat.cpp) checks the separate cover, tape and roof. A solid display print says nothing about the real bond or fasteners.

### Native CAD and component meshes

**Stock STEP check.** The [reference test](../tests/tests.cpp) wrote `cad/vehicle.step` separately from the `--no-step` model above. Open CASCADE reopened the millimeter AP214 file with **3,514 valid solids** and 210,383 faces. The solids represent 3,482 components, 24 door pull envelopes and eight tire or acoustic strip sections. **2,120 IDs have no native solid.**

`body-and-discs.step` contains 3,438 products, including 168 of the 172 brake parts. The stock wheel set adds 76. Each alternate wheel STEP has 72 products and excludes the brakes. Only the stock vehicle was checked as a complete STEP file. The [installed overlap check](#clearance-and-movement-limits) used meshes.

Six [lamp files](../tests/optic_products.hpp) cover 169 existing parts. Eight [brake files](../tests/brake_cad_test.hpp) cover 160 brake parts, including the caliper bodies and rear slider brackets. Two [belt and seat files](../tests/belt_products.hpp) cover 70. Of the 35 new parts, only four keepers in `front-beam.step` and eight seats in `wheel-liners.step` have native solids. Use the meshes for the other 23, the two outer rear marker prisms and all four brake splash panels.

The [native STEP writer](../src/cad.cpp) also groups rear opener lights in `rear-release-lights.step` and tray supports in `front-shields.step`. Loading a subset beside the vehicle duplicates parts.

For a full build, inspect `step_file`, `step_product` and `step_scope` in `parts/parts.csv`. A component, an envelope and a tire section have different coverage. The native STEP fields are blank with `--no-step`. Use the component meshes for the tank and pumps, windshield seal and panoramic glass seal. The [full build](../tools/generate-set.sh) can also make [faceted STEP files](../tools/faceted/complete.py) from STLs. These preserve the triangles. They cannot recover the original engineering surfaces. The native check did not produce a full faceted set.

### Clearance and movement limits

The [mounting checks](STRUCTURE.md#mounting-holes-and-fasteners) cover selected pairs. A seated joint can have a clear bore and still trap a screw during withdrawal. None of these tests establishes tool access, retention, load capacity or a removal sequence.

**Installed parts.** The [parts check](../tools/parts-check.py) compares each wheel setup with the installed body. See `reports/parts-check.json` after running it. Touching surfaces can have zero shared volume. The check gives no minimum gap during motion, removal or **Explode**.

**Installed results.** The stock check screened all 15,868,161 pairs and ran 39,401 solid intersection tests. Each alternate added 1,343,830 pairs by reusing the common body and cabin checks. In all, 19,899,651 pairs were screened and 46,637 needed solid tests. No shared volume was found.

**Sampled motion.** A separate stock check covered 51 parts with new or changed geometry or display paths. Of 286,008 pairs involving them, 102,076 could move relative to one another. Of those, 673 pairs needed a total of 7,880 solid tests. The samples showed no overlap or minor contact. This leaves motion between samples and other slider combinations open.

**Cooling.** A focused check on the earlier 5,568-part build screened 172,112 stock pairs involving the 30 new pieces or the revised front electronics case. Of these, 130 needed detailed installed checks. None showed overlap. The closest reported gaps were about 0.144 mm from two carrier screws to the drive shelf. A separate set of 13 temporary gauges tested space for possible extensions. Five gauge contacts occurred during display motion. The gauges are absent from the exported car. They cannot establish hose or wiring clearance.

**Wheel rotation.** The [four rim studies](STRUCTURE.md#performance-brakes-and-wheel-clearance) found positive gaps between each right rim and the caliper group at both axles through one modeled turn. The rigid wheel assemblies cleared the modeled liners and arch trim on both sides. These checks hold the hub axis fixed and exclude steering and suspension travel.

**Exploded view.** The percentages below give **Assembly spacing** first and **Within assemblies** second. Start with the car closed unless a door angle is specified. These controls change the display only. STL exports keep the installed positions.

In the whole-car view, the [pack and lower shields](../viewer/underfloor.js) drop at different rates. The pack also moves up to 6 mm forward and recenters. In this view or with the underbody assembly isolated, each service screw, panel and keeper stays aligned over its bore through 8% on the second slider. The screw has dropped 20.96 mm relative to the shield by then. Lateral travel catches up at 16%. [These adjustments](../viewer/underfloor.test.mjs) depend on what is in view. They leave the installed geometry unchanged.

An earlier study of these offsets checked 1,436,028 pairs involving the 250 pack parts or 14 lower parts. It found no contact along those paths in the full GLB or component STLs. With the underbody isolated it also checked 663 pairs involving the six service pieces. This study used the full meshes. It excludes the other wheel setups and cannot establish tool access.

| Parts | What the checks found |
| --- | --- |
| Wheels and doors | The [wheel check](../tests/wheel_motion.cpp) found contact without shared volume at all 16 rim-to-disc seats. Tires cleared the selected door parts in 32 poses across four wheel setups. Shorter travel produced 10 deliberate intersections. |
| Fan | The [four tab screws](../tests/fan_seats.cpp) cleared their frame and shroud at 0% / 1%, 0% / 4% and 0% / 100%. With the second slider at zero they withdraw 27 mm relative to those mounts by 6% spacing, then turn away from the rail. The installed frame-to-core gap was about 0.698 mm. |
| Wheel speed sensors | Each [sensor, screw and plug](../tests/pickup_motion.cpp) follows the same seven stops at its corner. A separate [screw test](#wheel-speed-comparison) holds the sensor fixed. |
| Charge port | The [catch socket and latch plunger](../tests/charge_slide.cpp) drop below the release base together, then separate after 55% on the second slider. The test checks selected neighbors in both directions and flap angles of 0°, 1°, 25° and 98°. It also reproduces three crossings on the earlier straight paths. |
| Rear seat and cargo | The [rear trim test](../tests/rear_roll.cpp) detects contact between a back panel and the carpet edge near 26.5% on the second slider with the back folded 80°. It also detects a crossing near 1.25% on the first slider after 25% on the second. Rear door pocket liners can meet the cushions at door angles of 7° and 8°. |
| Rear stabilizer | At 0% / 1% both straps and all four screws cross the crossmember. At 0% / 100% the lower screws still cross it. At 1% / 0% all four screws cross it. Between endpoints the bar can cross the crossmember and both lower drop-link pins. |
| Lamps and door hardware | Both upper outer lamp screws meet trim about 15.52 mm into a simulated 25 mm straight pull. Window guides, handle retainers and lamp hardware can cross other parts in the exploded view. |
| Drive cooling | Nine parts follow a staged path. The existing electronics case can still cross the left fan connector, insert, lead, terminals B and C and front stabilizer. These six contacts also occurred before the case recesses changed. |
| Door locks | At 67° open, 28% glass travel and 0% / 100%, the [viewer](../viewer/geometry.js) shifts each front glass carriage bushing clear of its lock plug. Using the exported offsets alone can reproduce the crossing. A bushing can still cross the inclined window guide at other settings. The [lead check](../tests/door_loom.cpp) covers the leads separately. |
| Parking looms | The [rear takeoff](#parking-sensor-harnesses) can pass through the cargo closing panel near 0% / 90% and the rear reinforcement near 100% / 68%. Existing front loom parts can also intersect during display travel. |
| Front seats | The forward battery cover can pass through the inner lift pins as the parts spread. The [pin check](../tests/lift_stop.cpp) tests the local stops with aligned rails. |
| Front extensions and plate light | Checks with both sliders reproduced 16 earlier pin crossings and five plate crossings. |
| Drive shelf and tank | Revised paths cleared 18 trial cases. Nine sleeve pairs and four perimeter pin pairs still cross. |
| Rear liner flaps | The sliders reproduced 154 crossings, 77 per side. In a separate check on all four wheel setups, lowering the flaps alone by 15 mm cleared both rear tires. **At 24 mm both flaps intersected the tires.** |

The same rear trim test moves the pack cover upward, then down along its original assembly offset. That path reaches the center cushion support at about 68.6% spacing. The whole-car viewer adds the underfloor adjustment described above. This test exercises the original offsets in isolation.

Earlier focused studies also found interference along steering and overhead display paths and when both displacements were combined at a [rocker clip](STRUCTURE.md#separate-moldings-and-rocker-end-returns). A front door study recorded 442 cases of shared volume across four door and glass settings. Several poses can flag the same pair. Those cases involved 114 directed pairs. These studies overlap in scope. They give no whole-car collision total.

The wheel poses cover the front lower hinge leaf with the door shut at 100% / 98%, rear cladding at 13° and rear skin at 14° with 98% / 0%, and rear skin at 65° with 100% / 100%. Each check runs on both sides. These samples do not cover every combination of door angle and slider position.

### Seams and roof openings

Use the full, closed `vehicle.glb`. These optional checks run independently of the viewer.

```sh
.venv/bin/python tools/seams.py review-model/vehicle.glb
.venv/bin/python tools/seam_sections.py review-model/vehicle.glb
.venv/bin/python tools/seam_sections.py review-model/vehicle.glb --controls
.venv/bin/python tools/corner_motion.py --self-test
.venv/bin/python tools/corner_motion.py review-model
```

- The [seam gauge](../tools/SEAMS.md) measures the projected opening 1 mm back from each fitted shoulder. The signed step is A minus B along the outward normal. Positive means A sits farther out. On the earlier 5,572-part stock model, 244 of 296 default stations were measured, 24 diagnostic and 28 excluded. Every station retained its status and reason from the earlier 5,517-part model. Measured openings ranged from 2.178 to 6.563 mm. Signed steps ranged from −0.787 to +0.482 mm. The 24 measured liftback-to-quarter openings ranged from 5.64 to 5.82 mm. All liftback-to-lamp and liftback-to-bumper stations were excluded. Compare revisions at the same stations and retain missing values.
- The [section tool](../tools/SEAM_SECTIONS.md) revisits diagnostic and excluded stations. With `--controls` it includes all 296 stations. Compare the nearest loops with the full profiles and check the plane used. A hidden return can set the shortest section distance. A negative projection can occur between separated surfaces. The section leaves the original status intact.
- The [lamp motion check](../tools/CORNER_MOTION.md) compares track assignments and poses with the linkage equations. It reads no triangle distances. In a separate earlier mesh study, the hood came closest to the front lens about 0.17° after opening, at 0.735 mm. The liftback came closest to the fixed inboard lamp return when closed, at 0.637 mm. These distances describe different pairs and motions from the visible seams.

In that earlier check, the nearest loops and complete profiles gave the same minimum distance in all 296 sections. At 62 stations, a distant contour reversed the sign of the projected interval. For example, at the right rear door and quarter panel at Z 800 mm, the nearest loops projected 1.499 mm apart. The opening at the 1 mm setback was 2.856 mm. Use the fitted openings for seam comparisons. These checks establish no mounting alignment or physical fit.

- **Hood and door trim.** The [hood sections](../tests/hood_roll.cpp) check a gentler turn above the lamps, the fold at the front axle and the matching inner web. The [center post test](../tests/sash_return.cpp) checks projected trim edges and the gap in 3D. These estimates leave the exact stampings and vehicle clearances unknown.
- **Doors and front guard.** The [door rib check](../tests/blade_roots.cpp) found no breaks in 163,856 sections across 88 ribs. The [five forward tray keepers](../tests/tray_draws.cpp) each stopped against the support in both axial directions. Eight deliberate defects per seat tested the check.
- **Windshield.** The [seal](../src/glazing.cpp) gains a rib under the upper post on each side. The [opening check](../tests/screen_return.cpp) tests the glass, seal and folded edge. The [oblique test](../tests/screen_post.cpp) checks 16 lines through rubber and two through the roof fold per side, plus two grazing cuts. The [stream check](../viewer/stream-check.mjs) separately tests the reduced seal and leading panel.
- **Painted roof joint.** The [leading panel](../tests/paint_return.cpp) backed eight lines of sight and one steeper line on each side. The shortest steep path through the return was about 0.65 mm. This is distance along a ray. It does not specify sheet thickness. The side channels were about 4.59 mm from the panel.
- **Liftback.** The [deck check](../tests/liftback_gutter.cpp) follows the revised curve between the glass and rear fold at five positions across the lid. At X 4,400 mm the center surface rose about 0.96 mm. The gap to the fixed header measured between 4.45 and 4.60 mm with the lid shut. It exceeded 2.25 mm at 11 settings from 0° to 60°. Moving the header 2.6 mm rearward cleared both endpoints but hit the liftback at 22.5°.
- **Moving rear glass seal.** In the installed model, the bead clears the heated glass by more than 0.25 mm and the folded lid by more than 1.4 mm. The test also checks five early separation settings from 1% to 2%. At the forward end of the joint some lines of sight still reach the painted pressing.

The [stream check](../viewer/rear-seam-check.mjs) tests five roof rays and five rear glass rays per side. It distinguishes the header, rail and post, an open line of sight, and rays that meet the seal or the pressing first. The [preview](../viewer/preview.mjs) keeps more precise positions along the folds and bead. It also retains extra detail on selected plate hardware, heel clips and the display tray. For door post trim and gold belt webbing it checks the simplified shell and face normals. A simplified surface can still change which part appears first. Load full detail for edge inspection.

The earlier 5,572-part preview had 1,608 meshes, 1,164,641 triangles and an 8,934,175-byte compressed geometry block. The decoder restored 224 original vertex positions on the header and 4,915 on the moving bead. The [rear sight lines](../viewer/rear-seam-check.mjs) passed on that block. The [rear seat check](../tools/rear-seat-check.py) separately passed on the full GLB with 194 joint radii and 32 gauge trials.

A scan of that preview flagged 714 reduced meshes. The checks looked for repeated triangles, edges that failed to pair in opposite directions, zero area and face normals with a zero or negative dot product against the summed vertex normals. Treat the preview as a visual guide. Use full detail for measurements and the original files for printing.

On that preview’s reduced panoramic seal, none of the 2,704 faces opposed their summed vertex normals. The left windshield trim also had none. Four of 4,176 faces on the right trim still opposed their normals. An earlier check of the corresponding full meshes found none. The [seal test](../viewer/preview.test.mjs) checks orientation and edge pairing on synthetic shapes.

Earlier roof checks found that full-depth sections through the hidden windshield return could overlap in projection even where the outer surfaces passed. At the left roof rail the native and GLB gap measurements differed by 0.000525 mm, just outside a separate 0.0005 mm comparison limit. Both exceeded the model’s 4.2 mm gap target.

The [hood crown](../src/bonnet_form.cpp), [front corners](../src/front_sections.hpp), [windshield returns and panoramic seal](../src/glazing.cpp) are estimates. Other viewing angles can expose gaps. Small openings remain at the antenna cover tips. The door trim, lamp and windshield comparisons below describe earlier revisions.

## Parking sensor harnesses

Open **Parts → Wiring** and search `95`. [SJ 1001860P, PDF page 95](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=95), printed 94/146, shows the optional PAS_3_G3 layout. The 80 model links cover 12 sensor faces and 68 related parts. Each button selects one part. Use **Results** to return to the drawing.

| Search in Wiring | Links | What to look for |
| --- | ---: | --- |
| `Front_Bumper` | 36 | Follow the crossover to the takeoff and short bumper lead. |
| `94/512` | 5 | The bumper shell meets the socket on the left extension. The group also includes the holder, guide and body lead. The lead stops ahead of the beam foot. |
| `Rear_Bumper` | 23 | Follow the bridge to the takeoff and tail. **Rear parking harness tail cap** is the bumper plug. |
| `94/541` | 4 | Floor side only. The socket sits in a grommet. The branch ends just below its edge clip. See the [floor section](CABIN.md#cargo-floor-section). |
| `4/184` | 0 | The controller appears on the drawing. Both onward routes are unknown. |

The journal labels both runs toward the controller **Body**. The [inline connector list](https://sweden-parts.pl/schemat/obudowy-i-zaciski-94-1-94-799-p-033103703144-40900c8af89177013) identifies the rear floor junction. Both left-side locations and the [mounts](STRUCTURE.md#mounting-holes-and-fasteners) are estimates. The installed side, option, pin assignments and routes remain unknown.

**Sensor faces.** Each pair below lists left then right. The four lower front entries link directly to individual faces. The other eight carry **3D group only** and show one face as an example.

| Sensor position | Front | Rear |
| --- | --- | --- |
| Inner | `7/349`, `7/351` | `7/345`, `7/347` |
| Outer | `7/348`, `7/350` | `7/344`, `7/346` |
| Side | `7/352`, `7/353` | `7/354`, `7/355` |

**Part numbers.** At position 1 the [front harness](https://sweden-parts.pl/schemat/wiazka-przewodow-zderzak-przedni-p-033103703300-30900c8af8a3ebf06) has 11 alternatives and the [rear harness](https://sweden-parts.pl/schemat/wiazka-przewodow-zderzak-tylny-p-033103706200-20900c8af8a3ec277) has nine. These numbers describe complete looms. The [floor harness](https://sweden-parts.pl/schemat/wiazka-przewodow-sekcja-podlogowa-p-033103755700-10900c8af89f34ade) reference `32316013` is a possible C101 left-hand-drive match. The exact loom depends on the vehicle specification.

`31409362` and `31409361` for `94/512` appear only in **Diagrams**. `31344077` and `31344076` for `94/541` are possible entries in **Kits & units**. None is assigned to either connector half. The [candidate housing number 31682642](https://sweden-parts.pl/schemat/obudowy-i-zaciski-7-1-8-999-p-033103703144-20900c8af89176fd6) links only to the two [front side sensor plugs](https://sweden-parts.pl/schemat/wspomaganie-parkowania-przod-p-033103608000-10900c8af88f062ce) and six [rear sensor plugs](https://sweden-parts.pl/schemat/wspomaganie-parkowania-tyl-p-033103606600-10900c8af88f062cf). The four lower front plugs remain unidentified.

On the open-grille variant drawing, position 32 lists `31690333` (left) and `31690334` (right). In **Parts**, these possible retainers now point to the front side sensor sleeves. The cable saddles and sensor bodies have no individual number. Position 22 lists fog covers `31663680` and `31663681` for JT02. In **Diagrams** these positions give context only. Check the bumper version and finish.

In **Parts**, search `Rear side FB02 VP07 through chassis 25261` for `32327111`. Try `Rear side FB02 VP07 from chassis 25262` for `32271066`. The first title also mentions VP09. Read the full conditions for the rear side position. Both entries describe a sensor unit. The search recognizes listed option combinations and explicit breakpoints. It cannot resolve an arbitrary chassis or VIN.

**Explode.** Leave **Assembly spacing** at zero. As **Within assemblies** increases, the seven front pieces move together with the shells joined. At the rear, the takeoff follows the bridge. The tail and plug pull clear of the socket by 10%. The four floor parts rise together with the tie panel. [Parts can still intersect](#clearance-and-movement-limits). The paths omit cable flex and say nothing about removal.

Run `.venv/bin/python tools/parking-check.py review-model` on a generated set. It checks the four lower front sensor seats, six rear sensor stacks and 59 local gaps. Its rear checks stop at the tail cap. The [rear junction test](../tests/rear_parking_transition.cpp) checks the mating shells, grommet and clip separately. The [display test](../tests/pickup_motion.cpp) checks both junction paths. These tests establish no physical retention or sealing.

The four lower front sockets sit in bores through the inner carriers or the corner rings and fog bezels. `reports/parking-check.json` gives signed depths in millimeters along the outward axis. Run `.venv/bin/python tools/parking_test.py review-model` to challenge the corner check with shifted and tilted parts.

## Door trim and lamp revision

At this earlier revision the [panel joints](PANEL-JOINTS.md) preserved all 5,380 stock component IDs and the existing motion tracks. That GLB had 23,545,030 triangles and SHA-256 `06e5be640b73a67ea288a9ea0cbb69c50b071bbcf443bddff6761b5e5db164a1`. Compared with the windshield revision, 25 parts changed shape and six more changed only in baked shading.

- All seven GLBs passed validation without errors or warnings. The offline viewer reproduced all 6,112 component STLs byte for byte across the cabin, exterior and four wheel sets.
- The installed stock check considered 14,469,510 pairs and performed 37,313 solid intersection tests. It found no intersections. The three alternative wheel checks also reported none.
- Section checks cover both sides of the car. Additional motion samples checked the changed parts against the doors, hood, liftback and charge flap. Sampling cannot establish continuous clearance or real-world tolerances.
- The web preview uses 1,553 reduced meshes. The door decals retain their original triangle counts. A separate test checks that both hinge posts back the front trim gaps. The preview is for display only.

The README image is a studio render of that revision in Midnight. The online viewer starts in Magnesium. Versioned release files remain unchanged.

## Windshield trim revision

The earlier [windshield update](PILLARS.md) preserved all 5,380 stock component IDs. That GLB had 23,521,526 triangles and SHA-256 `970aaffc12c962723299202e1b473fa0963832e43017f3386163e0016fbefc20`. The validator reported zero errors and warnings for the vehicle, exterior, cabin and all four wheel layers. See `reports/pillar-check.json` in a newly verified build for section and door clearance checks.

Newly generated GLB and 3MF files carry a short [model-use notice](MODEL-USE.txt) and project URL. Import or re-export tools can discard metadata. The original release files below remain unchanged.

## Assembly diagrams

The [diagram index](../config/assemblies.json) records 4,139 printed numbers across 237 [Sweden Parts MY24 E400V36 drawings](https://sweden-parts.pl/schematy/polestar-2/?rok=2024&silnik=E400V36). The source has 5,280 rows. Collapsing 15 repeated rows leaves 5,265 distinct combinations of drawing, position and number across 2,879 positions. It does not track quantities or decide between alternatives. The source diagrams open on the vendor site. Search, positions, notes and 3D links also work offline.

A drawing can offer a direct part link, a shortcut to a nearby area or a [related assembly view](#related-assembly-views).

- A direct link requires the cited drawing and printed code or alias. If a reference has several eligible positions, even across drawings, the index requires a reviewed list of model IDs for each position and number. Location sheets also require explicit targets. An empty list withholds a match. Unlocated drawings have no direct links. A drawing for another configuration can repeat a documented part under the conditions below. The viewer retains the confidence of the individual reference. Neither a match nor a count establishes vehicle fit.
- An area shortcut can show a nearby part or a different configuration. On stock wheels, 951 shortcuts point to 696 distinct parts. They assign no number. Ten drawings have no reliable 3D location. Where a circuit is relevant, PDF links use the page numbers in the wiring index.

The right front tow-eye cap 39795011 is the only direct link from a different configuration. [Front bumper cover, position 2](https://sweden-parts.pl/schemat/zderzak-przedni-p-033108601300-20900c8af8a588396) and [Front grille and bumper fittings, position 12](https://sweden-parts.pl/schemat/zderzak-przedni-elementy-nadwozia-p-033108601400-20900c8af8a48754d) identify the same paintable cover. The open grille differs from the closed SmartZone. Other fittings on that drawing remain context only. Verify the finish and vehicle equipment separately.

The table counts direct links in the source index. The viewer hides shortcuts to wheels absent from the selected setup.

| Wheel setup | Distinct numbers | Components | Drawing and number pairs | Links across pairs | Drawing, position and number combinations | Buttons |
|---|---:|---:|---:|---:|---:|---:|
| `factory20` | 610 | 1,120 | 652 | 1,248 | 672 | 1,260 |
| `square20`, `study19` or `study21` (each) | 604 | 1,084 | 646 | 1,212 | 666 | 1,224 |

Each link counts an ID once per drawing and number. Buttons count each position separately. Repeated rows at the same position share a search result. Of 1,136 individually referenced stock parts, 16 lack a direct drawing link. At [position 17 on each power seat base](CABIN.md#how-the-rails-were-reconstructed), `32260827` links only to the tray on that side.

In `assemblies.json`, `targets[position][number]` lists the approved stock IDs for the US left-hand-drive Performance model. Use `[]` to withhold a direct match at an eligible position. A repeated claim, location reference or exact documented number on a variant drawing needs an explicit list. Keep alternative markets, unverified assembly children and unsupported uses outside the list.

To repeat the same ID and number, also list each approved position string in `shared[number]` on its drawing. Examples include a shared brake detail and both halves of a whole emblem. Each participating position needs its own nonempty target list and the same reference must cite each drawing. A variant also requires the exact documented number and a matching approval on an assembly drawing. A citation alone cannot expand that list. Validation checks these constraints. Reviewing the drawing is still necessary to identify the right component.

Use `links(table, value, position)` for buttons. Omitting the position returns their union. Reverse entries retain `hit` for numbers and `positionHits` for precise highlights, including after showing all positions.

The possible 30622725 carrier reference covers only the window regulator drawing. Position 5 has 13 modeled bolts per front door and position 13 has 12 per rear door. These are model counts. The head style and lengths differ. The specification and strength grade need verification. The inserts, drive screws, guide screws, battery and charging cable hardware stay separate.

Run `node viewer/assembly-check.mjs http://127.0.0.1:8000/ review-model` against the matching streamed build, or pass the file URL of its standalone document instead of the HTTP URL. The browser check covers desktop and phone, a left glass run and its return path, the shared tow-eye cap in both directions, a shared fastener, a complete bumper harness, an unavailable location, option groups, copying and reuse of loaded geometry. The checker blocks requests to external hosts.

Use `node viewer/assembly-selection-check.mjs http://127.0.0.1:8000/` to check the selected number, its confidence and the return to the same position. The check switches wheel setups in both directions. It verifies that **Copy** keeps the selected sill screw reference and that an unavailable rim clears the old choice. Use a file URL for offline checks. Only the stream simulates request failures.

At widths of 1,440, 390 and 320 pixels, the stream test returns HTTP 503 for two geometry requests per width. First it restores the drawing row, focus and scroll after a failed part selection. Pressing Enter retries the same geometry block. Then it interrupts a switch to `square20`. The wheel choice must return to `factory20`. **Copy** must still yield `32294899`. The copy confirmation and retry message must remain separate and clear of the camera controls. At 320 × 568, the retry message must remain visible after the confirmation disappears.

The [ordinary list check](../viewer/parts-selection-check.mjs) also simulates a failed geometry request on the local stream. A retry should restore focus and scroll if the row and list are still current. A later selection or scroll takes precedence.

### Related assembly views

Search **Parts** or **Diagrams** for a complete unit. Choose **Show assembly in 3D** where offered. **Related model only** groups existing parts under a candidate unit number. It gives each member its own ID and preserves its reference status. Count these views separately from direct drawing links.

The [unit list](../viewer/unit-views.js) covers 33 units, 37 candidate numbers and 311 distinct parts. The 40 combinations of drawing, position and number open 35 distinct views. **Parts** adds two combined views, one for the window switches and one for the bearings. The 12 new cabin numbers open 11 groups covering 173 existing pieces.

| Search | Visible pieces | Limit |
| --- | --- | --- |
| `32334084` | [Door switches, positions 2 and 4](https://sweden-parts.pl/schemat/przelacznik-drzwi-p-033103606200-20900c8af8a4e2a0e) show three pieces on the right front door or six across the rear doors. **Parts** shows all nine. | Passenger side on this left-hand-drive model. The driver bank, switch bodies and connectors are excluded. |
| `32451697` | On the same drawing, position 11 shows the two liftback keys and bezel. | Paired close and lock option only. Check whether the bezel is supplied. |
| `31688645` or `31688646` | [Air outlets, positions 16 and 17](https://sweden-parts.pl/schemat/rozprowadzanie-powietrza-p-033108752000-10900c8af89f2aa28) show seven pieces each, left and right respectively. | Gloss black candidates. Ducts and screws are excluded. Check finish and controls. |
| `31688415` | [Hood stays, position 5](https://sweden-parts.pl/schemat/maska-silnika-z-elementami-montazowymi-p-033108201000-10900c8af88fd8462) shows five pieces per side, ten together. | The drawing lists two stays. Pack quantity and end fittings remain unconfirmed. |
| `32350222` | [Console switches, position 1](https://sweden-parts.pl/schemat/modul-przelacznikow-srodkowej-konsoli-ccsm-p-033108701100-10900c8af88f062d1) shows 14 pieces including the knob, keys, housing and socket shell. | C101 left-hand drive only. The view excludes C102 and the other listed number `32350223`. Electronics, loom plug, socket key and fasteners are outside the group. |
| `31686548` | Radiator core and frame | The modeled core uses a different reference. Drain and hoses are absent. |
| `31686296` | Two upper motor mount stacks, eight pieces | The drawing lists screws separately. Supplied contents are unknown. |
| `32264188` | Accelerator face, tread and arm | The sensor housing and mounting screw are absent. |
| `31686169` | Shroud, two rotors, two motors and two controller covers | The listing covers the pair of fans. |
| `31690370` or `31689669` | Left liftback drive, five pieces | See the [chassis split](STRUCTURE.md#liftback-drives). |
| `31690371` or `31689670` | Right liftback drive, five pieces | Neither drive view includes mounting pins or wiring. |
| `32266081` | [Steering wheel switches, position 1](https://sweden-parts.pl/schemat/przelacznik-kierownica-p-033103604410-10900c8af88ea7669) shows the right base, bed, seven keys and seven legends. | The left controls, bezel and electronics are separate. |
| `36003706`, `36003707`, `36003828`, `36003829` | [AWD halfshafts](https://sweden-parts.pl/schemat/polosie-napedowe-p-033104606150-30900c8af8a68799a) at positions 10, 7, 4 and 1 show front left, front right, rear left and rear right respectively. Each view has one shaft, two boots and the outer joint shank. | The lengths are mirrored estimates. The front shafts stop short of the drive. |
| `32333546` or `32333547` | [Front suspension, position 1](https://sweden-parts.pl/schemat/zawieszenie-przedniego-kola-p-033106101100-20900c8af8a4a6f14) shows the left or right arm with its joint carrier, gaiter and stem. | Bushings and fasteners are separate. |
| `32283990` | Front suspension position 2 shows six pieces across both leading pivots. | The vertical pivots are excluded. |
| `32268170` | [AWD rear suspension, position 8](https://sweden-parts.pl/schemat/zawieszenie-tylne-awd-p-033106501100-20900c8af8a4a5519) shows both inner lower bushings and sleeves. | The listing gives 36.3 mm. The model uses 36.2 mm. |
| `32370046` or `32451846` | Front position 5 or AWD rear position 3 shows four hub and bearing pieces per axle. **Parts** shows all eight. | Factory 19 and XA0F only. The front also requires AG02. There is no link from the rear-wheel-drive drawing. |
| `31469033`, `31456674` | Rear console outlet, 26 pieces, or rear seat heater panel, 11 pieces. | Check the outlet finish and NN02 heater option. The duct and wiring are separate. |
| `32335832` or `32324874` | Both show the same 13 selector parts. | Factory 19 through chassis 241237 or from 241238 respectively. The shape follows the earlier design. |
| `36012873` | Center display, 16 pieces. | Exchange unit. Confirm hardware revision. Carrier and cables excluded. |
| `32266082` | Left steering wheel controls, 16 pieces. | Check the button layout. Electronics excluded. |
| `32325176`, `32264200` | Steering column, 40 pieces, or brake pedal and arm. | RR01 column only. Check steering hand. The pedal sensor is absent. |
| `32319766`, `32256749` | Driver window and mirror controls, 23 pieces, or passenger lock keys, six pieces. | L302 driver panel. The lock view is on the right in this model. |
| `32131225` or `32131226` | Left or right [front gold belt](CABIN.md#front-belt-construction), ten pieces per side. | EL01 with ET02 and EM02. Buckle, height adjuster and mounts excluded. |

For the hub kit, the [catalog](../config/part-numbers.json) lists `32370046` through chassis 413598, replaced by `32451846`, also listed from 413599. Changing the model wheels does not select a chassis or revision. The [drawing index](../config/assemblies.json) keeps the two choices separate. Related views establish no equipment, supplied quantity or interchange.

**Compare a drawing with a circuit.** For `32334084` each door has a cap, foot and inlay. [Wiring](../config/wiring.json) selects the cap alone. Try `3/20` on PDF page 114 at the front right, `3/85` on page 113 at the rear left and `3/86` on page 114 at the rear right. The driver bank is `4/195` on page 113. For the liftback, `3/347` on pages 116 and 137 links the two keys. The bezel appears only in the related group of three. A diagram’s PDF link can give context without identifying an electrical device.

**Check framing on a phone.** In **Diagrams**, search `31686169` and choose **Show assembly in 3D**. Resize from 390 × 844 to 320 × 568. Focus the canvas and press **F** to fit the seven pieces. Close the drawer, tap the upper tilt button and fit again. Reopen **Parts** and repeat. The group should stay isolated and clear of the status and camera controls. Manual zoom can crop the view until you fit it again.

The [framing check](../viewer/unit-framing-check.mjs) exercises the 35 drawing views and both combined views. It checks the visible count, rendered bounds and seven control centers after resizing and fitting. It also compares exact IDs for the added groups and tests tilt on the fan group. See [Viewer checks](#viewer-checks) for both commands.

To inspect the whole model again, choose **Related model ×**. Check the individual part and drawing position before copying a number.

## Wiring lookup

The [drawing list](../config/wiring.json) links by PDF page and preserves printed sheet numbers for search. [SJ 1001860P, p. 1](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=1) is an interim US and Canadian MY24 reference from structure week 202317. It spans several configurations and can contain errors or omissions. Use the [US manual references](../config/fuses.json) for ratings. The two [fuse distribution drawings](../config/fuse-links.json) are counted separately.

The 60 system drawings contain 253 device rows with 165 distinct keys. The 46 individual rows each link to one part. The 145 group rows provide 319 links. The remaining 62 rows have no 3D link. The 365 links reach 286 distinct IDs. Of these, 36 have an individual link and 250 appear only in groups. See [page 95](#parking-sensor-harnesses) for both parking looms.

Run `node --test --test-concurrency=1 viewer/*.test.mjs` and `node viewer/wiring-check.mjs http://127.0.0.1:8000/ review-model` against a local build. For the standalone viewer, replace the URL with the file URL of `Open model.html`. The browser checks compare the PDF links with the drawing index without opening remote files. They test search, selection and return navigation. They do not validate installed wiring, pinouts or repair procedures.

**Returning after a wheel change.** Search `centre-console-loom`. Pages 38 and 105 both list the rear switch tail under `4/170`. Select it on page 105 and change wheels. **Parts → Results** should restore focus to that same row on page 105. Repeat in the stream and the standalone file.

### Rear lamp leads

In **Wiring**, use the V331 groups in [the SJ index](../config/wiring.json). PDF page 38 is printed 38/146. PDF page 129 is printed 128/146. The four new pieces add six group links. The page 129 links exclude the V317 lid lamps and rear fog alternatives.

| Left / right | PDF page | What moves |
| --- | --- | --- |
| `10/314` / `10/315` | 38 and 129 | Each [lead jacket](../src/body_lamp_lead.hpp) stays with its outer lamp in **Rear lamp L** or **Rear lamp R**. |
| `10/415` / `10/417` | 129 only | The [upper leads](../src/lid_lamp_lead.hpp) move with **Liftback**. Each stops under its lamp, short of the lower bar (`10/416`). |

Twin bands mark each cut end. **Both ends of all four leads are unassigned.** The shapes are estimates. There is no modeled connection across the hinge. The leads have no pin assignments or fuse links. Wiring continuity remains unverified. The plate light group `10/3` covers the cassette and lens only.

The [seat test](../tests/lamp_seats.cpp) checks both shoulders of each fixed jacket at 56 angles, with about 0.23 mm to each outlet face. The sweep across both **Explode** sliders left more than 2 mm to the quarter panel support.

At nine points on each upper collar the gap to the lamp was between 0.20 and 0.35 mm. The gap to the lid skin exceeded 0.30 mm. A separate sweep cleared the skin through 60° of opening.

Across 18 installed pairs, the smallest gap between a lead and a neighboring part was about 0.230 mm. These checks establish no fastening, sealing or cable flex.

### Wheel speed and door locks

[SJ 1001860P, PDF page 67](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=67), printed 63/146, identifies the [wheel speed sensors](STRUCTURE.md#wheel-speed-sensors). The front pair is `7/31` left and `7/32` right. The rear pair is `7/56` left and `7/57` right. Each link selects one sensor. Neither the screw nor the local plug and lead section has a device link. Two bands mark the cut. No encoder or onward harness is modeled. The shared BEV/V317 drawing gives no mounting coordinates. Applicability to V331, the rear variant and pin assignments remain unverified.

Each lock motor entry shows the case, socket and plug as a group. See [108](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=108) for right front `6/55`, [109](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=109) for right rear `6/56` and [110](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=110) (printed 107/146) for left front `6/36` and left rear `6/57`. On pages 108 and [136](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=136), `3/82` shows the two right front switch keys. Page 136 covers illumination. These links identify no individual motor or LED. Double locking, child locks, routing and pin assignments depend on equipment or remain unknown.

Each [door lock lead](STRUCTURE.md#striker-latch-and-release) meets a short jacket at the carrier opening. Three saddles support each jacket. These parts move with the door and have no device links. The jacket ends before the hinge. No body connection or pin assignment is modeled.

### Rear door lights

Search **Wiring** for `10/243` on [PDF page 135](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=135), printed 134/146, or `10/244` on [PDF page 136](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=136), printed 135/146. The links select the left and right rear opener lights respectively. The rear pocket lights on those drawings use `10/311` and `10/312`.

The [interior lighting drawing](https://sweden-parts.pl/schemat/oswietlenie-wewnetrzne-p-033103504100-20900c8af8a449d06) lists possible PD03 lamp bodies `32289275` at item 7 and `32289276` at item 8. The model links only the rear openers. Item 10, `32289274`, points to four existing pocket lenses as locations for possible lamp bodies. Individual lens numbers remain unknown. The V331 ILLMID wiring examples do not establish PD03 equivalence, fitted equipment, connector type or pin assignments.

### Center tunnel harness

The stock assembly includes 12 fixed loom meshes at full scale in millimeters. Three plugs enter the modeled front sockets. Two blank ends stop before the rear equipment. One sleeve and three clips illustrate the route inside the console. The lead shapes stay fixed as the seats and console controls move. The v2.0.0 downloads omit these meshes. Use the component meshes for this comparison.

[Sweden Parts GR-474462](https://sweden-parts.pl/schemat/wiazka-przewodow-tunel-p-033103705300-20900c8af8a3ec271) lists four complete harnesses at position 1. The K902, NN and PD codes and chassis ranges leave the choice open. No individual piece inherits a harness number. The sleeve and three clips have assembly links only. View all 12 pieces in **Cabin → Charging mat → Wiring**.

Position 1 lists `32389127`, `32389128`, `32389129` and `32389130`. The individual part numbers for all 12 pieces remain unknown. Eight pieces have 17 group links across the drawings.

For the US MY24 left-hand-drive dual motor model, **Wiring** links each estimated branch to the following V331 or BEV group in SJ 1001860P. The numbers are PDF pages.

| Console group | Device | Pages | Model limit |
| --- | --- | --- | --- |
| Wireless charger | 4/312 | [117](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=117), 38 | Optional INCHARGE. The plug and lead illustrate the charger header. Front USB is separate. |
| Center switches | 4/222 | [101](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=101), 94, 137 | The plug and lead illustrate one switch group. The 4/222.1 variant is excluded. |
| Selector | 4/197 | [90](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=90), 39 | Page 38 repeats this ID on a different powertrain. It supplies no selector link here. |
| Rear USB | 17/60.2 | [117](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=117) | The tail stops short of the case. The visible USB outlets face the user. |
| Rear heat switches | 4/170 | [105](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=105), 38 | Optional RSHEAT. The tail stops short of the panel. The controller and pads have no model links. |

Neither rear group has a modeled harness socket. The instrument panel connection 94/406 and body connection 94/411 remain drawing references with no known location. A shared sleeve does not establish a shared circuit. Routing, clip placement, connector fit, pin assignments, wire colors and installed equipment remain unverified.

| Model interface | Measured on the exported geometry |
| --- | --- |
| Front charger, switch bank and selector | The plugs enter their sockets by 4.53, 4.95 and 1.58 mm respectively. Nearest plug-to-socket gaps round to 0.36, 0.44 and 0.43 mm. |
| Rear USB case and heater switch panel | Both tails are capped. They stop 5.00 and 7.50 mm short along their axes. The closest gaps to the housings are 5.00 and 4.99 mm. |

The [loom check](../tools/console-loom-check.py) covers 210 nearby pairs, 12 STLs, eight lead seats, three supports and 15 local sweeps. The figures above describe the fixed loom and nearby housings only.

An earlier motion study compared the 12 fixed loom pieces with the 1,675 moving parts in that build. Across 20,100 distinct pairs, it found no overlap or minor contact in 1,746,396 samples away from rest. This result excludes later additions and leaves contact between samples unresolved.

Run `.venv/bin/python tools/console-loom-check.py review-model` on a generated set. The check measures the three plug seats, lead ends, clip gaps and rear setbacks. It compares the exported STLs with the GLB and checks the space swept by nearby controls and seats. It also tests deliberate offsets that should cause interference. See `reports/console-loom-check.json` for the model gaps. The test excludes flex, clip retention, lifting a still-connected charger and the [unmodeled alarm sensor](CABIN.md).

Use `node viewer/loom-check.mjs http://127.0.0.1:8000/` or give it the standalone file URL. It checks touch selection after resizing and verifies that raising the armrest leaves the sleeve in place.

## Part number lookup

The [MY24 E400V36 catalog](https://sweden-parts.pl/schematy/polestar-2/?rok=2024&silnik=E400V36) is an index of possible applications. Equipment, market and production changes matter even within this selection. Each result links to its own evidence. A drawing that identifies a complete unit does not prove the number of a smaller piece.

The [source catalog](../config/part-numbers.json) has 560 component groups, 58 kits and 2,167 separate entries. The 3,021 reference records contain 3,005 distinct normalized codes. Three aliases supply alternate spellings. On factory wheels, **Part numbers** combines 1,136 referenced parts and 2,225 other entries for 3,361 results.

Each alternative wheel set has 1,100 referenced parts and 3,325 unfiltered **Part numbers** results. The [CSV generator](../viewer/part-numbers.js) reproduced all four reference exports in layer order. The two documented stock references are windshield `31688222` and right front tow-eye cap `39795011`. Even a documented number leaves physical fit unverified.

Count each `component_id` once for coverage. On stock wheels, 111 IDs have multiple references. The viewer CSV gives each reference its own row and keeps a row for each unidentified ID. Its 5,782 component rows, 66 kit rows (47 service and 19 optional) and 2,279 separate rows total 8,127 excluding the header. The native `parts/parts.csv` groups numbers by component in 5,634 rows. Every fit flag remains `false`.

All 35 additions have unnumbered rows. The [front side sensor references](#parking-sensor-harnesses) moved from the saddles to the sleeves. The [assembly views](#related-assembly-views) add no references to individual pieces.

The [tank alternatives](STRUCTURE.md#coolant-tank-and-pumps) give one ID two candidate references. A shared 50 W pump brace has two applications.

| Wheel setup | IDs | Documented | Candidate | Possible | Unidentified | Viewer CSV data rows |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `factory20` | 5,634 | 2 | 381 | 753 | 4,498 | 8,127 |
| `square20`, `study19` or `study21` (each) | 5,630 | 2 | 345 | 753 | 4,530 | 8,111 |

Each alternate removes four acoustic strips and substitutes four study rims. Another 32 IDs stay in the model and lose their factory references. Compare the selected wheel setup as well as the ID before reusing a number.

`viewer/stream-check.mjs` compares the records and confidence level against every exported factory component and checks aliases and wheel choices. By default, each part takes the strongest applicable OE or manufacturer status. An exact OE or manufacturer search uses the selected number’s status for the badge and filter. Both sill screws show as possible for `30622925` and candidate for `31308581`. The viewer CSV keeps the part status in `oe_manufacturer_status` and each number’s status in `reference_status`. Compare the model CSV with the same build of the viewer. The release files on v2.0.0 retain the earlier catalog.

### Wheel speed comparison

Run `build/p2_wheel_speed before/vehicle.glb config/wheels.json wheel-check` separately from CTest. Supply a matching earlier stock GLB with four uprights and no wheel speed sensors or screws. Use an empty output directory. This [earlier comparison](../tests/wheel_speed.cpp) covers four revised uprights, four sensors and four screws in GLB and STL. Its two-piece travel study excludes the four plug and lead sections. A nominal M5 gauge cleared all four sensor seats by about 0.174 mm at the upright. A 0.25 mm lateral shift caused interference. Nominal gauges still hit the adjacent front pinch and rear blade mounts on both versions.

On the preceding stock STLs, a separate check sampled 96 angles at three depths in each upright and sensor eye. The smallest radial gap was about 0.246 mm around the modeled shank and 0.174 mm around a nominal 5 mm gauge. A 0.25 mm lateral shift of the gauge produced interference at all three upright depths at each corner.

In the current [guide test](../tests/pickup_guide.cpp) the screw clears 12.4 mm of straight travel with the sensor fixed. Its head reaches the bridge at about 12.81 mm on all four corners. A 16 mm pull produces interference. The offset path clears the local sensor, upright and plug. **Explode** moves each sensor, screw and plug together. These checks leave tool access, lead flex and complete removal unresolved.

## v2.0.0 stock assembly

The stock GLB has 5,380 separate meshes and 23,452,108 triangles. Its SHA-256 digest is `ab5713b8bb25804f03aed2833384660015b87efc712db42a96cae1695e430acf`. The [reference pack](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-reference.zip) includes the following records.

| Record | Scope |
| --- | --- |
| `reports/glb-check.json` | The stock GLB, exterior, cabin and four wheel layers each passed the glTF validator with zero errors and warnings. |
| `reports/footwell-check.json` | Fourteen control and legend pairs, 2,034 under-dash probes, four pin locations, 384 radial traces and 336 comparisons to the carpet and pins STEP subset. |
| `reports/dimensions.json` | Dimensions in the generated configuration, including the selected wheel and trim. |
| `reports/parts.json` | Component identities and assembly assignments. |
| `reports/cargo-check.json` | Digital gauges for the cargo model. |

The STEP archive contains selected assemblies. No complete native CAD release, physical print, vehicle fit test, or factory inspection is claimed. The surface samples and accessory checks illustrate the workflow with synthetic data. See [measurement](MEASUREMENT.md) for the registration method.

## Repeating checks

Build the model as described in the [README](../README.md). To run the mesh checks on a generated review directory, use the Python environment and viewer dependencies from that guide.

```sh
node viewer/glb-check.mjs review-model
node viewer/roundtrip.mjs review-model
.venv/bin/python tools/footwell-check.py review-model
.venv/bin/python tools/parts-check.py review-model
.venv/bin/python tools/coupon-check.py review-model --app build/p2
```

With STEP, faceted export and Python enabled, list the configured tests with `ctest --test-dir build -N`. Run them with `ctest --test-dir build -j1 --output-on-failure`. The [lift pin](../tests/lift_stop.cpp) and [rear parking junction](../tests/rear_parking_transition.cpp) have separate checks.

**Native results.** All 54 tests passed with STEP, faceted export and Python enabled. That includes 52 default tests and the two [optional motion checks](#checks-on-generated-motion). The run produced 91 STEP files, 82 under `cad/`. These results cover the model and test examples. Viewer checks are separate.

The [wheel speed comparison](#wheel-speed-comparison) runs outside CTest and needs an earlier model. To repeat the [drive output check](../tests/drive_outputs.cpp) with GLB and STL readback, run `build/p2_drive_outputs drive-check` with a new destination. The default test checks the native shapes only.

Keep rebuilt files separate from downloads. Run checks that write reports on a working copy. Regenerated CAD headers and compressed files may carry different timestamps. Use the release checksums for downloads.

### Checks on generated motion

Generate `review-model` from the same source and wheel configuration as the build. Both executables build by default. Neither test registers until you supply its own cache entry. The [reference test](../tests/tests.cpp) builds assemblies in memory and does not provide these GLBs.

```sh
model="$PWD/review-model"
cmake -S . -B build \
  -DP2_WHEEL_MOTION_MODEL:PATH="$model" \
  -DP2_PICKUP_MOTION_GLB:FILEPATH="$model/vehicle.glb"
cmake --build build -j1 --target p2_wheel_motion p2_pickup_motion
ctest --test-dir build -N -R '^(wheel_motion|pickup_motion)_contract$'
ctest --test-dir build -j1 --output-on-failure --no-tests=error \
  -R '^(wheel_motion|pickup_motion)_contract$'
```

Confirm that the list contains **both** tests. An empty selection fails with `--no-tests=error`, but one entry can still run alone. To remove both registrations, reconfigure with `cmake -S . -B build -DP2_WHEEL_MOTION_MODEL:PATH= -DP2_PICKUP_MOTION_GLB:FILEPATH=`.

To run the two checks without changing the CTest plan, use the same files and wheel definitions.

```sh
build/p2_wheel_motion "$PWD/review-model" "$PWD/config/wheels.json"
build/p2_pickup_motion "$PWD/review-model/vehicle.glb"
```

- The wheel test needs `vehicle.glb` and the `factory20`, `square20`, `study19` and `study21` GLBs under `layers/`. It recomputes wheel offsets from the part assignments. It does not compare the exported offsets with the ones it computes.
- The [pickup test](../tests/pickup_motion.cpp) checks 58 staged display paths with 340 stops. Four keepers, two shelf posts, two lower seats, the tank, its cap and two ear screws add 12 paths. The other 46 cover the wheel speed sensors and their hardware, fan screws, charge port, drive pump, rear plate sockets, rear door carriers and parking looms. The eight front door carrier pieces use linear offsets.

The [viewer](../viewer/spread-path.js) adds `spread_path_mm` corrections to linear `explode_mm` and `stack_mm` offsets in vehicle millimeters. The [underfloor adjustment](../viewer/underfloor.js) and [front door bushing movement](../viewer/geometry.js) are separate. The test checks the rear wheel speed plug against the rim at 0% / 10%. It cannot establish clearance at every combination.

### Viewer checks

Run `node --test --test-concurrency=1 viewer/*.test.mjs` for unit tests. These tests exercise logic and data. Browser checks need Chrome and the matching generated model. Start the [local stream](../README.md#serve-a-local-copy) for the first set of commands. Use a second terminal at the project root.

```sh
url=http://127.0.0.1:8000/
node viewer/parts-selection-check.mjs "$url"
node viewer/assembly-selection-check.mjs "$url" output/playwright/assembly-stream
node viewer/unit-framing-check.mjs "$url"
node viewer/explode-pick-check.mjs "$url"
node viewer/touch-pick-check.mjs "$url"
node viewer/wheel-selection-check.mjs "$url"
node viewer/loom-check.mjs "$url"
node viewer/assembly-check.mjs "$url" review-model
node viewer/wiring-check.mjs "$url" review-model
```

For the standalone file, use the following commands. The ordinary list failure test needs the local stream. The Diagrams check simulates a failed request only over HTTP.

```sh
offline="$(node -p 'require("node:url").pathToFileURL("review-model/Open model.html").href')"
node viewer/assembly-selection-check.mjs "$offline" output/playwright/assembly-offline
node viewer/unit-framing-check.mjs "$offline"
node viewer/explode-pick-check.mjs "$offline"
node viewer/touch-pick-check.mjs "$offline"
node viewer/wheel-selection-check.mjs "$offline"
node viewer/loom-check.mjs "$offline"
node viewer/assembly-check.mjs "$offline" review-model
node viewer/wiring-check.mjs "$offline" review-model
```

**Earlier browser results.** The Chromium checks below used the 5,572-part model and its viewer. In the stream and offline file, both service screws appeared with the correct seats at 1,440 × 900, 390 × 844, 320 × 568 and 568 × 320. The two sill screw references below kept their grade and copied number through all 12 changes between wheel setups. The tests used emulated touch and a simulated clipboard. At 568 × 320 the last letter of **Candidate** can wrap during a retry.

In the combined `32334084` view at 320 × 568, each switch occupied just three or four pixels across. Open the drawing in **Diagrams**, scroll to the area shortcuts and choose a rocker by name. Use **Part only** for a close look. An area shortcut assigns no part number.

For the standalone controls run, use `node viewer/controls-check.mjs review-model` on a writable copy. The earlier `reports/controls-check.json` recorded 14 downloads each at 390 × 844 and 1,480 × 864. The six opening drawings, four cargo drawings, selector drawing, two phone sections and large phone test block each appeared once. A separate stream check matched the same 14 filenames.

Check these paths in both local viewers with desktop and phone input. Keep the hosted site and release downloads separate.

- **Selection.** Search `30622925` in **Diagrams**. Choose `cargo-sill-catch-screw-l` at position 5. Switch to `square20` and back. The badge should stay **Possible match** and **Copy** should keep `30622925`. Repeat with `31308581` and expect **Candidate / variant**. Check [Wiring returns](#wiring-lookup) separately.
- **Underbody.** In the installed preview select `underbody-service-flap-screw-l`. The left panel and rear axle shield should use original geometry with that screw. Repeat on the right. Check the service parts at 0% / 8% and 0% / 16%, then choose **Reassemble**. Verify the downloaded STL still matches the installed file.
- **Unit views.** Open `32334084` in **Diagrams** at positions 2 and 4 and then in **Parts**. Expect three, six and nine pieces. Check both sides in the last two views. Repeat with `32451846` at front position 5, AWD rear position 3 and in **Parts**. Expect four, four and eight pieces. Use **Related model ×** to leave the group.
- **Charging mat.** Open [Under tray](CABIN.md#charging-tray-controls-and-phone-placement) and check for nine charger parts and seven socket parts. Choose **Charger only** to hide the socket group. The **Wiring** view has its own 12 pieces.
- **Touch.** At 320 × 568, swipe vertically across an **Explode** slider to scroll. Drag sideways to move the slider. Set both sliders to 100% and tap the front wheel center cap. Check the fit warning in the wheel panel when the footer is hidden.
- **Framing.** Isolate `front-wheels-front-valve-core-l` with **Part only**. Cycle all four wheel setups at widths of 320, 390 and 1,440 pixels. Check that the same core stays selected, keeps its viewing angle and clears the overlaid controls before pressing F. Change drawers and resize. After manual zooming, use **Fit part** to recover the view.

### Slicing

For a separate slicing simulation, set `PRUSA_SLICER` to the PrusaSlicer executable and run `sh tools/slice-check.sh "$PRUSA_SLICER" review-model/print/factory20-1to24.3mf`. Use the single display solid. The script checks for one part and generated layers. It sends no job to a printer.
