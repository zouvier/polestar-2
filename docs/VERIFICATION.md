# V2 verification record

The [online viewer](https://zouvier.github.io/polestar-2/) and [downloads](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0) describe an independent reconstruction. All checks below compare digital representations. Physical interfaces and safe fit require measurements on the actual vehicle.

## Parking sensor harnesses

The stock assembly gains 41 parts, 30 at the front and 11 at the rear. Four existing lower front sensor faces now have sockets behind them. The socket barrels sit in bores cut through the inner carriers or the corner rings and fog bezels. The corner seat and its native STEP bezel use the same bore axis. The additional leads, plugs and supports are modeled as separate meshes. The original v2.0.0 downloads are unchanged.

[SJ 1001860P, PDF p. 95](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=95) (printed 94/146, 4J1 Parking Assistance FAP) shows the optional PAS_3_G3 layout. Each bumper has two inner, two outer and two side sensors. The four lower front device links select the individual faces. The other eight show one face each as a group example. The labels `Front_Bumper` and `Rear_Bumper` identify harness groups with 34 and 23 related parts. The controller 4/184 and connections 94/512 (body) and 94/541 (floor) have no 3D links. The rear cap marks the end of the estimated branch. The diagram gives no coordinates for it.

The [front](https://sweden-parts.pl/schemat/wiazka-przewodow-zderzak-przedni-p-033103703300-30900c8af8a3ebf06) and [rear](https://sweden-parts.pl/schemat/wiazka-przewodow-zderzak-tylny-p-033103706200-20900c8af8a3ec277) harness drawings (GR-473410 and GR-474394) each identify the complete harness at position 1. The 11 front and nine rear numbers remain separate alternatives. The [front](https://sweden-parts.pl/schemat/wspomaganie-parkowania-przod-p-033103608000-10900c8af88f062ce) and [rear](https://sweden-parts.pl/schemat/wspomaganie-parkowania-tyl-p-033103606600-10900c8af88f062cf) sensor drawings (GR-472677 and GR-472678) guide placement and outlet orientation. Only the front side pair and six rear plugs carry the [candidate housing reference 31682642](https://sweden-parts.pl/schemat/obudowy-i-zaciski-7-1-8-999-p-033103703144-20900c8af89176fd6). The four lower front plugs remain unidentified.

Routes, junctions, clips, socket shapes and hole sizes are estimates. The drawings do not establish fitted equipment, pin assignments, splice positions or the location of either vehicle connection. Use these shapes for orientation only. Check real interfaces and tolerances separately before printing any prototype.

Run `python tools/parking-check.py review-model` on a generated set. The check probes each of the four front seats at 32 angles, checks the six rear sensor stacks and measures gaps at 59 harness interfaces. In `reports/parking-check.json` the lower front depths are signed distances in millimeters from the model datum along the outward axis. A positive gap in this static model cannot establish clip retention or service clearance.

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

| Wheel setup | Distinct numbers | Components | Drawing and number pairs | Links across pairs | Drawing, position and number combinations | Buttons |
|---|---:|---:|---:|---:|---:|---:|
| `factory20` | 593 | 1,094 | 631 | 1,219 | 651 | 1,231 |
| `square20`, `study19` or `study21` (each) | 587 | 1,058 | 625 | 1,183 | 645 | 1,195 |

Each link counts an ID once per drawing and number. Buttons count each position separately. The linked combinations cover 655 original rows on the factory wheels and 649 on each other setup. Repeated rows at the same position share a search result.

In `assemblies.json`, `targets[position][number]` lists the approved stock IDs for the US left-hand-drive Performance model. Use `[]` to withhold a direct match at an eligible position. A repeated claim, location reference or exact documented number on a variant drawing needs an explicit list. Keep alternative markets, unverified assembly children and unsupported uses outside the list.

To repeat the same ID and number, also list each approved position string in `shared[number]` on its drawing. Examples include a shared brake detail and both halves of a whole emblem. Each participating position needs its own nonempty target list and the same reference must cite each drawing. A variant also requires the exact documented number and a matching approval on an assembly drawing. A citation alone cannot expand that list. Validation checks these constraints. Reviewing the drawing is still necessary to identify the right component.

Use `links(table, value, position)` for buttons. Omitting the position returns their union. Reverse entries retain `hit` for numbers and `positionHits` for precise highlights, including after showing all positions.

The possible 30622725 carrier reference covers only the window regulator drawing. Position 5 has 13 modeled bolts per front door and position 13 has 12 per rear door. These are model counts. The head style and lengths differ. The specification and strength grade need verification. The inserts, drive screws, guide screws, battery and charging cable hardware stay separate.

Check the index with `node --test viewer/*.test.mjs`. Run `node viewer/assembly-check.mjs http://127.0.0.1:8000/ review-model` against the matching streamed build, or pass the file URL of its standalone document instead of the HTTP URL. The browser check covers desktop and phone, a left glass run and its return path, the shared tow-eye cap in both directions, a shared fastener, a complete bumper harness, an unavailable location, option groups, copying and reuse of loaded geometry. The checker blocks requests to external hosts.

Use `node viewer/assembly-selection-check.mjs http://127.0.0.1:8000/` to check the selected number, its confidence and the return to the same position. Only the streamed test simulates a failed load and retry. Use a file URL for the offline checks.

## Wiring lookup

The [drawing list](../config/wiring.json) uses PDF page numbers for links and preserves printed sheet numbers for search. The [fuse cross-reference](../config/fuse-links.json) lists the two distribution diagrams separately. The US manual remains the source for ratings. The 60 system drawings contain 246 rows with 159 distinct keys. The 64 context rows have no model links. A device can appear on several drawings. A 3D link may identify a component or its larger assembly. See [SJ 1001860P, p. 1](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=1) for the limits of the interim diagrams.

Run `node --test viewer/*.test.mjs` and `node viewer/wiring-check.mjs http://127.0.0.1:8000/ review-model` against a local build. For the standalone viewer, replace the URL with the file URL of `Open model.html`. The browser checks verify PDF targets, search, selection and return navigation. They do not validate installed wiring, pinouts or repair procedures.

### Center tunnel harness

The assembly adds 12 fixed meshes at full scale in millimeters. Three plugs and leads meet the modeled front sockets. Two blank ends stop before the rear equipment. One sleeve and three clips illustrate the route inside the console. The lead shapes stay fixed as the seats and console controls move. The native STEP set and v2.0.0 downloads omit these meshes.

[Sweden Parts GR-474462](https://sweden-parts.pl/schemat/wiazka-przewodow-tunel-p-033103705300-20900c8af8a3ec271) lists four complete harnesses at position 1. The K902, NN and PD codes and chassis ranges leave the choice open. No individual piece inherits a harness number. The sleeve and three clips have assembly links only. View all 12 pieces in **Cabin → Charging mat → Wiring**.

For the US MY24 left-hand-drive dual motor model, **Wiring** links each estimated branch to the following V331 or BEV group in SJ 1001860P. The numbers are PDF pages.

| Console group | Device | Pages | Model limit |
| --- | --- | --- | --- |
| Wireless charger | 4/312 | [117](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=117), 38 | Optional INCHARGE. The plug and lead illustrate the charger header. Front USB is separate. |
| Center switches | 4/222 | [101](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=101), 94, 137 | The plug and lead illustrate one switch group. The 4/222.1 variant is excluded. |
| Selector | 4/197 | [90](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=90), 39 | Page 38 repeats this ID on a different powertrain. It supplies no selector link here. |
| Rear USB | 17/60.2 | [117](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=117) | The tail stops short of the case. The visible USB outlets face the user. |
| Rear heat switches | 4/170 | [105](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=105), 38 | Optional RSHEAT. The tail stops short of the panel. The controller and pads have no model links. |

Neither rear group has a modeled harness socket. The instrument panel connection 94/406 and body connection 94/411 remain drawing references with no known location. A shared sleeve does not establish a shared circuit. Routing, clip placement, connector fit, pin assignments, wire colors and installed equipment remain unverified.

Run `python tools/console-loom-check.py review-model` on a generated set. The check measures the three plug seats, lead ends, clip gaps and rear setbacks. It compares the exported STLs with the GLB and checks the space swept by nearby controls and seats. It also tests deliberate offsets that should cause interference. See `reports/console-loom-check.json` for the model gaps. The test excludes flex, clip retention, lifting a still-connected charger and the [unmodeled alarm sensor](CABIN.md).

## Part number lookup

The [MY24 E400V36 catalogue](https://sweden-parts.pl/schematy/polestar-2/?rok=2024&silnik=E400V36) is an index of possible applications. Equipment, market and production changes matter even within this selection. Each result links to its own evidence. A drawing that identifies a complete unit does not prove the number of a smaller piece.

On factory20, the 5,433 component IDs include 2 documented matches, 368 candidates and 740 possible matches. The remaining 4,323 have no applicable OE or manufacturer match. Kits and separate references stay outside that count. Across the catalogue, 3,005 distinct normalized strings include alternate spellings and non-OE identifiers.

`viewer/stream-check.mjs` compares the records and confidence level against every exported factory component and checks aliases and wheel choices. By default, each part takes the strongest applicable OE or manufacturer status. An exact OE or manufacturer search uses the selected number’s status for the badge and filter. Both sill screws show as possible for `30622925` and candidate for `31308581`. The viewer CSV keeps the part status in `oe_manufacturer_status` and each number’s status in `reference_status`. Compare the model CSV with the same build of the viewer. The release files on v2.0.0 retain the earlier catalogue.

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

The full verification script exercises additional CAD checks if STEP was enabled. Keep the output of a rebuild separate from downloaded samples. Regenerated CAD headers and compressed files may contain different timestamps. Use the checksums attached to the release to verify downloaded bytes.
