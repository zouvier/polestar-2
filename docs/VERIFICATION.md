# V2 verification record

These checks cover a local build of this source unless a section names an earlier revision. The [online viewer](https://zouvier.github.io/polestar-2/) can run a different revision. The [v2.0.0 downloads](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0) have their own [verification record](#v200-stock-assembly). Physical fit remains unverified.

## Stock assembly and display print

The stock `vehicle.glb` generated from this source has **5,517 parts in 125 assemblies** and **24,332,698 triangles**. The exterior contributes 3,707 parts, the cabin 1,562 and the staggered 20-inch wheel and brake layer 248. All 5,433 IDs from the [PR #19 catalogue](../CHANGELOG.md) remain. Of the 84 additions, 52 stay fixed and eight travel with each door. The four window paths changed. Keep the motion files with their matching model.

The checked GLB has SHA-256 `e417045b43ed4366209fa68aed1a8f64103219ee05ffdd3a5983195753059350`. It represents the US MY24 left-hand-drive Long range Dual motor with Pilot, Plus and Performance, Magnesium paint and Zinc Nappa.

| File or check | What it shows |
| --- | --- |
| `parts/P2-assembled-mm.3mf` | This full-size assembly keeps all 5,517 parts separate in their installed positions in millimeters. Each of the three `parts/wheels/` 3MFs contains a 244-part wheel and brake layer. Replace the 248 stock pieces with one such layer for a total of 5,513. |
| File comparisons | The vehicle and its six layers passed glTF validation without errors or warnings. Across all 6,249 component STLs and the four assembly 3MFs, the largest coordinate difference from the corresponding GLB was about 0.000481 mm. The standalone viewer reproduced all 6,249 STLs byte for byte, including the 732 alternatives. |
| `print/factory20-full-mm` and `print/factory20-1to24` | Each name has an STL and a 3MF. Each file is one display solid with fixed wheels and 314,244 triangles. The full-size spans round to 4,606 × 1,985 × 1,473 mm including mirrors. At 1:24 they round to 191.917 × 82.708 × 61.375 mm. |
| Seven display files | The four stock files and three alternate 1:24 3MFs passed the [scale and mesh checks](../tools/validate.py). Each had one watertight body, consistent winding, positive volume and no detected self-intersections. |

All 20 generated 3MF packages declare millimeters, the scale and a warning that physical fit is unverified. The coordinate differences measure how closely the file formats agree. They give no manufacturing tolerance. No physical print was tested.

The [display model](../src/print.cpp) combines the shells of the antenna hull before joining it to the roof. The [reference test](../tests/tests.cpp) checks the outer profile and internal boundaries along six rays. The [seat test](../tests/antenna_seat.cpp) checks the separate cover, tape and roof. A solid display print says nothing about the real bond or fasteners.

### Clearance and movement limits

The [mounting checks](STRUCTURE.md#mounting-holes-and-fasteners) cover selected pairs. A seated joint can have a clear bore and still trap a screw during withdrawal. None of these tests establishes tool access, retention, load capacity or a removal sequence.

**Installed parts.** The [parts check](../tools/parts-check.py) found no shared volume in the installed model. It checked every stock pair once. The three alternatives reuse the same 5,269 body and cabin parts, so each additional check covers only pairs within its wheel and brake layer and pairs between that layer and the common parts.

| Setup | Pairs screened | Solid intersection tests | Overlaps |
| --- | ---: | ---: | ---: |
| `factory20` | 15,215,886 | 38,680 | 0 |
| `square20` | 1,315,282 | 2,396 | 0 |
| `study19` | 1,315,282 | 2,374 | 0 |
| `study21` | 1,315,282 | 2,436 | 0 |
| Total | 19,161,732 | 45,886 | 0 |

Bounding boxes ruled out 19,115,846 pairs. The solid tests covered the rest. Parts can touch without sharing volume. See `reports/parts-check.json` for the results and file comparisons.

**Wheel rotation.** The [four rim studies](STRUCTURE.md#performance-brakes-and-wheel-clearance) found positive gaps between each right rim and the caliper group at both axles through one modeled turn. The rigid wheel assemblies cleared the modeled liners and arch trim on both sides. These checks hold the hub axis fixed and exclude steering and suspension travel.

**Exploded view.** The percentages below give **Assembly spacing** first and **Within assemblies** second. Start with the car closed unless a door angle is specified. These controls change the display only. STL exports keep the installed positions.

| Parts | What the checks found |
| --- | --- |
| Wheels and doors | The [wheel check](../tests/wheel_motion.cpp) found contact without shared volume at all 16 rim-to-disc seats. Tires cleared the selected door parts in 32 poses across four wheel setups. Shorter travel produced 10 deliberate intersections. |
| Fan | The [four tab screws](../tests/fan_seats.cpp) cleared their frame and shroud at 0% / 1%, 0% / 4% and 0% / 100%. With the second slider at zero they withdraw 27 mm relative to those mounts by 6% spacing, then turn away from the rail. The installed frame-to-core gap was about 0.698 mm. |
| Wheel speed sensors | Each [sensor and screw](../tests/pickup_motion.cpp) travels as a pair. A screw moved alone strikes its guide at 7 mm. See the [wheel speed comparison](#wheel-speed-comparison). |
| Rear stabilizer | At 0% / 1% both straps and all four screws cross the crossmember. At 0% / 100% the lower screws still cross it. At 1% / 0% all four screws cross it. Between endpoints the bar can cross the crossmember and both lower drop-link pins. |
| Lamps and door hardware | Both upper outer lamp screws meet trim about 15.52 mm into a simulated 25 mm straight pull. Window guides, handle retainers and lamp hardware can cross other parts in the exploded view. |

Earlier checks found the strap, bar, pin and lamp collisions on the same parts and paths. The installed tests do not repeat those movements.

The wheel poses cover the front lower hinge leaf with the door shut at 100% / 98%, rear cladding at 13° and rear skin at 14° with 98% / 0%, and rear skin at 65° with 100% / 100%. Each check runs on both sides. These samples do not cover every combination of door angle and slider position.

### Seams and roof openings

Run `.venv/bin/python tools/seams.py review-model/vehicle.glb` on the closed body. Of 296 default stations across 13 panel pairs, 244 yielded measurements, 24 were diagnostic and 28 were excluded. The 24 measured liftback-to-quarter openings ranged from 5.64 to 5.82 mm. All liftback-to-lamp and liftback-to-bumper stations were excluded. The [seam guide](../tools/SEAMS.md) defines the projected opening 1 mm back from each fitted shoulder. A recessed return can occupy that opening. The projected width gives no minimum clearance between solids. Use the same stations and settings for comparisons.

- **Doors and front guard.** The [door rib check](../tests/blade_roots.cpp) found no breaks in 163,856 sections across 88 ribs. The [five forward tray keepers](../tests/tray_draws.cpp) each stopped against the support in both axial directions. Eight deliberate defects per seat tested the check.
- **Windshield.** The [seal and folded edge](../tests/screen_return.cpp) back the sampled openings. The largest absolute surface step across 82 upper corner cuts per side was about 1.21 mm on each side, within the model’s 1.40 mm target. The [oblique test](../tests/screen_post.cpp) reached rubber on six lines and the roof fold on two lines per side. The [stream check](../viewer/stream-check.mjs) separately tests the reduced seal and leading panel. Use full detail to inspect edges.
- **Painted roof joint.** The [leading panel](../tests/paint_return.cpp) backed eight lines of sight and one steeper line on each side. The shortest steep path through the return was about 0.65 mm. This is distance along a ray. It does not specify sheet thickness. The side channels were about 4.59 mm from the panel.
- **Liftback.** The [rear seal and header](../tests/liftback_gutter.cpp) blocked the tested views of the inner rail and rear shelf support on both sides. Across 11 liftback settings from 0° to 60°, the smallest sampled header gap was about 2.318 mm at 22.75°. Moving the header 2.6 mm rearward cleared both endpoints but hit the liftback at 22.5°.

The [reduced preview](../viewer/preview.mjs) starts with 1,608 parts and 1,148,305 triangles. The first part hit matched the full model along all 34 selected windshield and painted roof lines. One of 96 nearby rays reached a different part. On the simplified panoramic glass seal, 43 of 2,922 triangles faced away from the direction used to shade them. Three of those triangle centers were visible from at least one of nine test angles. Switch to full detail before judging the seal.

Full-depth sections through the hidden windshield return can still overlap in projection even where the outer surfaces pass. At the left roof rail the native and GLB gap measurements differed by 0.000525 mm, just outside a separate 0.0005 mm comparison limit. Both exceeded the model’s 4.2 mm gap target.

The [hood crown](../src/bonnet_form.cpp), [front corners](../src/front_sections.hpp), [windshield returns and panoramic seal](../src/glazing.cpp) are estimates. Other viewing angles can expose gaps. Small openings remain at the antenna cover tips. The door trim, lamp and windshield comparisons below describe earlier revisions.

## Parking sensor harnesses

The stock count already includes 41 parking harness additions, 30 at the front and 11 at the rear. Four existing lower front sensor faces now have sockets behind them. The socket barrels sit in bores cut through the inner carriers or the corner rings and fog bezels. The corner seat and its native STEP bezel use the same bore axis. The additional leads, plugs and supports are modeled as separate meshes. The original v2.0.0 downloads are unchanged.

[SJ 1001860P, PDF p. 95](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=95) (printed 94/146, 4J1 Parking Assistance FAP) shows the optional PAS_3_G3 layout. Each bumper has two inner, two outer and two side sensors. The four lower front device links select the individual faces. The other eight show one face each as a group example. The labels `Front_Bumper` and `Rear_Bumper` identify harness groups with 34 and 23 related parts. The controller 4/184 and connections 94/512 (body) and 94/541 (floor) have no 3D links. The rear cap marks the end of the estimated branch. The diagram gives no coordinates for it.

The [front](https://sweden-parts.pl/schemat/wiazka-przewodow-zderzak-przedni-p-033103703300-30900c8af8a3ebf06) and [rear](https://sweden-parts.pl/schemat/wiazka-przewodow-zderzak-tylny-p-033103706200-20900c8af8a3ec277) harness drawings (GR-473410 and GR-474394) each identify the complete harness at position 1. The 11 front and nine rear numbers remain separate alternatives. The [front](https://sweden-parts.pl/schemat/wspomaganie-parkowania-przod-p-033103608000-10900c8af88f062ce) and [rear](https://sweden-parts.pl/schemat/wspomaganie-parkowania-tyl-p-033103606600-10900c8af88f062cf) sensor drawings (GR-472677 and GR-472678) guide placement and outlet orientation. Only the front side pair and six rear plugs carry the [candidate housing reference 31682642](https://sweden-parts.pl/schemat/obudowy-i-zaciski-7-1-8-999-p-033103703144-20900c8af89176fd6). The four lower front plugs remain unidentified.

Routes, junctions, clips, socket shapes and hole sizes are estimates. The drawings do not establish fitted equipment, pin assignments, splice positions or the location of either vehicle connection. Use these shapes for orientation only. Check real interfaces and tolerances separately before printing any prototype.

Run `.venv/bin/python tools/parking-check.py review-model` on a generated set. The check probes each of the four front seats at 32 angles, checks the six rear sensor stacks and measures gaps at 59 harness interfaces. In `reports/parking-check.json` the lower front depths are signed distances in millimeters from the model datum along the outward axis. A positive gap in this static model cannot establish clip retention or service clearance.

The corner check measures the face and socket against a fixed model datum. Run `.venv/bin/python tools/parking_test.py review-model` separately to challenge it with shifted and tilted parts and a shifted stack.

## Door trim and lamp revision

The [new panel joints](PANEL-JOINTS.md) preserve all 5,380 stock component IDs and the existing motion tracks. The stock GLB has 23,545,030 triangles and SHA-256 `06e5be640b73a67ea288a9ea0cbb69c50b071bbcf443bddff6761b5e5db164a1`. Compared with the windshield revision, 25 parts changed shape and six more changed only in baked shading.

- All seven GLBs passed validation without errors or warnings. The offline viewer reproduced all 6,112 component STLs byte for byte across the cabin, exterior and four wheel sets.
- The installed stock check considered 14,469,510 pairs and performed 37,313 solid intersection tests. It found no intersections. The three alternative wheel checks also reported none.
- Section checks cover both sides of the car. Additional motion samples checked the changed parts against the doors, hood, liftback and charge flap. Sampling cannot establish continuous clearance or real-world tolerances.
- The web preview uses 1,553 reduced meshes. The door decals retain their original triangle counts. A separate test checks that both hinge posts back the front trim gaps. The preview is for display only.

The README image is a studio render of this model in Midnight. The online viewer starts in Magnesium. Versioned release files remain unchanged.

## Windshield trim revision

The [updated covers](PILLARS.md) preserve all 5,380 stock component IDs. The rebuilt stock GLB has 23,521,526 triangles and SHA-256 `970aaffc12c962723299202e1b473fa0963832e43017f3386163e0016fbefc20`. The validator reported zero errors and warnings for the vehicle, exterior, cabin and all four wheel layers. See `reports/pillar-check.json` in a newly verified build for section and door clearance checks.

Newly generated GLB and 3MF files carry a short [model-use notice](MODEL-USE.txt) and project URL. Import or re-export tools can discard metadata. The original release files below remain unchanged.

## Assembly diagrams

The [diagram index](../config/assemblies.json) records 4,139 printed numbers across 237 [Sweden Parts MY24 E400V36 drawings](https://sweden-parts.pl/schematy/polestar-2/?rok=2024&silnik=E400V36). The 5,265 unique drawing, position and number combinations span 2,879 positions. Fifteen repeated combinations collapse in this view. It does not track quantities or decide between alternatives. The source diagrams open on the vendor site. Search, positions, notes and 3D links also work offline.

There are two ways from a drawing to the car.

- A direct link requires the cited drawing and printed code or alias. If a reference has several eligible positions, even across drawings, the index requires a reviewed list of model IDs for each position and number. Location sheets also require explicit targets. An empty list withholds a match. Unlocated drawings have no direct links. A drawing for another configuration can repeat a documented part under the conditions below. The viewer retains the confidence of the individual reference. Neither a match nor a count establishes vehicle fit.
- A drawing can also show a related assembly, a nearby part or a different configuration as context. These shortcuts never assign a number. Ten drawings have no reliable 3D location. Where a circuit is relevant, the PDF links use the same page numbers as the wiring index.

The right front tow-eye cap 39795011 is the only direct link from a different configuration. [Front bumper cover, position 2](https://sweden-parts.pl/schemat/zderzak-przedni-p-033108601300-20900c8af8a588396) and [Front grille and bumper fittings, position 12](https://sweden-parts.pl/schemat/zderzak-przedni-elementy-nadwozia-p-033108601400-20900c8af8a48754d) identify the same paintable cover. The open grille differs from the closed SmartZone. Other fittings on that drawing remain context only. Verify the finish and vehicle equipment separately.

The table counts direct links in the source index. The viewer hides shortcuts to wheels absent from the selected setup.

| Wheel setup | Distinct numbers | Components | Drawing and number pairs | Links across pairs | Drawing, position and number combinations | Buttons |
|---|---:|---:|---:|---:|---:|---:|
| `factory20` | 596 | 1,102 | 636 | 1,229 | 656 | 1,241 |
| `square20`, `study19` or `study21` (each) | 590 | 1,066 | 630 | 1,193 | 650 | 1,205 |

Each link counts an ID once per drawing and number. Buttons count each position separately. The linked combinations cover 660 original rows on the factory wheels and 654 on each other setup. Repeated rows at the same position share a search result.

In `assemblies.json`, `targets[position][number]` lists the approved stock IDs for the US left-hand-drive Performance model. Use `[]` to withhold a direct match at an eligible position. A repeated claim, location reference or exact documented number on a variant drawing needs an explicit list. Keep alternative markets, unverified assembly children and unsupported uses outside the list.

To repeat the same ID and number, also list each approved position string in `shared[number]` on its drawing. Examples include a shared brake detail and both halves of a whole emblem. Each participating position needs its own nonempty target list and the same reference must cite each drawing. A variant also requires the exact documented number and a matching approval on an assembly drawing. A citation alone cannot expand that list. Validation checks these constraints. Reviewing the drawing is still necessary to identify the right component.

Use `links(table, value, position)` for buttons. Omitting the position returns their union. Reverse entries retain `hit` for numbers and `positionHits` for precise highlights, including after showing all positions.

The possible 30622725 carrier reference covers only the window regulator drawing. Position 5 has 13 modeled bolts per front door and position 13 has 12 per rear door. These are model counts. The head style and lengths differ. The specification and strength grade need verification. The inserts, drive screws, guide screws, battery and charging cable hardware stay separate.

Run `node viewer/assembly-check.mjs http://127.0.0.1:8000/ review-model` against the matching streamed build, or pass the file URL of its standalone document instead of the HTTP URL. The browser check covers desktop and phone, a left glass run and its return path, the shared tow-eye cap in both directions, a shared fastener, a complete bumper harness, an unavailable location, option groups, copying and reuse of loaded geometry. The checker blocks requests to external hosts.

Use `node viewer/assembly-selection-check.mjs http://127.0.0.1:8000/` to check the selected number, its confidence and the return to the same position. Only the streamed test simulates a failed load and retry. Use a file URL for the offline checks.

[PR #19](../CHANGELOG.md) covered same-row retry in **Parts → Diagrams**. The ordinary **Parts** list now restores focus and scroll for a failed geometry request if the row and list are still current. A later selection or scroll takes precedence. The [ordinary list check](../viewer/parts-selection-check.mjs) simulates a failed download on the local stream, including a delayed failure after the user moves on.

## Wiring lookup

The [drawing list](../config/wiring.json) links by PDF page and preserves printed sheet numbers for search. [SJ 1001860P, p. 1](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=1) is an interim US and Canadian MY24 reference from structure week 202317. It spans several configurations and can contain errors or omissions. Use the [US manual references](../config/fuses.json) for ratings. The two [fuse distribution drawings](../config/fuse-links.json) are counted separately.

The 60 system drawings contain 251 device rows with 163 distinct keys. There are 44 single-component rows, 143 group rows with 302 links and 64 context rows with no 3D link. The 346 links reach 269 distinct IDs. Of those, 34 have an individual link and 235 appear only in groups. A device can recur on several drawings.

Run `node --test viewer/*.test.mjs` and `node viewer/wiring-check.mjs http://127.0.0.1:8000/ review-model` against a local build. For the standalone viewer, replace the URL with the file URL of `Open model.html`. The browser checks compare the PDF links with the drawing index without opening remote files. They test search, selection and return navigation. They do not validate installed wiring, pinouts or repair procedures.

**Returning after a wheel change.** Pages 38 and 105 both list the rear switch tail under `4/170`. With both pages open, we selected the tail on page 105 and changed wheels. **Parts → Results** restored focus to that same row on page 105. Across 34 returns in the local streamed and offline viewers, all selected rows stayed visible and focused. The scroll position was unchanged in all 30 cases at the same width. Four cases changed width and kept the selected row in view.

### Wheel speed and door locks

[SJ 1001860P, PDF page 67](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=67), printed 63/146, identifies the [wheel speed sensors](STRUCTURE.md#wheel-speed-sensors). The front pair is `7/31` left and `7/32` right. The rear pair is `7/56` left and `7/57` right. Each link selects one sensor. The shared BEV/V317 drawing gives no mounting coordinates. Applicability to V331, the rear variant and pin assignments remain unverified.

Each lock motor entry shows the case, socket and plug as a group. See [108](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=108) for right front `6/55`, [109](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=109) for right rear `6/56` and [110](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=110) (printed 107/146) for left front `6/36` and left rear `6/57`. On pages 108 and [136](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=136), `3/82` shows the two right front switch keys. Page 136 covers illumination. These links identify no individual motor or LED. Double locking, child locks, routing and pin assignments depend on equipment or remain unknown.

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

A separate motion check compared the 12 fixed loom pieces with 1,675 moving parts on 61 tracks. The 61 tracks had 7,256 sampled poses in total, including their starting positions. The installed check covered those starting positions. Across 20,100 distinct pairs, the motion check found no overlap or minor contact in 1,746,396 samples away from rest. It cannot rule out contact between samples or among other parts.

Run `.venv/bin/python tools/console-loom-check.py review-model` on a generated set. The check measures the three plug seats, lead ends, clip gaps and rear setbacks. It compares the exported STLs with the GLB and checks the space swept by nearby controls and seats. It also tests deliberate offsets that should cause interference. See `reports/console-loom-check.json` for the model gaps. The test excludes flex, clip retention, lifting a still-connected charger and the [unmodeled alarm sensor](CABIN.md).

Use `node viewer/loom-check.mjs http://127.0.0.1:8000/` or give it the standalone file URL. It checks touch selection after resizing and verifies that raising the armrest leaves the sleeve in place.

## Part number lookup

The [MY24 E400V36 catalogue](https://sweden-parts.pl/schematy/polestar-2/?rok=2024&silnik=E400V36) is an index of possible applications. Equipment, market and production changes matter even within this selection. Each result links to its own evidence. A drawing that identifies a complete unit does not prove the number of a smaller piece.

The [source catalogue](../config/part-numbers.json) has 545 component groups, 58 kits and 2,180 separate entries. The 3,019 reference records give 3,005 distinct codes after normalization. Three aliases provide alternate spellings. With factory wheels and no filters, **Part numbers** combines 1,118 referenced parts and 2,238 other entries for 3,356 results.

On each alternative wheel set, 1,082 referenced parts bring the unfiltered **Part numbers** total to 3,320. All four viewer CSVs matched the corresponding projections from the generated parts records. The two documented stock numbers are windshield `31688222` and right front tow-eye cap `39795011`. Even a documented number leaves physical fit unverified.

Count each model ID once. The viewer CSV gives each reference its own row and keeps a row for each unidentified ID. On factory wheels, 110 IDs have several references. The 5,664 component rows, 66 kit rows and 2,293 separate rows total 8,023 excluding the header. The native `parts/parts.csv` groups numbers by component in 5,517 rows. Every fit flag remains `false`.

| Wheel setup | IDs | Documented | Candidate | Possible | Unidentified | Viewer CSV data rows |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `factory20` | 5,517 | 2 | 372 | 744 | 4,399 | 8,023 |
| `square20`, `study19` or `study21` (each) | 5,513 | 2 | 336 | 744 | 4,431 | 8,007 |

`viewer/stream-check.mjs` compares the records and confidence level against every exported factory component and checks aliases and wheel choices. By default, each part takes the strongest applicable OE or manufacturer status. An exact OE or manufacturer search uses the selected number’s status for the badge and filter. Both sill screws show as possible for `30622925` and candidate for `31308581`. The viewer CSV keeps the part status in `oe_manufacturer_status` and each number’s status in `reference_status`. Compare the model CSV with the same build of the viewer. The release files on v2.0.0 retain the earlier catalogue.

### Wheel speed comparison

Run `build/p2_wheel_speed before/vehicle.glb config/wheels.json wheel-check` separately from CTest. Supply a matching earlier stock GLB with four uprights and no wheel speed sensors or screws. Use an empty output directory. The [test](../tests/wheel_speed.cpp) compares four revised uprights, four sensors and four screws in GLB and STL. A nominal M5 gauge cleared all four sensor seats by about 0.174 mm at the upright. A 0.25 mm lateral shift caused interference. Nominal gauges still hit the adjacent front pinch and rear blade mounts on both versions.

With the sensor fixed, each screw head cleared its guide at 6.5 mm of outward travel and struck it at 7 mm, with about 0.60 mm of pilot engagement remaining. The display moves each sensor and screw together. Independent removal remains unresolved.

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
```

Run `ctest --test-dir build -j1 --output-on-failure`. With STEP, faceted export and Python enabled, **all 23 tests passed**, including `reference_contract`. The reference, contact and clearance tests passed 885, 592 and 505,477 assertions respectively. The run produced 70 STEP files, including 61 in the CAD folder and nine for gauges and test examples. The vehicle STEP contains 3,014 solids. Use the component meshes for the windshield and panoramic glass seals. Neither seal has its own entry in the vehicle STEP.

The two optional motion checks below ran separately. The [wheel speed comparison](#wheel-speed-comparison) also needs an earlier model.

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

The two direct checks passed on the generated files. To run them without changing the CTest plan, use the same files and wheel definitions.

```sh
build/p2_wheel_motion "$PWD/review-model" "$PWD/config/wheels.json"
build/p2_pickup_motion "$PWD/review-model/vehicle.glb"
```

- The wheel test needs `vehicle.glb` and the `factory20`, `square20`, `study19` and `study21` GLBs under `layers/`. It recomputes wheel offsets from the part assignments. It does not compare the exported offsets with the ones it computes.
- The pickup test expects 12 staged records. It checks four sensor and screw pairs and the spacing rates of the four fan screws. It does not validate every fan path point in the GLB. The [fan seat test](../tests/fan_seats.cpp) separately checks those points in the generator. Keep `explode_mm` and `stack_mm` on each record. The [viewer](../viewer/spread-path.js) adds the interpolated `spread_path_mm` correction where present. Reading only the straight offsets loses the turns.

### Viewer checks

All 63 viewer unit tests passed. Repeat them with `node --test viewer/*.test.mjs`. Browser results here cover local builds in Chromium with desktop and emulated phone input. The hosted site and physical phones were outside these checks. Start the [local stream](../README.md#serve-a-local-copy) before running the commands below.

```sh
url=http://127.0.0.1:8000/
node viewer/parts-selection-check.mjs "$url"
node viewer/assembly-selection-check.mjs "$url"
node viewer/explode-pick-check.mjs "$url"
node viewer/touch-pick-check.mjs "$url"
node viewer/wheel-selection-check.mjs "$url"
node viewer/loom-check.mjs "$url"
```

Of these six scripts, only `parts-selection-check.mjs` requires the stream. For offline checks, use the file URL of `review-model/Open model.html` for the other five. The ordinary Parts list and Diagrams checks exercise failed requests only over HTTP.

- **Retry.** On the local stream, a failed load returned focus to the lift plate bolt row. Retrying loaded the part. Scrolling elsewhere or selecting another part before the failure kept the newer position or selection.
- **Phone controls.** In both viewers, a tap selected the left front center cap with both sliders at 100% at widths of 320, 390 and again 320 pixels. At 320 × 568, swipes starting beside and on the slider scrolled **Explode** without changing either value. A tap in the middle of the **Within assemblies** track set it to about 50%.
- **Selection.** A tap on the isolated acoustic strip opened its details. A second tap at the same spot could select the assembly control that appeared there. With both sliders at 100%, the isolated left front valve core stayed framed through four wheel changes at widths of 320, 390 and 1,440 pixels. See [Wiring lookup](#wiring-lookup) for the return to a drawing after a wheel change.
- **Small screens.** At 320 × 568, the footer with the wheel setup and fit warning was hidden. The warning remained in the wheel panel. With `square20` selected and both sliders at 100%, status labels and rotation buttons overlapped part of the valve core. A tap there would hit a control. Closing the panel exposed more of the core. Tapping its center reopened the correct part in both viewers.

### Slicing

For a separate slicing simulation, run `sh tools/slice-check.sh /path/to/PrusaSlicer review-model/print/factory20-1to24.3mf`. Use the single display solid. The script checks for one part and generated layers. It does not send a job to a printer.
