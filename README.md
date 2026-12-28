# Polestar 2 · MY24 Pilot, Plus and Performance

> **Unofficial digital twin.** This is an independent, non-commercial educational and hobby project. It is not affiliated with, sponsored by, endorsed by or approved by Polestar or any other original equipment manufacturer (OEM).
>
> The [MIT License](LICENSE) permits commercial use of the original software. It does **not** cover the model or print files. This project authorizes no commercial use of those assets. [Read the use and safety notes](#before-using-a-part).

Explore a full-size 3D model of the US 2024 Polestar 2 Long range Dual motor. Find a part, see how it moves and measure the space around it. The C++20 model contains [5,634 parts in 129 assemblies](docs/VERIFICATION.md#stock-assembly-and-display-print).

**[Open the hosted viewer](https://zouvier.github.io/polestar-2/)** · [Inspect the model](#inspect-it) · [Try a scene](#explore-the-hosted-scenes) · [Choose a file](#pick-a-file) · [Build locally](#build) · [Current changes](CHANGELOG.md)

In **Vehicle**, choose **Motion → Front left** to open the driver’s door and look inside. Select **Reset positions** to close it again.

[![The hosted viewer showing the assembled Polestar 2 in Space](docs/viewer.png)](https://zouvier.github.io/polestar-2/)

Choose **Colors → Space** to match the image. The default paint is **Magnesium**.

| Where to start | What you get |
| --- | --- |
| [Hosted viewer](https://zouvier.github.io/polestar-2/) | Explore the assembled car in your browser. Switch to **Cabin** for a closer look at the steering wheel controls, seats and door trim. |
| [Local stream](#serve-a-local-copy) | Serve the model you build from this source with its geometry blocks. The viewer loads detail on demand. |
| [Local offline build](#generate-the-viewer-and-verify-the-set) | Open `review-model/Open model.html` directly. The file includes the geometry and indexes. External evidence links need a connection. |
| [v2.0.0 downloads](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0) | Get the [offline viewer](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-offline.html), [dimension drawings](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/dimensions.pdf) and [model and print files](#pick-a-file) for that release. |

The hosted viewer streams adapted third-party exterior surfaces and appearance data with permission. Surface checks, part dimensions, the standalone viewer and exports use the procedural model. The MIT license grants no rights to [these streamed assets](docs/THIRD-PARTY.md#hosted-exterior).

## Before using a part

**Rights and reuse.** Names, trademarks, logos, vehicle designs and other intellectual property belong to their respective rights holders. This project grants no permission to use them. The model and print files are provided for non-commercial educational visualization and evaluation of prototypes and display models. This notice grants no asset license. Including the model in a game, distributing it or reusing it in other ways may require separate permission from the relevant rights holders.

**Safety and limits.** These experimental reconstructions and estimates are uncertified. To the fullest extent permitted by law, they are supplied as-is without warranties of accuracy, fit, fitness for any purpose, safety or noninfringement. You must independently check what rights you have, whether the files suit your purpose and what risks you face. Never install unvalidated printed parts on a real vehicle or use them in safety-critical applications.

**Scale is 1:1. Physical fit is unverified.** The published length is 4,606 mm, the width is 1,859 mm or 1,985 mm with the mirrors extended, and Performance height is 1,473 mm. The wheelbase is 2,735 mm. Front and rear tracks are 1,602 mm and 1,601 mm. [Polestar gives the reference conditions here](https://www.polestar.com/us/manual/polestar-2/2024/article/600bb602685314bdc0a80151151322eb/).

The surfaces, panel thicknesses, attachment coordinates, moving joints and clearances are reconstructions. No verified complete scan, body datum table, original engineering CAD or Performance brake template was available for this build. Confirm the part number and measure both sides of each interface. A shared wheelbase or common accessory listing cannot establish that 2022 and 2024 mounting points match.

Treat the results as layout, visual and prototype studies. Never use these estimates to locate drilling, certify wheel or brake fit, design load-bearing hardware, work on the high-voltage system or determine safe vehicle operation.

[Sources and model-year comparison](docs/SOURCES.md) · [Measurement workflow](docs/MEASUREMENT.md) · [Structure](docs/STRUCTURE.md) · [Cabin](docs/CABIN.md) · [Verification](docs/VERIFICATION.md)

## Inspect it

Use a WebGL 2 browser. The left-hand-drive model starts with Zinc Nappa upholstery and staggered 20-inch Performance wheels. The hosted viewer loads the full interior up front. The cabin keeps the same detail while parked, when you select a part, during motion and after reset. Other parts can use the preview until you need more detail.

- **Parts** lets you search by name, ID or number. Select a part and use **Fit part** to zoom in.
- **Motion** opens the hood, hatch and doors. Use a slider to set a precise position.
- **Explode** separates assemblies and their parts. Choose **Reassemble** before using **Section** or **Measure**.
- **Section** cuts through the model. Pick X, Y or Z and move the slider. Use **Reverse** to see the other side.
- **Measure** gives the straight-line distance between two points you pick on visible surfaces. Distances involving a display surface are estimates. [Check measurements against the car](docs/MEASUREMENT.md).

In a local build, [compare the fixed and moving lamp leads](#follow-a-drawing-or-a-wire), inspect [the cargo floor from below](docs/CABIN.md#cargo-floor-section) or check [two adjacent door edges at full size](docs/MEASUREMENT.md#compare-the-left-door-edges).

In the local stream, **Load full detail** replaces the simplified preview. Selecting a part loads its original mesh. Search **Parts** for the door jackets and front loom supports hidden in the preview. For either rear service flap screw, the preview also requests the original panel on that side and the rear axle shield. The offline file includes the geometry. Measurements, cuts and STL downloads use full detail in both viewers.

On taller phones in portrait, the initial car view groups the wheel selector and [fit warning](#before-using-a-part) on a light background. Let each STL download finish before starting another.

Starting full-car motion loads any missing component detail. The viewer keeps recently used parts in the tab and frees older, unused detail after an idle period or when the tab moves into the background. A later visit may need to unpack parts again.

Try **Explode** with the doors closed. **Assembly spacing** moves groups apart. **Within assemblies** separates their pieces. Watch each wheel speed sensor move with its screw and plug. At the charge port, the catch socket and plunger travel together through 55% on the second slider, then separate. [Parts can still pass through each other](docs/VERIFICATION.md#clearance-and-movement-limits). These paths illustrate the model. STL downloads keep the installed positions.

On a phone, swipe up or down in **Explode** to scroll, even over a slider. Tap the track or drag sideways to change a value. **Frame visible** brings the spread parts into view. **Reassemble** resets both sliders.

To compare wheel setups, search **Parts** for `front-wheels-front-valve-core-l`. Choose **Part only**, then **Views → Change wheel setup**. The camera keeps its angle and allows room for the controls on small screens. After a manual zoom or drag, use **Fit part** to center it again.

The [door cladding](https://zouvier.github.io/polestar-2/#parts?q=door%20cladding) moves with the door. The outer tail lamps and [windshield trim](https://zouvier.github.io/polestar-2/#parts?q=windshield%20trim) stay on the body. Compare [door trim and lamps](docs/VERIFICATION.md#door-trim-and-lamp-revision), [panel joint](docs/PANEL-JOINTS.md) and [windshield](docs/PILLARS.md) details. Use the matching full model for [seam and motion checks](docs/VERIFICATION.md#seams-and-roof-openings).

### Find a part or a complete unit

Open **Parts** and search by name, model ID or number. `Inner left glide R` finds the left glide on the right seat. `Front door mirror right key · Left` finds the right mirror button on the left door. Try `3168 8222` for the windshield or `32134984` for four candidate Performance wheel caps.

If a streamed part fails to load, select its row again. The viewer restores the row and scroll position when the list is unchanged. If you have moved on, it leaves the newer selection or scroll position alone.

Browse by vehicle area or **By assembly**. Use **Filters** to narrow by category, assembly or reference status. **Clear filters** keeps the search text. **CSV** downloads the complete catalog for the selected wheel setup.

Open **Parts → Diagrams** to search 4,139 numbers across 237 assembly drawings. Select a number to copy it or a linked part to see it in 3D. Check the position as well as the number. **No direct 3D match here** leaves the number available to copy. Nearby parts give context only. The searchable positions, notes and model links work offline. The [Sweden Parts drawings](https://sweden-parts.pl/schematy/polestar-2/?rok=2024&silnik=E400V36) open online. Check the variant and VIN before ordering.

- Search `32208554` in **Diagrams**. Battery cooling position 19 and drive cooling position 2 lead to different braces. In **Parts**, `32138752` and `32382460` lead to the same tank. Read the [chassis ranges](docs/STRUCTURE.md#coolant-tank-and-pumps) before choosing a reference.
- Search `32334084` in **Diagrams** and choose **Show assembly in 3D**. Position 2 shows the front passenger switch. Position 4 shows both rear switches. Search the same number in **Parts** and expand the unit to see all three together. On a small screen, use the diagram’s labeled area shortcuts and **Part only** to inspect one rocker. The driver’s switch bank is separate.
- Search **Parts** for `32260827` or `front seat cushion pan`. Add `left` or `right` to pick a tray. The [two power seat drawings](docs/CABIN.md#how-the-rails-were-reconstructed) link position 17 to the corresponding **Plinth**. Both matches are candidates.
- Try `31690370` in **Parts** for the left liftback drive. **Related model only** groups five pieces under one unit reference. [Compare the 33 units and their limits](docs/VERIFICATION.md#related-assembly-views).
- Try `32319766` for the driver’s window and mirror controls or `32256749` for the front passenger’s lock and unlock keys. Both are candidate unit numbers. The individual pieces keep their own IDs.
- In **Diagrams**, try `30622925`, position 5. Select the left cargo sill catch screw (`cargo-sill-catch-screw-l`), change wheel setup and check **Copy**. That choice stays a possible match. The same screw has a separate candidate number, `31308581`.

Search **Parts** for `Rear ABS wheel speed sensor`. Both rear references select the same pair. The [chassis ranges](docs/STRUCTURE.md#wheel-speed-sensors) differ. To see the adjacent plug and lead as one part, search `suspension-rear-wheel-speed-plug-and-lead-section-l`. Its manufacturer number is unknown.

### Follow a drawing or a wire

Open **Parts → Wiring**. Search by part, device ID or PDF page. Choose a result to inspect it in 3D. **Results** returns to the drawing. On a linked part, choose **Wiring** to go the other way.

**Compare the rear lamps.** On PDF page 129, select the lead under `10/314` and then the one under `10/415`. Open the liftback. The left outer jacket stays on the body. The upper lead rises with the lid. [Both ends of each lead are unassigned](docs/VERIFICATION.md#rear-lamp-leads).

**Trace the parking looms.** Search `95` for [PDF page 95](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=95), printed 94/146. The optional layout has six sensors per bumper. Use **Results** between selections.

- **Front.** Under `Front_Bumper`, select **Parking transfer lead**. Find both connector halves under `94/512`. The short body lead ends just ahead of the beam foot.
- **Rear.** Under `Rear_Bumper`, select **Rear parking harness tail cap**. It serves as the bumper plug. `94/541` shows the floor socket and its supports. The lead ends just below the clip.

Both left-side locations are estimates. The model leaves both leads open. Controller `4/184` appears only on the drawing. [Compare the sensor links, mounts and motion](docs/VERIFICATION.md#parking-sensor-harnesses).

- `7/56` selects the left rear [wheel speed sensor](docs/STRUCTURE.md#wheel-speed-sensors) alone on PDF page 67. Its screw and plug have no device links. `6/57` shows the [left rear door lock group](docs/VERIFICATION.md#wheel-speed-and-door-locks). The cable continues onto the moving door carrier and ends there.
- Compare `3/85` and `3/86` for the left and right rear window switches. The wiring links select the rocker caps. The [drawing view](docs/VERIFICATION.md#related-assembly-views) also shows the inlays and feet.
- `10/243` opens the left rear opener light on PDF page 135. `10/244` identifies the right one on page 136. Compare the [pocket lights on the same pages](docs/VERIFICATION.md#rear-door-lights). The equipment and electrical connections remain unverified.

To check a return path, search **Wiring** for `centre-console-loom`. Open page 105 and select **Loom rear switch tail** under `4/170`. Change wheels in **Views → Change wheel setup**, then choose **Parts → Results**. The same row on page 105 should regain focus even though page 38 lists it too.

The index covers 60 system drawings and two fuse diagrams in [Polestar SJ 1001860P](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf). This interim US and Canadian MY24 reference spans several vehicle configurations from structure week 202317. Use the PDF page number to open a drawing. To look up a printed sheet, type `sheet 6/146`. **3D group only** shows the surrounding assembly. Use the links for orientation only. Wiring routes, connections and vehicle-specific equipment remain unverified.

Search **Diagrams** for `center tunnel harness` to see the sleeve, clips and five estimated branches. In **Wiring**, `centre-console-loom` shows the plugs, leads and rear tails by device group. The tails stop short of the rear USB case and switch panel. See all 12 pieces in **Cabin → Charging mat → Wiring**. The shared sleeve does not establish an electrical connection. [Sources and limits](docs/VERIFICATION.md#center-tunnel-harness).

Choose [12 V fuses](https://zouvier.github.io/polestar-2/#parts?q=fuses) in **Parts** to filter by box or system. Search [rear lighting](https://zouvier.github.io/polestar-2/#parts?q=rear%20lighting), `hood 19`, `glove 25`, `TCAM` or `7.5 A`. A slot number can occur in both boxes. Open a 3D example to see a related part. Select **Results** to return to the same entry.

The [fuse index](config/fuses.json) covers all 80 positions with listed functions in the US 2024 manual, 34 [under the hood](https://www.polestar.com/us/manual/polestar-2/2024/article/22c64e4fe887d2dac0a801517ce1fb48/) and 46 [under the glove compartment](https://www.polestar.com/us/manual/polestar-2/2024/article/48dccea5e35bcf02c0a801515cf8b49a/). Another 43 positions show no function or rating. Do not assume these are available. Polestar reserves MCase replacement for a workshop. Equipment varies. The groupings and 3D examples are visual aids. Individual wiring, shared circuits and installation remain unverified.

Find the [12 V battery](https://zouvier.github.io/polestar-2/#parts?q=12V%20battery) by searching `12 V battery` or `H6 AGM`. Its [published dimensions](https://www.polestar.com/us/manual/polestar-2/2024/article/308b0a98bfc63e62c0a8015172fd2960/) describe the nominal envelope. The [external charging points](https://www.polestar.com/us/manual/polestar-2/2024/article/d6c009b8516746fec0a80151776e5bdf/) do not locate the case or its mounts. [Battery](https://zouvier.github.io/polestar-2/#battery) opens the 3D traction pack. A fuse position identifies a circuit. Use the part record for order numbers.

### Read the part numbers

Select a result to compare **In context**, **Part only** and **Assembly**. Adjust **Surroundings** to see how the part sits in the vehicle. **Sources & fit** lists the evidence behind each number. **Results** returns you to the same row. Scroll through every match in one list. Search and filters stay in reach. Use **Top** to get back to the beginning. Use **Restore all** to clear isolation and hidden components.

Try [3237 1568](https://zouvier.github.io/polestar-2/#parts?q=3237%201568) for the rear USB-C module. [Polestar](https://www.polestar.com/us/manual/polestar-2/2024/article/f53ed53efc018abec0a801512e560e84/) documents the two rear ports. [SKANDIX](https://www.skandix.de/en/spare-parts/electrics/audio-communication/usb-port-usb-c-rear-tunnel-console/1094741/) and a [2024 donor listing](https://www.ebay.co.uk/itm/168678433014) support the candidate module number. Model year and equipment restrictions apply. The upper and lower sockets have separate model IDs and no identified individual numbers.

The [stock catalog](docs/VERIFICATION.md#part-number-lookup) has **1,136 individually referenced 3D parts**. Two are documented, 381 have candidate references and 753 have possible matches. A candidate may depend on equipment. A possible match may describe a related piece, a different year or a different quantity. Another 4,498 parts have no individual number.

**Kits & units** lists 58 kits and 2,167 separate entries. Try `32324575` for the onboard charger and `32324662` for the board marking. These references have no individual mesh. Some open a group of related parts. A kit number applies to the whole set.

The [catalog](config/part-numbers.json) contains 3,005 distinct codes after normalization. These include OE and manufacturer references, supplier IDs, hardware markings and a Eurocode. A marking, fuse position or 3MF identifier cannot establish an OE order number. Verify the part with an authorized source before ordering.

### Explore the hosted scenes

The [US 2024 manual](https://www.polestar.com/us/manual/polestar-2/2024/article/b73395681f54a7d0c0a8015113c70838/) describes welcome lighting in daylight and darkness. The replay uses dusk and keeps the current camera. It illustrates the front guides and headlights, rear sweep, plate and selected cabin lamps. Timing and brightness are illustrative. Door handle and cargo lighting, the full vehicle timer logic and wiring are outside this demo.

The links in this table open the [hosted viewer](https://zouvier.github.io/polestar-2/). For the same scene in a local build, append the link’s `#` fragment to the local page address.

| View | What to try |
| --- | --- |
| [Vehicle](https://zouvier.github.io/polestar-2/) | Drag to orbit. Pinch or scroll to zoom. Use the arrows, ±, or the on-screen controls. Selecting a surface keeps your viewing angle. Use **Fit part** to zoom in and **Surroundings** to fade nearby parts. Press F to frame. |
| [Motion](https://zouvier.github.io/polestar-2/#motion) | Open the hood, hatch and doors. Pause, reverse, or move a slider. Inspect a hinge, strut or the first 3.5° of [latch release](https://zouvier.github.io/polestar-2/#latch). In the hosted viewer, both front seats start at 55% of their travel. **Reset positions** returns them there. This position is illustrative. Both sliders retain their full range. |
| [Liftback](https://zouvier.github.io/polestar-2/#trunk) | Follow the [powered support](https://zouvier.github.io/polestar-2/#drive) at the roof and the [lock](https://zouvier.github.io/polestar-2/#catch) moving past its [striker](https://zouvier.github.io/polestar-2/#receiver) at the sill. |
| [Key and lamps](https://zouvier.github.io/polestar-2/#key) | Try lock, unlock, tailgate and panic. Replay [Welcome lights](https://zouvier.github.io/polestar-2/#lights) at both ends from your current angle. The red triangle runs the hazards independently. |
| [Finishes](https://zouvier.github.io/polestar-2/#colors) | Try six exterior colors or choose a custom color. Change the [seat trim](https://zouvier.github.io/polestar-2/#seats). The three finishes share a common seat shape. |
| [Battery](https://zouvier.github.io/polestar-2/#battery) | Place the case in the car, lift the cover and inspect the [module layout](https://zouvier.github.io/polestar-2/#modules), [plates](https://zouvier.github.io/polestar-2/#plates), [disconnect housing](https://zouvier.github.io/polestar-2/#disconnect) and [its recess](https://zouvier.github.io/polestar-2/#pocket). Layout and appearance only. |
| [Charging tray](https://zouvier.github.io/polestar-2/#phone) | Use Side and slide each test block down toward the dash. Show the gap or first contact. Check [USB covers](https://zouvier.github.io/polestar-2/#usb), [charger](https://zouvier.github.io/polestar-2/#charger) and [shifter sleeves](https://zouvier.github.io/polestar-2/#selector). |
| [Doors](https://zouvier.github.io/polestar-2/#trim) | Pick the door, then tap a [switch](https://zouvier.github.io/polestar-2/#switches) and move the [glass](https://zouvier.github.io/polestar-2/#window). Change the opacity to follow the motor, carriage and rails. |
| [Overhead](https://zouvier.github.io/polestar-2/#visor) | Lower a visor, open its [vanity mirror](https://zouvier.github.io/polestar-2/#vanity) and turn the visor sideways. Try the [reading lights](https://zouvier.github.io/polestar-2/#reading) and inspect the [mirror mounting](https://zouvier.github.io/polestar-2/#mirror). |
| [Driver area](https://zouvier.github.io/polestar-2/#driver) | Inspect the keys, [pedals](https://zouvier.github.io/polestar-2/#pedals) and [mats](https://zouvier.github.io/polestar-2/#mats). Lift either front mat at the inner or outer pin. |
| [Air ducts](https://zouvier.github.io/polestar-2/#air) | Trace the blue routes to the face vents and the amber routes to the glass. Use Below to inspect the air box. |
| [Cargo](https://zouvier.github.io/polestar-2/#cargo) | [Fold the backrests](https://zouvier.github.io/polestar-2/#load), move the [divider](https://zouvier.github.io/polestar-2/#divider) and export a floor section. Open the [charge flap](https://zouvier.github.io/polestar-2/#port) separately. |
| [Surface check](https://zouvier.github.io/polestar-2/#survey) | Review registered measurements against the exact component. The supplied examples are synthetic. |

## Pick a file

> **Unofficial model and print files.** For non-commercial educational visualization and prototype or display evaluation. The software's MIT license does not cover these files. No commercial asset use is authorized. Check [rights, fit and safety](#before-using-a-part) before downloading.

These downloads belong to [v2.0.0](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0). The [stock model for this release](docs/VERIFICATION.md#v200-stock-assembly) has 5,380 parts. Check downloads against [SHA256SUMS.txt](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/SHA256SUMS.txt).

| Download | Contents |
| --- | --- |
| [Display print](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-1to24.3mf) · [Print kit](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-print-kit.zip) | 1:24 display model with fixed wheels. The kit adds alternate wheels, full-size profiles, gauge sheets, door-edge samples and coupons. |
| [3MF assembly](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-assembly-mm.3mf) · [GLB assembly](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2.glb) | Full-size stock model with separate installed parts. Keep their placement when importing. |
| [Parts](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-parts.zip) | Per-component STL files, wheel variants and a parts list. |
| [STEP sets](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-STEP.zip) | Hood assembly, locks and linkage, carpet and pins. Use either the parent assembly or its hardware subsets to avoid duplicates. |
| [GLB layers](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-layers.zip) | Cabin, exterior, trim and four interchangeable wheel studies. Load one wheel set at a time. |
| [Reference pack](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-reference.zip) | Sections, dimensions, digital inspection reports and illustrative survey data. |
| [Field sheet](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/print-at-100-percent.pdf) · [Door creases](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/door-creases.pdf) | Print at actual size. Check the 100 mm scale bar. |

Use millimeters in STEP, STL, DXF and 3MF. The origin is at the nose, on the ground at the vehicle centerline. X increases aft, Y to vehicle right and Z up. GLB uses meters and maps the axes to (X, Z, −Y).

For a fresh build, choose the file by purpose.

- **Inspect separate parts at 1:1** in `parts/P2-assembled-mm.3mf`. Keep the 5,634 stock parts separate and in their installed positions. Import individual STLs in millimeters. Match `component_id` in the parts list to `partnumber` on the 3MF mesh. That value identifies a model part. Use **Sources & fit** for manufacturer references.
- **Work in CAD** with `cad/vehicle.step` from a full build. The [stock STEP check](docs/VERIFICATION.md#native-cad-and-component-meshes) found 3,514 solids, including simplified shapes. Another 2,120 IDs have meshes only. Loading a subset alongside its parent can duplicate parts.
- **Print a display model** from `print/factory20-1to24.3mf` or `print/factory20-full-mm.3mf`. Each is a single solid with fixed wheels. Use the separate parts assembly for the lamp leads, parking looms and cargo floor supports. [Check the file and scale](docs/VERIFICATION.md#stock-assembly-and-display-print) before slicing.
- **Inspect the left door gap** in `parts/door-gap-proof/both-edges-mm.3mf`. Keep the two pieces together at 100% scale. The [sample](docs/MEASUREMENT.md#compare-the-left-door-edges) preserves their relative positions in a local frame.
- **Compare a right-side contour** with the [door and hood gauges](docs/MEASUREMENT.md#quick-field-check). The flat prints have no spacer.
- **Compare two contact surfaces** with the [door and hood coupons](docs/MEASUREMENT.md#compare-a-pair-of-printed-surfaces). Open **Compare → Overlay**, choose a **1:1 sample pair** and try **Bring together**. Use the flat-backed halves at 100%. Printer accuracy, material behavior and physical fit remain unverified.

## Build

Use a C++20 compiler and CMake 3.24 or later. On Apple silicon, `sh tools/bootstrap-mac.sh` sets up the local Open CASCADE dependency, builds and runs CTest. With an existing compatible Open CASCADE installation use the following from the project root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DP2_STEP=ON -DP2_FACETED=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

The [generation scripts](#generate-the-viewer-and-verify-the-set) create the viewer and examples. For an individual export, use the commands below. The `trial` directory contains the generated geometry for the section and phone studies.

For a mesh-only build without Open CASCADE use a separate folder and set `-DP2_STEP=OFF -DP2_FACETED=OFF`. The full build adds native STEP generation, inspection and CAD verification. Run `build/p2 --help` for the command list.

```sh
build/p2 finishes
build/p2 wheels --check
build/p2 generate --wheel factory20 --all-wheels --paint magnesium --seats zinc --no-step --out trial
build/p2 extract --part panels-front-door-r --out door.3mf
build/p2 pose --open front-door-l=45,liftback=40 --out open.glb
build/p2 section --bundle trial --part panels-front-door-r --axis x --at 1900 --out section.dxf
build/p2 phone --bundle trial --length 148 --width 72 --thickness 9.6 --out phone-study
```

Wheel options live in [config/wheels.json](config/wheels.json). The stock front is 8 × 20 ET50 and the rear is 9 × 20 ET53 with 245/40 R20 tires. The other three presets are envelope studies. Polestar [excludes the standard 19- and 20-inch rims from Performance cars](https://www.polestar.com/uk/manual/polestar-2/2024/article/2bdfa513685a4481c0a80151642cf7b2/). A compatible diameter and offset say nothing about a particular spoke or barrel clearing the brakes.

## Generate the viewer and verify the set

Use a complete checkout or the source ZIP made by [this packager](tools/package.py). Both include [CHANGELOG.md](CHANGELOG.md) and [CONTRIBUTING.md](CONTRIBUTING.md). The [viewer build](viewer/changes.mjs) reads the changelog. Run these commands from the project root with a compatible Python environment, Node.js with JSON import attributes and the `node:zlib` function `crc32`, npm and Chrome. The seam tools require Python 3.11 or newer. The first dependency install needs network access. Use a new output folder for each generation. The checks write reports and screenshots. Keep sealed downloads separate.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r tools/requirements-qa.txt
npm ci --prefix viewer
sh tools/generate-set.sh build/p2 review-model preview
sh tools/verify-set.sh build/p2 review-model
```

`preview` and `full` both create the standalone `review-model/Open model.html`, component files, gauges and paired coupons. The [examples](tools/examples.sh) use the installed outer panels. A failed example can leave a partial folder. Start again in a fresh directory after correcting the cause.

After generating all four wheel setups, run the [two optional motion checks](docs/VERIFICATION.md#checks-on-generated-motion). The [browser checks](docs/VERIFICATION.md#viewer-checks) cover part selection, retry, touch and wheel changes.

For native and faceted STEP, substitute `full` and give both scripts the same fresh directory. Full generation and verification can take hours. [Slicing](docs/VERIFICATION.md#slicing) is separate. See [measurement](docs/MEASUREMENT.md) for scan registration and interference studies.

## Serve a local copy

Run the following commands after generating `review-model`. The output is an HTML entry page and a folder of compressed geometry. Each requested group is checked against its SHA-256 digest. The browser needs localhost or HTTPS for this feature.

```sh
node viewer/stream.mjs review-model build/site
mv build/site/fast.html build/site/index.html
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/site
```

Open [localhost](http://127.0.0.1:8000/). Keep `index.html` beside `blocks/`. For an offline copy, open the original `review-model/Open model.html` directly. The public `gh-pages` branch has its own deployment history.

To check the streamed Performance configuration, run `node viewer/stream-check.mjs http://127.0.0.1:8000/ review-model` with that server running. The test checks the normals on both reduced lamp pocket trims, samples the windshield and roof, checks sight lines at the rear glass and roof header, compares the downloaded windshield STL with the local file and checks assembly reuse. To include whole-car motion, append `output/playwright/stream --motion`. This loads the full vehicle on both screen sizes. Run `node --test viewer/mesh-cache.test.mjs` to exercise eviction and interrupted loads without a browser.

## Software license

The [MIT License](LICENSE) covers only the project's original software, including the C++ generator, viewer code and tools. You may modify and redistribute it, use it commercially or sell copies. Keep the copyright and permission notices in all copies or substantial portions of the software.

The license does not cover OEM materials, logos, photos, model assets or print files. This includes CAD drawings, meshes and printable parts. Third-party dependencies keep their [own licenses and notices](docs/THIRD-PARTY.md).
