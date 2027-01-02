# V2 verification record

Use this guide with a [local build](../README.md#generate-the-viewer-and-verify-the-set) or the [v2.2.0 candidate files](../README.md#pick-a-file). The [hosted viewer](https://zouvier.github.io/polestar-2/) can run a different revision. The checks below describe specific digital files. They establish no manufacturing tolerance, printability, operation or physical fit. See [v2.1.0](#v210-stock-assembly) and [v2.0.0](#v200-stock-assembly) for earlier geometry.

[Print and CAD](#stock-assembly-and-display-print) · [Motion limits](#clearance-and-movement-limits) · [Sections and openings](#seams-and-roof-openings) · [Related units](#related-assembly-views) · [Parking looms](#parking-sensor-harnesses) · [Wiring](#wiring-lookup) · [Catalog](#part-number-lookup) · [Repeat the checks](#repeating-checks)

## Stock assembly and display print

The US MY24 left-hand-drive model uses `factory20` wheels, Magnesium paint and Zinc Nappa seats. Both front seats park at 55% of their travel. The project team built the [exterior](THIRD-PARTY.md#project-exterior). The hosted and offline viewers and the parked GLB use the same [descriptor](../viewer/project-exterior/exterior.json) and four packed blocks. The reference for that shape is [the assembled Pages model](https://github.com/zouvier/polestar-2/commit/6f20636a72d8b117e60e11b8314cae4fd26c8a54).

**5,634 component IDs in 129 assemblies** resolve to 5,396 separately modeled pieces and 238 references to larger surfaces. For example, `front-bumper-front-flank-sensor-ring-r` shares the surface of `front-bumper-front-flank-sensor-face-r`. The ring retains its own catalog entry. In **Parts**, look for **Surface owner**. Use that owner for dimensions, isolation, probes and exports.

| File | How to read it |
| --- | --- |
| `vehicle.glb` | The parked car has 18,656,144 triangles in 5,534 primitives. A component can use several materials. Transparent glass requires `KHR_materials_transmission`. The GLB stores a static appearance. Lamp playback, controls and interactive paint changes belong to the viewer. |
| `project-map.json` | `parts[id].owners` names the geometry owner. `surfaces` links pieces to GLB primitives. Count each surface once. Use world coordinates and apply the node transform once. |
| `layers/` | Combine the exterior and cabin GLBs with just one wheel layer. The archive also includes trim textures, `base-envelope-mm.stl`, motion, playback and wheel reports. |
| `parts/parts.csv` and `reports/parts.json` | Join by `component_id`. The 5,396 solids include 3,553 unchanged, 1,510 translated, 102 fitted and 231 exterior pieces. The 238 remaining rows have `individual_stl` false and a `shared_owner`. Counting their parents again duplicates geometry. |
| `parts/P2-assembled-mm.3mf` | The stock assembly groups 5,396 solid meshes in 129 assemblies. Their 19,179,594 triangles include estimated backing and edge returns. Keep their installed positions. Mesh `partnumber` is the model ID. |
| `parts/stl/` and `parts/wheels/` | 5,396 stock STLs plus 244 for each alternative wheel set. Replace the entire 248-piece stock wheel and brake group with one alternative. That leaves 5,392 solids and 5,630 catalog IDs. |
| `print/factory20-1to24.3mf` | One filled display solid, 903,680 triangles, 192.426 × 80.346 × 60.070 mm at 100%. The wheels are fixed. Recesses, hubs and mirror supports are simplified. There are no moving parts or textures. The full-size counterpart is `print/factory20-full-mm.3mf`. See `reports/prints.json` for all four setups. |

The parked [model dimensions](SOURCES.md#body-and-cabin) differ from the published references. Keep the vehicle at 1:1 with the nominal front plane at X = 0, including the portion ahead of that plane. The [coordinate guide](MEASUREMENT.md#coordinate-contract) covers GLB conversion.

### Two bench checks at full size

- **Compare the contour.** The [four right-side gauges](MEASUREMENT.md#read-the-gauge-offsets) follow the installed door and hood surfaces. The two crease strips end below steep returns. The [left door crops](MEASUREMENT.md#compare-the-left-door-edges) have a minimum 3D separation of about 2.209 mm in their common frame. Keep the pieces together.
- **Compare contact surfaces.** The [paired coupons](MEASUREMENT.md#compare-a-pair-of-printed-surfaces) use 180 × 180 mm crops with zero designed gap. The door coupon uses the visible envelope of the installed solid. Its grid uses just the exposed sheet. Each grid uses a 2 mm pitch. Inspect `deviation.json` for the approximation error.

The [sample checks](../tools/project_profiles_test.py) compare the model, installed panels and samples. A full build includes four gauge STEPs and two open grid surfaces. These are separate from the vehicle products below.

### Native CAD and component meshes

The [five installed STEP sets](../tools/project_step.md) contain **132 unique products**. Load `cad/hood-assembly-119.step` (119) and `cad/carpet-and-pins.step` (13) for all of them. To inspect hardware separately, choose `cad/bonnet-locks.step` (52), `cad/hood-linkage.step` (56) or `cad/floor-pins.step` (12). These 120 occurrences repeat products in the parents. Use `reports/project-step.json` for membership and placement.

The hood has 12,240 facets from the installed solid, including the estimated returns. The other 131 products use native CAD with installed transforms. STEP colors omit the viewer’s lighting and texture effects. Use the GLB or 3MF for the whole vehicle. A preview has no STEP files.

### Clearance and movement limits

Solids can overlap. **Explode** is a display aid. Neither the parked assembly nor a sampled path establishes tool access, retention, safe removal or clearance during every combination of motions. Use the [structure notes](STRUCTURE.md#mounting-holes-and-fasteners) for design assumptions.

**Door motion.** The fixed test cube clears the left front door at both endpoints. The guard found shared volume with `panels-front-door-l` at **29.3125°**. The check establishes overlap at that angle. First contact can occur earlier. The `door-clear` example uses a second cube. The main `review.glb` shows an endpoint. Use `guard/review.glb` under `references/door-sweep/` for the overlap. Inspect `reports/tests/door-sweep.json` and the corresponding `references/door-sweep/clearance.json` or `references/door-clear/clearance.json`. To repeat the first test on a working set, use a fresh destination.

```sh
build/p2 clearance --bundle review-model --file review-model/references/door-sweep.stl \
  --sweep front-door-l --intervals 1 --guard 0 --within 3 --out trial-sweep
```

The guard checks one specified motion. An unresolved interval gives no clearance result. The two [phone studies](CABIN.md#printing-a-control) use straight translations. Both [cargo test boxes](CABIN.md#cargo-floor-section) intersect the closed liftback. Treat each result as specific to its test shape and pose.

### Seams and roof openings

Use `dimensions.pdf` with `reports/dimensions.json`. The reference pack includes 25 assembled DXF sections, 21 envelope sections and two right-side stock wheel sections. Visible skins can produce open cuts. Sections through closed STL solids can also show the estimated back faces.

For the four doors, hood and liftback, `build/p2 reach --bundle review-model --out openings` copies the six DXFs and `index.json` from `references/openings/`. The outlines are convex projections sampled every 0.1° with windows up and mirrors extended. They fill voids. `SAMPLED_HULL` combines the sampled positions. No bound between samples or real hinge location is established.

**Roof carriers.** In `references/roof-carrier-study.json`, the modeled inserts sit 13 mm higher and 28 mm farther outboard than the support web construction points. The study preserves both locations. Alignment is unverified. Never use either as a drilling pattern. The UK towbar drawings under `references/uk-towbar/` use local dimensions and supply no US mounting coordinates.

For historic comparisons only, see the [door and lamp](#door-trim-and-lamp-revision) and [windshield](#windshield-trim-revision) studies. Their gauges, hidden folds and sight lines describe earlier shapes.

## Parking sensor harnesses

Open **Parts → Wiring** and search `95`. [SJ 1001860P, PDF page 95](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=95), printed 94/146, shows the optional PAS_3_G3 layout. The 80 model links cover 12 sensor faces and 68 related parts. Each button selects a catalog ID. A shared detail shows its parent surface. Use **Results** to return to the drawing.

| Search in Wiring | Links | What to look for |
| --- | ---: | --- |
| `Front_Bumper` | 36 | Follow the crossover to the takeoff and short bumper lead. |
| `94/512` | 5 | The bumper shell meets the socket on the left extension. The group also includes the holder, guide and body lead. The lead stops ahead of the beam foot. |
| `Rear_Bumper` | 23 | Follow the bridge to the takeoff and tail. **Rear parking harness tail cap** is the bumper plug. |
| `94/541` | 4 | Floor side only. The socket sits in a grommet. The branch ends just below its edge clip. See the [floor section](CABIN.md#cargo-floor-section). |
| `4/184` | 0 | The controller appears on the drawing. Both onward routes are unknown. |

The journal labels both runs toward the controller **Body**. The [inline connector list](https://sweden-parts.pl/schemat/obudowy-i-zaciski-94-1-94-799-p-033103703144-40900c8af89177013) identifies the rear floor junction. Both left-side locations and the [mounts](STRUCTURE.md#mounting-holes-and-fasteners) are estimates. The installed side, option, pin assignments and routes remain unknown.

**Sensor faces.** Each pair below lists left then right. The four lower front entries have individual wiring links. For example, `front-bumper-corner-sensor-r` shares its geometry with `front-bumper-corner-optic-surround-r`. The other eight entries carry **3D group only** and show one example ID.

| Sensor position | Front | Rear |
| --- | --- | --- |
| Inner | `7/349`, `7/351` | `7/345`, `7/347` |
| Outer | `7/348`, `7/350` | `7/344`, `7/346` |
| Side | `7/352`, `7/353` | `7/354`, `7/355` |

**Part numbers.** At position 1 the [front harness](https://sweden-parts.pl/schemat/wiazka-przewodow-zderzak-przedni-p-033103703300-30900c8af8a3ebf06) has 11 alternatives and the [rear harness](https://sweden-parts.pl/schemat/wiazka-przewodow-zderzak-tylny-p-033103706200-20900c8af8a3ec277) has nine. These numbers describe complete looms. The [floor harness](https://sweden-parts.pl/schemat/wiazka-przewodow-sekcja-podlogowa-p-033103755700-10900c8af89f34ade) reference `32316013` is a possible C101 left-hand-drive match. The exact loom depends on the vehicle specification.

`31409362` and `31409361` for `94/512` appear only in **Diagrams**. `31344077` and `31344076` for `94/541` are possible entries in **Kits & units**. None is assigned to either connector half. The [candidate housing number 31682642](https://sweden-parts.pl/schemat/obudowy-i-zaciski-7-1-8-999-p-033103703144-20900c8af89176fd6) links only to the two [front side sensor plugs](https://sweden-parts.pl/schemat/wspomaganie-parkowania-przod-p-033103608000-10900c8af88f062ce) and six [rear sensor plugs](https://sweden-parts.pl/schemat/wspomaganie-parkowania-tyl-p-033103606600-10900c8af88f062cf). The four lower front plugs remain unidentified.

On the open-grille variant drawing, position 32 lists `31690333` (left) and `31690334` (right). In **Parts**, these possible retainers now point to the front side sensor sleeves. The cable saddles and sensor bodies have no individual number. Position 22 lists fog covers `31663680` and `31663681` for JT02. In **Diagrams** these positions give context only. Check the bumper version and finish.

In **Parts**, search `Rear side FB02 VP07 through chassis 25261` for `32327111`. Try `Rear side FB02 VP07 from chassis 25262` for `32271066`. The first title also mentions VP09. Read the full conditions for the rear side position. Both entries describe a sensor unit. The search recognizes listed option combinations and explicit breakpoints. It cannot resolve an arbitrary chassis or VIN.

**Explode** illustrates the routes without cable flex. A part can pass through a neighbor. The earlier [rear junction test](../tests/rear_parking_transition.cpp) checked mating shells, grommet and clip on the procedural geometry. Those tests establish no retention or sealing on the installed exterior.

## Door trim and lamp revision

At this earlier revision the [panel joints](PANEL-JOINTS.md) preserved all 5,380 stock component IDs and the existing motion tracks. That GLB had 23,545,030 triangles and SHA-256 `06e5be640b73a67ea288a9ea0cbb69c50b071bbcf443bddff6761b5e5db164a1`. Compared with the windshield revision, 25 parts changed shape and six more changed only in baked shading.

- All seven GLBs passed validation without errors or warnings. The offline viewer reproduced all 6,112 component STLs byte for byte across the cabin, exterior and four wheel sets.
- The installed stock check considered 14,469,510 pairs and performed 37,313 solid intersection tests. It found no intersections. The three alternative wheel checks also reported none.
- Section checks cover both sides of the car. Additional motion samples checked the changed parts against the doors, hood, liftback and charge flap. Sampling cannot establish continuous clearance or real-world tolerances.
- That preview used 1,553 reduced meshes. Its seam and decal checks apply only to that revision.

The current README shows the assembled viewer in Space. Magnesium is the default.

## Windshield trim revision

The earlier [windshield update](PILLARS.md) preserved all 5,380 stock component IDs. That GLB had 23,521,526 triangles and SHA-256 `970aaffc12c962723299202e1b473fa0963832e43017f3386163e0016fbefc20`. The validator reported zero errors and warnings for the vehicle, exterior, cabin and all four wheel layers.

Keep the [model-use notice](MODEL-USE.txt) with any permitted copies. Import or re-export tools can discard metadata.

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

Each link counts an ID once per drawing and number. Buttons count each position separately. Repeated rows at the same position share a search result. Of 1,136 stock IDs with individual references, 16 lack a direct drawing link. At [position 17 on each power seat base](CABIN.md#how-the-rails-were-reconstructed), `32260827` links only to the tray on that side.

In `assemblies.json`, `targets[position][number]` lists the approved stock IDs for the US left-hand-drive Performance model. Use `[]` to withhold a direct match at an eligible position. A repeated claim, location reference or exact documented number on a variant drawing needs an explicit list. Keep alternative markets, unverified assembly children and unsupported uses outside the list.

To repeat the same ID and number, also list each approved position string in `shared[number]` on its drawing. Examples include a shared brake detail and both halves of a whole emblem. Each participating position needs its own nonempty target list and the same reference must cite each drawing. A variant also requires the exact documented number and a matching approval on an assembly drawing. A citation alone cannot expand that list. Validation checks these constraints. Reviewing the drawing is still necessary to identify the right component.

Use `links(table, value, position)` for buttons. Omitting the position returns their union. Reverse entries retain `hit` for numbers and `positionHits` for precise highlights, including after showing all positions.

The possible 30622725 carrier reference covers only the window regulator drawing. Position 5 has 13 modeled bolts per front door and position 13 has 12 per rear door. These are model counts. The head style and lengths differ. The specification and strength grade need verification. The inserts, drive screws, guide screws, battery and charging cable hardware stay separate.

Use the [viewer checks](#viewer-checks) to compare selection, focus, retry and return navigation in both forms.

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

The earlier [framing check](../viewer/unit-framing-check.mjs) compared rendered bounds and control positions. Recheck the current geometry at desktop and phone widths.

To inspect the whole model again, choose **Related model ×**. Check the individual part and drawing position before copying a number.

## Wiring lookup

The [drawing list](../config/wiring.json) links by PDF page and preserves printed sheet numbers for search. [SJ 1001860P, p. 1](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=1) is an interim US and Canadian MY24 reference from structure week 202317. It spans several configurations and can contain errors or omissions. Use the [US manual references](../config/fuses.json) for ratings. The two [fuse distribution drawings](../config/fuse-links.json) are counted separately.

The 60 system drawings contain 257 device rows with 166 distinct keys. The 46 individual rows each link to one catalog ID. The 145 group rows provide 319 links. The remaining 66 rows have no 3D link. The 365 links reach 286 distinct IDs. Of these, 36 have an individual link and 250 appear only in groups. See [page 95](#parking-sensor-harnesses) for both parking looms.

Check drawing links against the local index and verify return navigation in both viewer forms. A model link cannot validate equipment, wiring, pinouts or repair procedures.

**Returning after a wheel change.** Search `centre-console-loom`. Pages 38 and 105 both list the rear switch tail under `4/170`. Select it on page 105 and change wheels. **Parts → Results** should restore focus to that same row on page 105. Repeat in the stream and the standalone file.

### 12 V battery ground cable

Search **Parts** for `negative battery cable`, `earth lead` or `3235-9834`. Expand the candidate and choose **Ground cable · Diagram position 1**. Repeat from the **12 V battery** guide. Check that **Back** restores the same search, focus and scroll position on desktop and phone.

The [MY24 E400V36 1EDT AWD parts drawing](https://sweden-parts.pl/schemat/przewod-akumulatora-p-033103703000-20900c8af8a47fab8) lists `32359834` at position 1. Show all numbers to compare the monitor at 4 and fuse box at 7. The [Volvo dealer listing](https://www.volvocarsoempartsdirect.com/oem-parts/volvo-2024-2025-volvo-battery-cable-32359834) identifies a negative cable for the XC40 Recharge. The [Polestar 2 donor listing](https://www.nvb.biz/product?pid=2024+Polestar+2+Negative+Battery+Cable&sku=7045) gives the same number, but describes a right-hand-drive E400V26 built in 2023 under a 2024 title. These sources support a candidate only. US Performance fit, interchange, dimensions and routing remain unknown.

The CSV should contain one reference-only row with no component ID. The nearby shroud and bin keep their own IDs. The drawing gives the cable no 3D selection, Wiring device ID or fuse slot.

### 12 V battery monitoring sensor

In **Wiring**, search `4/221`, `BMS` or `battery monitoring sensor`. SJ 1001860P shows this device on [PDF page 15](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=15) (sheet 14/146) and [PDF page 38](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=38) (sheet 38/146). Both rows are drawing references only. The shared CMA journal gives no verified fit, location, wiring path, pinout or fuse assignment for this car.

In **Parts**, search `12 V BMS` or `4/221`. Position 4 on the [12 V cables drawing](https://sweden-parts.pl/schemat/przewod-akumulatora-p-033103703000-20900c8af8a47fab8) has three separate [catalog references](../config/part-numbers.json). Search each number to check its own evidence. The journal does not identify which variant is installed.

| Reference | Catalog status | MY24 E400V36 chassis listing |
| --- | --- | --- |
| `31652054` · [Negative terminal with monitor](https://www.skandix.de/en/spare-parts/electrics/battery/battery-pole-lock-negative-pole-with-bms/1095693/) | Candidate | Through 310000 |
| `32412660` · Monitoring sensor | Possible match | 310001–317729 |
| `32301076` · Monitoring sensor | Possible match | From 317730 |

Open any of the three references or the **12 V battery** guide. Choose **12 V BMS · Wiring 4/221**, then **Back**. Check the restored button focus, scroll position and open row on desktop and phone. The sensor has no 3D link. The traction pack and alarm sounder are separate.

### 12 V battery fuse box

Search **Parts** for `15 / 42`, `BFB` or `32359043`. Expand the candidate and choose **Battery fuse box · Wiring 15/42**. Check the shared BEV drawings on PDF pages [15](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=15), [67](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=67) and [68](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=68), printed 14/146, 63/146 and 68/146 respectively. **Back** should restore focus and scroll to the same button. Repeat from the **12 V battery** guide.

The [left-hand-drive overview in SJ 1001860P](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=3), printed 2/146, labels `15/42` as **BFB**. This overview gives no dimensions or OE assignment. The [MY24 E400V36 1EDT AWD cable drawing](../config/part-numbers.json#L674) lists the box at position 7 and a separate cover at 6. The [2022 donor listings](../config/part-numbers.json#L424-L425) support the candidate. The cover, connector housing and older donor block have no shortcut. US fit and interchange remain unknown. The shroud and bin mark the area only. No 3D part, wiring path, pin assignment or service procedure follows from this match.

Keep `15/42.1` separate. Pages 10 and 92 show only that suffix. The 80 assigned manual slots remain with the under-hood EJB `15/49` and glove box CJB `15/50`. The drawing positions give no fuse slots or ratings for `15/42`.

### Rear lamp leads

In **Wiring**, use the V331 groups in [the SJ index](../config/wiring.json). PDF page 38 is printed 38/146. PDF page 129 is printed 128/146. The four leads have six group links. The page 129 links exclude the V317 lid lamps and rear fog alternatives.

| Left / right | PDF page | What moves |
| --- | --- | --- |
| `10/314` / `10/315` | 38 and 129 | Each [lead jacket](../src/body_lamp_lead.hpp) stays with its outer lamp in **Rear lamp L** or **Rear lamp R**. |
| `10/415` / `10/417` | 129 only | The [upper leads](../src/lid_lamp_lead.hpp) move with **Liftback**. Each stops under its lamp, short of the lower bar (`10/416`). |

Twin bands mark each cut end. **Both ends of all four leads are unassigned.** The routes are estimates. There is no modeled connection across the hinge. The leads have no pin assignments or fuse links. Wiring continuity remains unverified. The plate light group `10/3` links the cassette and lens IDs. Both share `rear-bumper-plate-carrier`.

The earlier [seat test](../tests/lamp_seats.cpp) covered the original jackets and outlets. The installed leads have moved. Recheck their surroundings before drawing any conclusions about gaps, sealing or cable flex.

### Wheel speed and door locks

[SJ 1001860P, PDF page 67](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=67), printed 63/146, identifies the [wheel speed sensors](STRUCTURE.md#wheel-speed-sensors). The front pair is `7/31` left and `7/32` right. The rear pair is `7/56` left and `7/57` right. Each link selects one sensor. Neither the screw nor the local plug and lead section has a device link. Two bands mark the cut. No encoder or onward harness is modeled. The shared BEV/V317 drawing gives no mounting coordinates. Applicability to V331, the rear variant and pin assignments remain unverified.

Each lock motor entry shows the case, socket and plug as a group. See [108](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=108) for right front `6/55`, [109](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=109) for right rear `6/56` and [110](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=110) (printed 107/146) for left front `6/36` and left rear `6/57`. On pages 108 and [136](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=136), `3/82` shows the two right front switch keys. Page 136 covers illumination. These links identify no individual motor or LED. Double locking, child locks, routing and pin assignments depend on equipment or remain unknown.

Each [door lock lead](STRUCTURE.md#striker-latch-and-release) meets a short jacket at the carrier opening. Three saddles support each jacket. These parts move with the door and have no device links. The jacket ends before the hinge. No body connection or pin assignment is modeled.

### Rear door lights

Search **Wiring** for `10/243` on [PDF page 135](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=135), printed 134/146, or `10/244` on [PDF page 136](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=136), printed 135/146. The links select the left and right rear opener lights respectively. The rear pocket lights on those drawings use `10/311` and `10/312`.

The [interior lighting drawing](https://sweden-parts.pl/schemat/oswietlenie-wewnetrzne-p-033103504100-20900c8af8a449d06) lists possible PD03 lamp bodies `32289275` at item 7 and `32289276` at item 8. The model links only the rear openers. Item 10, `32289274`, points to four existing pocket lenses as locations for possible lamp bodies. Individual lens numbers remain unknown. The V331 ILLMID wiring examples do not establish PD03 equivalence, fitted equipment, connector type or pin assignments.

### Center tunnel harness

The stock assembly includes 12 fixed loom meshes at full scale in millimeters. Three plugs enter the modeled front sockets. Two blank ends stop before the rear equipment. One sleeve and three clips illustrate the route inside the console. The lead shapes stay fixed as the seats and console controls move. Use the component meshes for this comparison.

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

| Earlier procedural study | Measured on that geometry only |
| --- | --- |
| Front charger, switch bank and selector | The plugs enter their sockets by 4.53, 4.95 and 1.58 mm respectively. Nearest plug-to-socket gaps round to 0.36, 0.44 and 0.43 mm. |
| Rear USB case and heater switch panel | Both tails are capped. They stop 5.00 and 7.50 mm short along their axes. The closest gaps to the housings are 5.00 and 4.99 mm. |

The earlier [loom check](../tools/console-loom-check.py) covered 210 nearby pairs, 12 STLs, eight lead seats, three supports and 15 local sweeps. The figures above describe the fixed loom and nearby housings only.

An earlier motion study compared the 12 fixed loom pieces with the 1,675 moving parts in that build. Across 20,100 distinct pairs, it found no overlap or minor contact in 1,746,396 samples away from rest. This result excludes later additions and leaves contact between samples unresolved.

For the installed model, use **Cabin → Charging mat → Wiring**. Raise the armrest and check that the sleeve stays in place. The model omits cable flex, clip retention and the [alarm sensor](CABIN.md#console-cross-checks).

## Part number lookup

The [MY24 E400V36 catalog](https://sweden-parts.pl/schematy/polestar-2/?rok=2024&silnik=E400V36) is an index of possible applications. Equipment, market and production changes matter even within this selection. Each result links to its own evidence. A drawing that identifies a complete unit does not prove the number of a smaller piece.

The [source catalog](../config/part-numbers.json) has 560 component groups, 58 kits and 2,167 separate entries. The 3,021 reference records contain 3,005 distinct normalized codes. Three aliases supply alternate spellings. On factory wheels, **Part numbers** combines 1,136 referenced parts and 2,225 other entries for 3,361 results.

Each alternative wheel set has 1,100 referenced parts and 3,325 unfiltered **Part numbers** results. Use the [CSV generator](../viewer/part-numbers.js) for the selected setup. The two documented stock references are windshield `31688222` and right front tow-eye cap `39795011`. Even a documented number leaves physical fit unverified.

Count each `component_id` once for coverage. On stock wheels, 111 IDs have multiple references. The viewer CSV gives each reference its own row and keeps a row for each unidentified ID. Its 5,782 component rows, 66 kit rows (47 service and 19 optional) and 2,279 separate rows total 8,127 excluding the header. The installed `parts/parts.csv` groups numbers by component in 5,634 rows. Every fit flag remains `false`.

The [front side sensor references](#parking-sensor-harnesses) moved from the saddles to the sleeves. The [assembly views](#related-assembly-views) add no references to individual pieces.

The [tank alternatives](STRUCTURE.md#coolant-tank-and-pumps) give one ID two candidate references. A shared 50 W pump brace has two applications.

| Wheel setup | IDs | Documented | Candidate | Possible | Unidentified | Viewer CSV data rows |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `factory20` | 5,634 | 2 | 381 | 753 | 4,498 | 8,127 |
| `square20`, `study19` or `study21` (each) | 5,630 | 2 | 345 | 753 | 4,530 | 8,111 |

Each alternate removes four acoustic strips and substitutes four study rims. Another 32 IDs stay in the model and lose their factory references. Compare the selected wheel setup as well as the ID before reusing a number.

By default, each part takes the strongest applicable OE or manufacturer status. An exact OE or manufacturer search uses the selected number’s status for the badge and filter. Both sill screws show as possible for `30622925` and candidate for `31308581`. The viewer CSV keeps the part status in `oe_manufacturer_status` and each number’s status in `reference_status`. Compare the model CSV with the same build of the viewer.

### Wheel speed comparison

**Earlier native study.** This [comparison](../tests/wheel_speed.cpp) covers four revised uprights, four sensors and four screws in GLB and STL. Its two-piece travel study excludes the four plug and lead sections. A nominal M5 gauge cleared all four sensor seats by about 0.174 mm at the upright. A 0.25 mm lateral shift caused interference. Nominal gauges still hit the adjacent front pinch and rear blade mounts on both versions.

On the preceding stock STLs, a separate check sampled 96 angles at three depths in each upright and sensor eye. The smallest radial gap was about 0.246 mm around the modeled shank and 0.174 mm around a nominal 5 mm gauge. A 0.25 mm lateral shift of the gauge produced interference at all three upright depths at each corner.

In that procedural model’s [guide test](../tests/pickup_guide.cpp) the screw clears 12.4 mm of straight travel with the sensor fixed. Its head reaches the bridge at about 12.81 mm on all four corners. A 16 mm pull produces interference. The offset path clears the local sensor, upright and plug. **Explode** moves each sensor, screw and plug together. These checks leave tool access, lead flex and complete removal unresolved.

## v2.1.0 stock assembly

**Historical files only.** The v2.1.0 GLB had 5,634 separate meshes in 129 assemblies and 24,722,272 triangles. Its SHA-256 was `c655f4c2b3ead033107cec8da27b8099461ac891d1cc3c3e781b93c7248acdbd`. The 3MF had 5,634 mesh objects. Its SHA-256 was `1743df7c67c6e9cc9b043f5aa68e91a9a432d446446a59de1b58b3b0ffecffdd`. Its original display solid had 314,244 triangles. The catalog IDs carried forward, but the current exterior, placement and solids differ.

A separate native CAD study reopened 3,514 solids in `cad/vehicle.step`. That study included simplified envelopes and sections. The 54 passing native tests and the 15,868,161 stock pairs screened in the earlier static check belong to that geometry. They give no collision result for the current assembly. Earlier display studies also found crossings, including rear liner flaps meeting the tires after a 24 mm drop.

An earlier 5,572-part seam study measured 244 of 296 stations, with 24 diagnostic and 28 excluded. See the historical [seam gauge](../tools/SEAMS.md), [section method](../tools/SEAM_SECTIONS.md) and [lamp motion study](../tools/CORNER_MOTION.md) for those definitions. Do not transfer gaps or movement limits to the installed exterior.

## v2.0.0 stock assembly

The v2.0.0 stock GLB had 5,380 separate meshes and 23,452,108 triangles. Its SHA-256 digest is `ab5713b8bb25804f03aed2833384660015b87efc712db42a96cae1695e430acf`. The original reference pack included the following records.

| Record | Scope |
| --- | --- |
| `reports/glb-check.json` | The stock GLB, exterior, cabin and four wheel layers each passed the glTF validator with zero errors and warnings. |
| `reports/footwell-check.json` | Fourteen control and legend pairs, 2,034 under-dash probes, four pin locations, 384 radial traces and 336 comparisons to the carpet and pins STEP subset. |
| `reports/dimensions.json` | Dimensions in the generated configuration, including the selected wheel and trim. |
| `reports/parts.json` | Component identities and assembly assignments. |
| `reports/cargo-check.json` | Digital gauges for the cargo model. |

The STEP archive contains selected assemblies. No complete native CAD release, physical print, vehicle fit test, or factory inspection is claimed. The surface samples and accessory checks illustrate the workflow with synthetic data. See [measurement](MEASUREMENT.md) for the registration method.

## Repeating checks

Use a complete checkout and the [build instructions](../README.md#build). The public workflow is

```text
sh tools/generate-set.sh build/p2 NEW_DIR [preview|full] [--native NATIVE] [--cad CAD] [--site NEW_SITE]
sh tools/verify-set.sh build/p2 NEW_DIR
```

Choose fresh, separate destinations. Omit `--site` for offline only. `full` is the default. It builds the seven intermediate CAD modules through the reference test unless you pass a matching directory such as `--cad build/test-output/cad` after CTest. `preview` omits STEP and takes no `--cad`. Both use a separate stock `NEW_DIR.native` input. To reuse that input read-only, supply `--native NATIVE`. Do not use an installed project as a native input.

The [builder](../tools/project_set.py) records the mode and source and product hashes in `reports/project-set.json`. Verification reads the installed solids, profiles and references and checks the five STEP assemblies in full mode. It writes `SHA256SUMS`. Keep the source unchanged through verification and packaging. Use the installed directory for `--bundle`. Pose settings are absolute. Shared details require the parent’s ID. Wheel and finish overrides do not apply to installed exports.

For a verified **full** set only, create the 12 files and `SHA256SUMS.txt` in a separate new folder. Repeat with `--check` to compare the files with that build. These commands stay local.

```sh
.venv/bin/python tools/release-assets.py review-model review-assets
.venv/bin/python tools/release-assets.py review-model review-assets --check
```

Each ZIP includes its own `SHA256SUMS`, a `README.txt` with the use notice and `project-map.json`. Compare checksums with the matching package. Timestamps can differ between builds.

### Checks on generated motion

Use the installed model for [door, cargo and phone studies](#clearance-and-movement-limits). For the viewer, move both front seats and reset to 55%. The tracked parts should return with their seats. The fixed belt webbing stays on the posts. See [viewer checks](#viewer-checks).

**Native diagnostics only.** The older C++ and Python studies use separate procedural inputs. The builder creates the intermediate data with `build/p2 generate --technical-input --wheel factory20 --paint magnesium --seats zinc --all-wheels --no-step --out NATIVE`. A raw input alone lacks the extra studies for the older verification suite. To reproduce those separately use a fresh working directory.

```sh
sh tools/generate-set.sh build/p2 native-study preview --technical-input
sh tools/verify-set.sh build/p2 native-study --technical-input
build/p2 wheels --technical-input --check
```

Use `--technical-input` for procedural studies and reduced technical bundles only. The [wheel](../tests/wheel_motion.cpp) and [pickup](../tests/pickup_motion.cpp) motion tests use the corresponding native GLBs. Their results cannot verify the installed exterior.

### Viewer checks

Generate the separate site with `--site build/site`. With the viewer dependencies and Chrome available, run the [exterior motion check](../viewer/exterior-motion-check.mjs) against the local directory. Set `PLAYWRIGHT_CHROMIUM_EXECUTABLE_PATH` to the browser executable if needed.

```sh
node viewer/exterior-motion-check.mjs build/site
```

Inspect [the local stream](../README.md#serve-a-local-copy) and `review-model/Open model.html` at desktop and phone widths. Keep test output outside the verified directory.

- **Exterior and cabin.** Compare **Views**, **Parts**, **Motion**, **Explode** and **Section**. Check the grille, badge, lidar housing, wheel faces, handles, decals and plate. Follow the door and glass as they move. Check the cabin through the glass before and after reset. Try Space and return to Magnesium. Compare the same angle under the same lighting. A GLB reader can render glass, paint and emissive surfaces differently.
- **Shared detail.** Select `front-bumper-front-flank-sensor-ring-r`. Confirm **Parent only** and the parent ID. Return to the list and select the face directly. Its geometry should match.
- **Selection.** Search `30622925` in **Diagrams**. Choose `cargo-sill-catch-screw-l` at position 5. Switch to `square20` and back. The badge should stay **Possible match** and **Copy** should keep `30622925`. Repeat with `31308581` and expect **Candidate / variant**. Check [Wiring returns](#wiring-lookup) separately.
- **Underbody.** Select `underbody-service-flap-screw-l`. Inspect the left panel and rear axle shield. Repeat on the right, then choose **Reassemble**.
- **Unit views.** Open `32334084` in **Diagrams** at positions 2 and 4 and then in **Parts**. Expect three, six and nine pieces. Check both sides in the last two views. Repeat with `32451846` at front position 5, AWD rear position 3 and in **Parts**. Expect four, four and eight pieces. Use **Related model ×** to leave the group.
- **Charging mat.** Open [Under tray](CABIN.md#charging-tray-controls-and-phone-placement) and check for nine charger parts and seven socket parts. Choose **Charger only** to hide the socket group. The **Wiring** view has its own 12 pieces.
- **Touch.** At 320 × 568, swipe vertically across an **Explode** slider to scroll. Drag sideways to move the slider. Set both sliders to 100% and tap the front wheel center cap. Check the fit warning in the wheel panel when the footer is hidden.
- **Framing.** Isolate `front-wheels-front-valve-core-l` with **Part only**. Cycle all four wheel setups at widths of 320, 390 and 1,440 pixels. Check that the same core stays selected, keeps its viewing angle and clears the overlaid controls before pressing F. Change drawers and resize. After manual zooming, use **Fit part** to recover the view.

### Slicing

For a separate slicing simulation, set `PRUSA_SLICER` to the PrusaSlicer executable and run `sh tools/slice-check.sh "$PRUSA_SLICER" review-model/print/factory20-1to24.3mf`. Use the single display solid. The script checks for one part and generated layers. It sends no job to a printer.
