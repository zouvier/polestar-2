# V2 verification record

Use this record with a [local build](../README.md#generate-the-viewer-and-verify-the-set). The last checked [Pages deployment](https://zouvier.github.io/polestar-2/) was [PR #16](https://github.com/zouvier/polestar-2/pull/16). The [v2.0.0 downloads](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0) retain their [original checks](#v200-stock-assembly). Measurements below describe the reconstruction. Physical fit remains unverified.

## Stock assembly and display print

The stock `vehicle.glb` has **5,568 parts in 129 assemblies** and **24,483,394 triangles**. Its layers contain 3,755 exterior parts, 1,565 cabin parts and 248 wheel and brake parts. All 5,517 IDs from [PR #20](https://github.com/zouvier/polestar-2/pull/20) remain. Match parts by `component_id` across files. Insertions change row positions.

Of the 51 additions, ten travel with the doors. Each door gains a lock lead and feed clip. Each rear door also gains an opener light. The other 41 are the [30 cooling parts](STRUCTURE.md#coolant-tank-and-pumps), ten [front tray supports](STRUCTURE.md#mounting-holes-and-fasteners) and the [front socket backing strip](CABIN.md#charging-tray-controls-and-phone-placement). The model assigns 1,685 parts to 61 motion tracks. Keep the motion tables and geometry together.

The stock mesh check used the US MY24 left-hand-drive Long range Dual motor with Pilot, Plus and Performance, `factory20` wheels, Magnesium paint and Zinc Nappa. The local `--no-step` GLB had SHA-256 `622b5c01b0ef78da63433e267b28e09e4d3a4c277f1a96f7336574fa04ba6740`. This identifies the checked geometry. The door and hood coupon checks used a separate run with the corrected generator.

| File or check | What it shows |
| --- | --- |
| `parts/P2-assembled-mm.3mf` | One build item groups 5,568 mesh objects in 129 assemblies. Keep their installed coordinates in millimeters. The mesh `partnumber` is the model ID. Replace the 248 stock wheel and brake parts with one 244-part layer from `parts/wheels/` for 5,564 parts. |
| Component STLs | `parts/stl/` contains 5,568 stock files. The three alternate sets under `parts/wheels/` add 732 files, for 6,300 component STLs. Use millimeters and preserve the common origin. |
| `print/factory20-full-mm` and `print/factory20-1to24` | Each has an STL and a 3MF. The stock display model has one solid, fixed wheels and 314,244 triangles. Its spans including mirrors round to 4,606 × 1,985 × 1,473 mm at full size and 191.917 × 82.708 × 61.375 mm at 1:24. |
| Display checks | The [print validator](../tools/validate.py) checks the four stock files and three alternate 1:24 3MFs for scale, mesh closure, winding, volume and self-intersections. The 30 new cooling components are omitted from the single display solid. |

The installed 3MF had SHA-256 `cea74332430a5d7a769b2db2bf126eb62dc921f4c59302f2777d718151ef7b31`. The 5,568 stock component STLs totaled 1,003,217,653 mm³, rounded to the nearest cubic millimeter. This sums the individual mesh volumes. It gives neither the volume of a fused model nor a material estimate for printing.

The [3MF archive test](../tests/print_archive.cpp) checks small packages and their compressed data. A failed write must leave an existing file intact and a new destination free of partial files. The [parts check](../tools/parts-check.py) separately compares exported assemblies and STLs with the GLBs. Agreement between digital files gives no manufacturing tolerance.

The [contact test](../tests/contact.cpp) checks each coupon half independently. On the right front door, rounding away shallow bends changed the two volumes in opposite directions. Their sum could still pass. The corrected [generator](../src/coupon.cpp) retains the bends and checks the exported precision.

An independent run of [the examples](../tools/examples.sh) produced four gauges, two surface patches and all 14 files for the [two coupon pairs](MEASUREMENT.md#compare-a-pair-of-printed-surfaces). For each pair the flat STL and 3MF coordinates matched exactly. Reimporting each panel STL reproduced its six coupon meshes. The largest digital mismatch between the halves stayed below 0.000002 mm for the door and 0.000004 mm for the hood. Those figures compare triangles at zero designed gap. No physical print was tested.

The [display model](../src/print.cpp) combines the shells of the antenna hull before joining it to the roof. The [reference test](../tests/tests.cpp) checks the outer profile and internal boundaries along six rays. The [seat test](../tests/antenna_seat.cpp) checks the separate cover, tape and roof. A solid display print says nothing about the real bond or fasteners.

### Native CAD and component meshes

The [native STEP writer](../src/cad.cpp) adds four sets for 48 existing parts. `fan-tab-screws.step` contains four screws, `pull-fasteners.step` contains eight pilots and 16 retainers, `wheel-speed.step` contains four sensors and four screws, and `console-loom.step` contains 12 harness pieces. The two new opener lights have their own `rear-release-lights.step`. The tray supports belong to `front-shields.step`.

A separate factory STEP export from the [reference test](../tests/tests.cpp) had 3,083 product labels for 5,568 installed IDs. The labels covered 3,051 components, 24 envelopes and eight tire sections. The other 2,485 IDs had no native product label. These counts describe the factory export only.

For a full build, inspect `step_file`, `step_product` and `step_scope` in `parts/parts.csv`. A component, an envelope and a tire section have different coverage. The native STEP fields are blank with `--no-step`. A native product count can differ from the mesh count. Use the component meshes for the tank and pumps, windshield seal and panoramic glass seal. A faceted STEP representation retains triangles. It adds no original engineering surfaces.

### Clearance and movement limits

The [mounting checks](STRUCTURE.md#mounting-holes-and-fasteners) cover selected pairs. A seated joint can have a clear bore and still trap a screw during withdrawal. None of these tests establishes tool access, retention, load capacity or a removal sequence.

**Installed parts.** The [parts check](../tools/parts-check.py) found no shared volume in the installed pose across four wheel setups. It checked all 15,498,528 stock pairs once. Each of `square20`, `study19` and `study21` added 1,327,726 pairs within its 244 wheel and brake parts and against the same 5,320 body and cabin parts. The check counted body-to-body pairs only once.

Of 19,481,706 pairs, 19,435,573 had disjoint bounding boxes. The remaining 46,133 solid intersections were empty. See `reports/parts-check.json` for the breakdown. Parts can touch without sharing volume. The installed check establishes no minimum gap or clearance during motion, removal or **Explode**.

**Moving parts.** A separate study screened 122,096 pairs on different motion paths involving at least one of the 51 additions. Motion bounds left 101 pairs for closer inspection. The sampled states showed no overlap. The study did not cover every angle between samples or pairs involving only earlier parts.

**Cooling.** A focused check screened 172,112 stock pairs involving the 30 new pieces or the revised front electronics case. Of these, 130 needed detailed installed checks. None showed overlap. The closest reported gaps were about 0.144 mm from two carrier screws to the drive shelf. A separate set of 13 temporary gauges tested space for possible extensions. Five gauge contacts occurred during display motion. The gauges are absent from the exported car. They cannot establish hose or wiring clearance.

**Wheel rotation.** The [four rim studies](STRUCTURE.md#performance-brakes-and-wheel-clearance) found positive gaps between each right rim and the caliper group at both axles through one modeled turn. The rigid wheel assemblies cleared the modeled liners and arch trim on both sides. These checks hold the hub axis fixed and exclude steering and suspension travel.

**Exploded view.** The percentages below give **Assembly spacing** first and **Within assemblies** second. Start with the car closed unless a door angle is specified. These controls change the display only. STL exports keep the installed positions.

| Parts | What the checks found |
| --- | --- |
| Wheels and doors | The [wheel check](../tests/wheel_motion.cpp) found contact without shared volume at all 16 rim-to-disc seats. Tires cleared the selected door parts in 32 poses across four wheel setups. Shorter travel produced 10 deliberate intersections. |
| Fan | The [four tab screws](../tests/fan_seats.cpp) cleared their frame and shroud at 0% / 1%, 0% / 4% and 0% / 100%. With the second slider at zero they withdraw 27 mm relative to those mounts by 6% spacing, then turn away from the rail. The installed frame-to-core gap was about 0.698 mm. |
| Wheel speed sensors | Each [sensor and screw](../tests/pickup_motion.cpp) travels as a pair. With the sensor fixed, the screw clears 7 mm of travel and reaches the bridge at about 12.81 mm. See the [wheel speed comparison](#wheel-speed-comparison). |
| Rear stabilizer | At 0% / 1% both straps and all four screws cross the crossmember. At 0% / 100% the lower screws still cross it. At 1% / 0% all four screws cross it. Between endpoints the bar can cross the crossmember and both lower drop-link pins. |
| Lamps and door hardware | Both upper outer lamp screws meet trim about 15.52 mm into a simulated 25 mm straight pull. Window guides, handle retainers and lamp hardware can cross other parts in the exploded view. |
| Drive cooling | Nine parts follow a staged path. The existing electronics case can still cross the left fan connector, insert, lead, terminals B and C and front stabilizer. These six contacts also occurred before the case recesses changed. |
| Door locks | At a 67° front door angle, 28% glass travel and 100% separation within the assembly, both front plugs can intersect the corresponding glass carriage bushings. The [lead check](../tests/door_loom.cpp) covers the adjacent leads separately. |

Earlier focused studies also found interference along steering and overhead display paths and when both displacements were combined at a [rocker clip](STRUCTURE.md#separate-mouldings-and-rocker-end-returns). A front door study recorded 442 cases of shared volume across four door and glass settings. Several poses can flag the same pair. Those cases involved 114 directed pairs. These studies overlap in scope. They give no whole-car collision total.

The wheel poses cover the front lower hinge leaf with the door shut at 100% / 98%, rear cladding at 13° and rear skin at 14° with 98% / 0%, and rear skin at 65° with 100% / 100%. Each check runs on both sides. These samples do not cover every combination of door angle and slider position.

### Seams and roof openings

Use the full, closed `vehicle.glb`. These optional checks run independently of the viewer.

```sh
.venv/bin/python tools/seams.py review-model/vehicle.glb
.venv/bin/python tools/seam_sections.py review-model/vehicle.glb --group lamp-hood --controls
.venv/bin/python tools/corner_motion.py --self-test
.venv/bin/python tools/corner_motion.py review-model
```

- The [seam gauge](../tools/SEAMS.md) measures the projected opening 1 mm back from each fitted shoulder. On the earlier 5,517-part model, 244 of 296 default stations were measured, 24 diagnostic and 28 excluded. The 24 measured liftback-to-quarter openings ranged from 5.64 to 5.82 mm. All liftback-to-lamp and liftback-to-bumper stations were excluded. Compare revisions at the same stations and retain missing values.
- The [section tool](../tools/SEAM_SECTIONS.md) revisits diagnostic and excluded stations. `--controls` adds measured neighbors. Compare the nearest loops with the full profiles and check the plane used. A hidden return can set the shortest section distance. A negative projection can occur between separated surfaces. The section leaves the original status intact.
- The [lamp motion check](../tools/CORNER_MOTION.md) compares track assignments and poses with the linkage equations. It reads no triangle distances. In a separate earlier mesh study, the hood came closest to the front lens about 0.17° after opening, at 0.735 mm. The liftback came closest to the fixed inboard lamp return when closed, at 0.637 mm. These distances describe different pairs and motions from the visible seams.

- **Doors and front guard.** The [door rib check](../tests/blade_roots.cpp) found no breaks in 163,856 sections across 88 ribs. The [five forward tray keepers](../tests/tray_draws.cpp) each stopped against the support in both axial directions. Eight deliberate defects per seat tested the check.
- **Windshield.** The [seal and folded edge](../tests/screen_return.cpp) back the sampled openings. The largest absolute surface step across 82 upper corner cuts per side was about 1.21 mm on each side, within the model’s 1.40 mm target. The [oblique test](../tests/screen_post.cpp) reached rubber on six lines and the roof fold on two lines per side. The [stream check](../viewer/stream-check.mjs) separately tests the reduced seal and leading panel. Use full detail to inspect edges.
- **Painted roof joint.** The [leading panel](../tests/paint_return.cpp) backed eight lines of sight and one steeper line on each side. The shortest steep path through the return was about 0.65 mm. This is distance along a ray. It does not specify sheet thickness. The side channels were about 4.59 mm from the panel.
- **Liftback.** The [rear seal and header](../tests/liftback_gutter.cpp) blocked the tested views of the inner rail and rear shelf support on both sides. Across 11 liftback settings from 0° to 60°, the smallest sampled header gap was about 2.318 mm at 22.75°. Moving the header 2.6 mm rearward cleared both endpoints but hit the liftback at 22.5°.

In the [reduced preview](../viewer/preview.mjs), the panoramic seal uses 2,704 triangles. A focused comparison found no faces opposing their summed vertex normals on the reduced seal or left windshield trim. Four of 4,176 faces on the right trim still opposed their normals. The corresponding full meshes had none. The [seal test](../viewer/preview.test.mjs) checks orientation and edge pairing on synthetic shapes. Some oblique rays can still reach a different first surface in the preview. Load full detail to inspect edges.

Earlier roof checks found that full-depth sections through the hidden windshield return could overlap in projection even where the outer surfaces passed. At the left roof rail the native and GLB gap measurements differed by 0.000525 mm, just outside a separate 0.0005 mm comparison limit. Both exceeded the model’s 4.2 mm gap target.

The [hood crown](../src/bonnet_form.cpp), [front corners](../src/front_sections.hpp), [windshield returns and panoramic seal](../src/glazing.cpp) are estimates. Other viewing angles can expose gaps. Small openings remain at the antenna cover tips. The door trim, lamp and windshield comparisons below describe earlier revisions.

## Parking sensor harnesses

The stock count already includes 41 parking harness additions, 30 at the front and 11 at the rear. Four existing lower front sensor faces now have sockets behind them. The socket barrels sit in bores cut through the inner carriers or the corner rings and fog bezels. The corner seat and its native STEP bezel use the same bore axis. The additional leads, plugs and supports are modeled as separate meshes. The original v2.0.0 downloads are unchanged.

[SJ 1001860P, PDF p. 95](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=95) (printed 94/146, 4J1 Parking Assistance FAP) shows the optional PAS_3_G3 layout. Each bumper has two inner, two outer and two side sensors. The four lower front device links select the individual faces. The other eight show one face each as a group example. The labels `Front_Bumper` and `Rear_Bumper` identify harness groups with 34 and 23 related parts. The controller 4/184 and connections 94/512 (body) and 94/541 (floor) have no 3D links. The rear cap marks the end of the estimated branch. The diagram gives no coordinates for it.

The [front](https://sweden-parts.pl/schemat/wiazka-przewodow-zderzak-przedni-p-033103703300-30900c8af8a3ebf06) and [rear](https://sweden-parts.pl/schemat/wiazka-przewodow-zderzak-tylny-p-033103706200-20900c8af8a3ec277) harness drawings (GR-473410 and GR-474394) each identify the complete harness at position 1. The 11 front and nine rear numbers remain separate alternatives. The [front](https://sweden-parts.pl/schemat/wspomaganie-parkowania-przod-p-033103608000-10900c8af88f062ce) and [rear](https://sweden-parts.pl/schemat/wspomaganie-parkowania-tyl-p-033103606600-10900c8af88f062cf) sensor drawings (GR-472677 and GR-472678) guide placement and outlet orientation. Only the front side pair and six rear plugs carry the [candidate housing reference 31682642](https://sweden-parts.pl/schemat/obudowy-i-zaciski-7-1-8-999-p-033103703144-20900c8af89176fd6). The four lower front plugs remain unidentified.

In **Parts**, search `Rear side FB02 VP07 through chassis 25261` for `32327111`. Try `Rear side FB02 VP07 from chassis 25262` for `32271066`. The first title also mentions VP09. Read the full conditions for the rear side position. Both entries describe a sensor unit. The search recognizes listed option combinations and explicit breakpoints. It cannot resolve an arbitrary chassis or VIN.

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

A drawing can offer a direct part link, a shortcut to a nearby area or a [related assembly view](#related-assembly-views).

- A direct link requires the cited drawing and printed code or alias. If a reference has several eligible positions, even across drawings, the index requires a reviewed list of model IDs for each position and number. Location sheets also require explicit targets. An empty list withholds a match. Unlocated drawings have no direct links. A drawing for another configuration can repeat a documented part under the conditions below. The viewer retains the confidence of the individual reference. Neither a match nor a count establishes vehicle fit.
- An area shortcut can show a nearby part or a different configuration. On stock wheels, 938 shortcuts point to 685 distinct parts. They assign no number. Ten drawings have no reliable 3D location. Where a circuit is relevant, PDF links use the page numbers in the wiring index.

The right front tow-eye cap 39795011 is the only direct link from a different configuration. [Front bumper cover, position 2](https://sweden-parts.pl/schemat/zderzak-przedni-p-033108601300-20900c8af8a588396) and [Front grille and bumper fittings, position 12](https://sweden-parts.pl/schemat/zderzak-przedni-elementy-nadwozia-p-033108601400-20900c8af8a48754d) identify the same paintable cover. The open grille differs from the closed SmartZone. Other fittings on that drawing remain context only. Verify the finish and vehicle equipment separately.

The table counts direct links in the source index. The viewer hides shortcuts to wheels absent from the selected setup.

| Wheel setup | Distinct numbers | Components | Drawing and number pairs | Links across pairs | Drawing, position and number combinations | Buttons |
|---|---:|---:|---:|---:|---:|---:|
| `factory20` | 609 | 1,118 | 650 | 1,246 | 670 | 1,258 |
| `square20`, `study19` or `study21` (each) | 603 | 1,082 | 644 | 1,210 | 664 | 1,222 |

Each link counts an ID once per drawing and number. Buttons count each position separately. The linked combinations cover 674 original rows on the factory wheels and 668 on each other setup. Repeated rows at the same position share a search result. The stock catalog has 1,134 individually referenced parts. Sixteen of them lack a direct drawing link.

In `assemblies.json`, `targets[position][number]` lists the approved stock IDs for the US left-hand-drive Performance model. Use `[]` to withhold a direct match at an eligible position. A repeated claim, location reference or exact documented number on a variant drawing needs an explicit list. Keep alternative markets, unverified assembly children and unsupported uses outside the list.

To repeat the same ID and number, also list each approved position string in `shared[number]` on its drawing. Examples include a shared brake detail and both halves of a whole emblem. Each participating position needs its own nonempty target list and the same reference must cite each drawing. A variant also requires the exact documented number and a matching approval on an assembly drawing. A citation alone cannot expand that list. Validation checks these constraints. Reviewing the drawing is still necessary to identify the right component.

Use `links(table, value, position)` for buttons. Omitting the position returns their union. Reverse entries retain `hit` for numbers and `positionHits` for precise highlights, including after showing all positions.

The possible 30622725 carrier reference covers only the window regulator drawing. Position 5 has 13 modeled bolts per front door and position 13 has 12 per rear door. These are model counts. The head style and lengths differ. The specification and strength grade need verification. The inserts, drive screws, guide screws, battery and charging cable hardware stay separate.

Run `node viewer/assembly-check.mjs http://127.0.0.1:8000/ review-model` against the matching streamed build, or pass the file URL of its standalone document instead of the HTTP URL. The browser check covers desktop and phone, a left glass run and its return path, the shared tow-eye cap in both directions, a shared fastener, a complete bumper harness, an unavailable location, option groups, copying and reuse of loaded geometry. The checker blocks requests to external hosts.

Use `node viewer/assembly-selection-check.mjs http://127.0.0.1:8000/` to check the selected number, its confidence and the return to the same position. The check switches wheel setups in both directions. It verifies that **Copy** keeps the selected sill screw reference and that an unavailable rim clears the old choice. Use a file URL for offline checks. Only the stream simulates request failures.

At widths of 1,440, 390 and 320 pixels, the stream test returns HTTP 503 for two geometry requests per width. First it restores the drawing row, focus and scroll after a failed part selection. Pressing Enter retries the same geometry block. Then it interrupts a switch to `square20`. The wheel choice must return to `factory20`. **Copy** must still yield `32294899`. The copy confirmation and retry message must remain separate and clear of the camera controls. At 320 × 568, the retry message must remain visible after the confirmation disappears.

The [ordinary list check](../viewer/parts-selection-check.mjs) also simulates a failed geometry request on the local stream. A retry should restore focus and scroll if the row and list are still current. A later selection or scroll takes precedence.

### Related assembly views

Search **Parts** or **Diagrams** for a complete unit and choose **Show assembly in 3D** where offered. The [six views](../viewer/unit-views.js) show 30 selected parts. Eight numbers open them because each liftback side has two conditional references. These views add no direct part links. A member keeps its own reference status, including unknown.

| Search | Visible pieces | Limit |
| --- | --- | --- |
| `31686548` | Radiator core and frame | The modeled core uses a different reference. Drain and hoses are absent. |
| `31686296` | Two upper motor mount stacks, eight pieces | The drawing lists screws separately. Supplied contents are unknown. |
| `32264188` | Accelerator face, tread and arm | The sensor housing and mounting screw are absent. |
| `31686169` | Shroud, two rotors, two motors and two controller covers | The listing covers the pair of fans. |
| `31690370` or `31689669` | Left liftback drive, five pieces | See the [chassis split](STRUCTURE.md#liftback-drives). |
| `31690371` or `31689670` | Right liftback drive, five pieces | Neither drive view includes mounting pins or wiring. |

**Check the fit on a phone.** In **Diagrams**, search `31686169` and choose **Show assembly in 3D**. Resize from 390 × 844 to 320 × 568. Focus the canvas and press **F** to fit the seven pieces. Close the drawer, tap the upper tilt button and fit again. Reopen **Parts** and repeat. The group should stay isolated and clear of the status and camera controls. Manual zoom can crop the view until you fit it again.

The [framing check](../viewer/unit-framing-check.mjs) passed for all six groups in both local viewers using phone emulation. It checks the visible count, rendered bounds and seven control centers after resizing and fitting. The fan group also exercises tilt with the drawer closed and reopened. See [Viewer checks](#viewer-checks) for both commands.

To inspect the whole model again, choose **Related model ×**. Check the individual part and drawing position before copying a number.

## Wiring lookup

The [drawing list](../config/wiring.json) links by PDF page and preserves printed sheet numbers for search. [SJ 1001860P, p. 1](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=1) is an interim US and Canadian MY24 reference from structure week 202317. It spans several configurations and can contain errors or omissions. Use the [US manual references](../config/fuses.json) for ratings. The two [fuse distribution drawings](../config/fuse-links.json) are counted separately.

The 60 system drawings contain 253 device rows with 165 distinct keys. The 46 individual rows each link to one part. Another 143 group rows provide 302 links. The 64 context rows have no 3D link. Together the 348 links reach 271 distinct IDs. Of those, 36 have an individual link and 235 appear only in groups. A device can recur on several drawings.

Run `node --test viewer/*.test.mjs` and `node viewer/wiring-check.mjs http://127.0.0.1:8000/ review-model` against a local build. For the standalone viewer, replace the URL with the file URL of `Open model.html`. The browser checks compare the PDF links with the drawing index without opening remote files. They test search, selection and return navigation. They do not validate installed wiring, pinouts or repair procedures.

**Returning after a wheel change.** Search `centre-console-loom`. Pages 38 and 105 both list the rear switch tail under `4/170`. Select it on page 105 and change wheels. **Parts → Results** should restore focus to that same row on page 105. Repeat in the stream and the standalone file.

### Wheel speed and door locks

[SJ 1001860P, PDF page 67](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=67), printed 63/146, identifies the [wheel speed sensors](STRUCTURE.md#wheel-speed-sensors). The front pair is `7/31` left and `7/32` right. The rear pair is `7/56` left and `7/57` right. Each link selects one sensor. The shared BEV/V317 drawing gives no mounting coordinates. Applicability to V331, the rear variant and pin assignments remain unverified.

Each lock motor entry shows the case, socket and plug as a group. See [108](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=108) for right front `6/55`, [109](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=109) for right rear `6/56` and [110](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=110) (printed 107/146) for left front `6/36` and left rear `6/57`. On pages 108 and [136](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=136), `3/82` shows the two right front switch keys. Page 136 covers illumination. These links identify no individual motor or LED. Double locking, child locks, routing and pin assignments depend on equipment or remain unknown.

Each door has a separate [lead and feed clip](STRUCTURE.md#striker-latch-and-release) beyond the plug. These eight additional pieces follow the doors. They add no wiring links. The branch ends on the cabin side of the grommet. No pin assignment or body-side continuation is modeled.

### Rear door lights

Search **Wiring** for `10/243` on [PDF page 135](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=135), printed 134/146, or `10/244` on [PDF page 136](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=136), printed 135/146. The new links select the left and right rear opener lights respectively. The rear pocket lights on those drawings use `10/311` and `10/312`.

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

An earlier motion study compared the 12 fixed loom pieces with the 1,675 moving parts in that build. Across 20,100 distinct pairs, it found no overlap or minor contact in 1,746,396 samples away from rest. This result excludes the ten newer moving pieces and leaves contact between samples unresolved.

Run `.venv/bin/python tools/console-loom-check.py review-model` on a generated set. The check measures the three plug seats, lead ends, clip gaps and rear setbacks. It compares the exported STLs with the GLB and checks the space swept by nearby controls and seats. It also tests deliberate offsets that should cause interference. See `reports/console-loom-check.json` for the model gaps. The test excludes flex, clip retention, lifting a still-connected charger and the [unmodeled alarm sensor](CABIN.md).

Use `node viewer/loom-check.mjs http://127.0.0.1:8000/` or give it the standalone file URL. It checks touch selection after resizing and verifies that raising the armrest leaves the sleeve in place.

## Part number lookup

The [MY24 E400V36 catalog](https://sweden-parts.pl/schematy/polestar-2/?rok=2024&silnik=E400V36) is an index of possible applications. Equipment, market and production changes matter even within this selection. Each result links to its own evidence. A drawing that identifies a complete unit does not prove the number of a smaller piece.

The [source catalog](../config/part-numbers.json) has 558 component groups, 58 kits and 2,168 separate entries. The 3,020 reference records contain 3,005 distinct normalized codes. Three aliases supply alternate spellings. On factory wheels, **Part numbers** combines 1,134 referenced parts and 2,226 other entries for 3,360 results.

Each alternative wheel set has 1,098 referenced parts and 3,324 unfiltered **Part numbers** results. The [CSV generator](../viewer/part-numbers.js) reproduced all four reference exports in layer order. The two documented stock references are windshield `31688222` and right front tow-eye cap `39795011`. Even a documented number leaves physical fit unverified.

Count each `component_id` once for coverage. On stock wheels, 111 IDs have multiple references. The viewer CSV gives each reference its own row and keeps a row for each unidentified ID. Its 5,716 component rows, 66 kit rows and 2,280 separate rows total 8,062 excluding the header. The native `parts/parts.csv` groups numbers by component in 5,568 rows. Every fit flag remains `false`.

Compared with PR #20, 12 previously separate groups now map to 13 component groups. The shared 50 W pump brace has two distinct applications. The new associations cover 12 new parts and four existing pocket lights. The [tank alternatives](STRUCTURE.md#coolant-tank-and-pumps) give one ID two candidate references.

| Wheel setup | IDs | Documented | Candidate | Possible | Unidentified | Viewer CSV data rows |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `factory20` | 5,568 | 2 | 379 | 753 | 4,434 | 8,062 |
| `square20`, `study19` or `study21` (each) | 5,564 | 2 | 343 | 753 | 4,466 | 8,046 |

`viewer/stream-check.mjs` compares the records and confidence level against every exported factory component and checks aliases and wheel choices. By default, each part takes the strongest applicable OE or manufacturer status. An exact OE or manufacturer search uses the selected number’s status for the badge and filter. Both sill screws show as possible for `30622925` and candidate for `31308581`. The viewer CSV keeps the part status in `oe_manufacturer_status` and each number’s status in `reference_status`. Compare the model CSV with the same build of the viewer. The release files on v2.0.0 retain the earlier catalog.

### Wheel speed comparison

Run `build/p2_wheel_speed before/vehicle.glb config/wheels.json wheel-check` separately from CTest. Supply a matching earlier stock GLB with four uprights and no wheel speed sensors or screws. Use an empty output directory. The [test](../tests/wheel_speed.cpp) compares four revised uprights, four sensors and four screws in GLB and STL. A nominal M5 gauge cleared all four sensor seats by about 0.174 mm at the upright. A 0.25 mm lateral shift caused interference. Nominal gauges still hit the adjacent front pinch and rear blade mounts on both versions.

With the sensor fixed, the [recessed guide](../tests/pickup_guide.cpp) clears a straight pull at 7 and 12.4 mm. The screw head reaches the upper bridge at about 12.81 mm at all four corners. A 16 mm pull produces interference. A separate offset path cleared the local sensor and upright in the test. No complete tool or removal path is established. **Explode** moves each sensor and screw together.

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

With STEP, faceted export and Python enabled, `ctest --test-dir build -N` lists 40 default tests. Run them with `ctest --test-dir build -j1 --output-on-failure`. The build with the corrected coupon generator passed the 39 tests selected with `-E '^reference_contract$'`, including 594 assertions in `contact_contract`. The longer `reference_contract` passed 890 assertions in a separate full run. Its executable was byte-identical in both builds. The full run used the earlier coupon generator. The coupon results above come from the corrected build.

The [two optional motion checks](#checks-on-generated-motion) passed separately on the checked stock export before the pickup check began requiring the complete pump set. Supplying both inputs brings the registered count to 42. The [wheel speed comparison](#wheel-speed-comparison) runs outside CTest and needs an earlier model.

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
- The [pickup test](../tests/pickup_motion.cpp) requires all 21 staged records. It checks the four sensor and screw pairs and four fan screws separately from the nine drive pump records. A partial or absent pump set fails. The [fan seat test](../tests/fan_seats.cpp) separately checks the fan path points in the generator. The [viewer](../viewer/spread-path.js) adds `spread_path_mm` to the linear `explode_mm` and `stack_mm` offsets. At 10% **Within assemblies**, the drive pump group adds (0, −25, 0) mm. At 100% it adds (−7, −99, −49) mm. Omitting this correction can move the pump through adjacent parts.

### Viewer checks

Run `node --test viewer/*.test.mjs` for unit tests. The focused source run passed 87 viewer tests. Browser checks need Chrome and the matching generated model. Start the [local stream](../README.md#serve-a-local-copy) for the first set of commands. Use a second terminal at the project root.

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

For the standalone controls run, use `node viewer/controls-check.mjs review-model` on a writable copy. In `reports/controls-check.json`, each viewport recorded 14 downloads on the stock model. The six opening drawings, four cargo drawings, selector drawing, two phone sections and large phone test block each appeared once. The test compares filenames in order against the actions exercised on each page.

Check these paths in both local viewers with desktop and phone input. Keep the hosted site and release downloads separate.

- **Selection.** Search `30622925` in **Diagrams**. Choose `cargo-sill-catch-screw-l` at position 5. Switch to `square20` and back. The badge should stay **Possible match** and **Copy** should keep `30622925`. Repeat with `31308581` and expect **Candidate / variant**. Check [Wiring returns](#wiring-lookup) separately.
- **Charging mat.** Open [Under tray](CABIN.md#charging-tray-controls-and-phone-placement) and check for nine charger parts and seven socket parts. Choose **Charger only** to hide the socket group. The **Wiring** view has its own 12 pieces.
- **Touch.** At 320 × 568, swipe vertically across an **Explode** slider to scroll. Drag sideways to move the slider. Set both sliders to 100% and tap the front wheel center cap. Check the fit warning in the wheel panel when the footer is hidden.
- **Framing.** Isolate `front-wheels-front-valve-core-l` with **Part only**. Cycle all four wheel setups at widths of 320, 390 and 1,440 pixels. Check that the same core stays selected, keeps its viewing angle and clears the overlaid controls before pressing F. Change drawers and resize. After manual zooming, use **Fit part** to recover the view.

### Slicing

For a separate slicing simulation, set `PRUSA_SLICER` to the PrusaSlicer executable and run `sh tools/slice-check.sh "$PRUSA_SLICER" review-model/print/factory20-1to24.3mf`. Use the single display solid. The script checks for one part and generated layers. It sends no job to a printer.
