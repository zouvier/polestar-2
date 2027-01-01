# Polestar 2 · MY24 Pilot, Plus and Performance

> **Unofficial digital twin.** This is an independent, non-commercial educational and hobby project. It is not affiliated with, sponsored by, endorsed by or approved by Polestar or any other original equipment manufacturer (OEM).
>
> The [MIT License](LICENSE) permits commercial use of the original software. It does **not** cover the model or print files. This project authorizes no commercial use of those assets. [Read the use and safety notes](#before-using-a-part).

Explore a full-size model of the US 2024 Polestar 2 Long range Dual motor. Open a door, follow a wiring diagram or inspect [5,634 component IDs in 129 assemblies](docs/VERIFICATION.md#stock-assembly-and-display-print).

**[Open the hosted viewer](https://zouvier.github.io/polestar-2/)** · [Inspect the model](#inspect-it) · [Try a scene](#explore-the-hosted-scenes) · [Choose a file](#pick-a-file) · [Build locally](#build) · [Current changes](CHANGELOG.md)

In **Vehicle**, choose **Motion → Front left** to open the driver’s door and look inside. Select **Reset positions** to close it again.

[![The hosted viewer showing the assembled Polestar 2 in Space](docs/viewer.png)](https://zouvier.github.io/polestar-2/)

Choose **Colors → Space** to match the image. The default paint is **Magnesium**.

The project team made the [exterior](docs/THIRD-PARTY.md#project-exterior). The hosted viewer, offline viewer and GLB share the same assembled car, from the grille, badge and lidar housing to the door handles, decals, plate, wheels and cabin. The viewer adds interactive controls and lighting.

Use the [v2.2.0 file guide](#pick-a-file) for the offline viewer, models and drawings. To work from source, [build the model](#generate-the-viewer-and-verify-the-set) and open `review-model/Open model.html` or [serve it locally](#serve-a-local-copy). External evidence links need a connection.

## Before using a part

**Rights and reuse.** Names, trademarks, logos, vehicle designs and other intellectual property belong to their respective rights holders. This project grants no permission to use them. The model and print files are provided for non-commercial educational visualization and evaluation of prototypes and display models. This notice grants no asset license. Including the model in a game, distributing it or reusing it in other ways may require separate permission from the relevant rights holders.

**Safety and limits.** These experimental reconstructions and estimates are uncertified. To the fullest extent permitted by law, they are supplied as-is without warranties of accuracy, fit, fitness for any purpose, safety or noninfringement. You must independently check what rights you have, whether the files suit your purpose and what risks you face. Never install unvalidated printed parts on a real vehicle or use them in safety-critical applications.

**Scale is 1:1. Physical fit is unverified.** The parked model spans **4,618.224 × 1,928.297 × 1,441.678 mm** from lip to rear, across the mirrors and from tire ground to panoramic roof. Without mirrors, the rear tires set the width at 1,855 mm. [Polestar’s nominal dimensions](docs/SOURCES.md#body-and-cabin) use different reference conditions. Keep the model at its original scale.

The surfaces, panel thicknesses, attachment coordinates, moving joints and clearances are reconstructions. No verified complete scan, body datum table, original engineering CAD or Performance brake template was available for this build. Confirm the part number and measure both sides of each interface. A shared wheelbase or common accessory listing cannot establish that 2022 and 2024 mounting points match.

Treat the results as layout, visual and prototype studies. Never use these estimates to locate drilling, certify wheel or brake fit, design load-bearing hardware, work on the high-voltage system or determine safe vehicle operation.

[Sources and model-year comparison](docs/SOURCES.md) · [Measurement workflow](docs/MEASUREMENT.md) · [Structure](docs/STRUCTURE.md) · [Cabin](docs/CABIN.md) · [Verification](docs/VERIFICATION.md)

## Inspect it

Use a WebGL 2 browser. The car starts with left-hand drive, Zinc Nappa upholstery and staggered 20-inch Performance wheels. Both front seats start at 55% of their travel. **Reset positions** returns them there. On desktop and phone, **Views**, **Parts**, **Motion**, **Explode** and **Section** use the same assembled exterior.

- **Parts** lets you search by name, ID or number. Select a part and use **Fit part** to zoom in.
- **Motion** opens the hood, hatch and doors. Use a slider to set a precise position.
- **Explode** separates assemblies and their parts. Choose **Reassemble** before using **Section** or **Measure**.
- **Section** cuts through the model. Pick X, Y or Z and move the slider. Use **Reverse** to see the other side.
- **Measure** gives the straight-line distance between two visible points in the current pose. **Check surface** uses the part in its reset pose. [Check measurements against the car](docs/MEASUREMENT.md).

The stream loads detail as needed. Choose **Load full detail** to see concealed structure. The offline file includes all the geometry. A shared detail shows **Parent only**. Its dimensions, surface check and STL belong to the larger piece named in **Surface owner**.

Try **Explode** with the doors closed. **Assembly spacing** moves groups apart. **Within assemblies** separates their pieces. [Parts can pass through each other](docs/VERIFICATION.md#clearance-and-movement-limits). STL exports keep the installed reset pose. **Surface STL** can contain an open sheet. For a solid, use the [parts ZIP](#pick-a-file).

On a phone, swipe up or down in **Explode** to scroll, even over a slider. Tap the track or drag sideways to change a value. **Frame visible** brings the spread parts into view. **Reassemble** resets both sliders.

To compare wheel setups, search **Parts** for `front-wheels-front-valve-core-l`. Choose **Part only**, then **Views → Change wheel setup**. The camera keeps its angle and allows room for the controls on small screens. After a manual zoom or drag, use **Fit part** to center it again.

The [door cladding](https://zouvier.github.io/polestar-2/#parts?q=door%20cladding) moves with the door. The outer tail lamps and [windshield trim](https://zouvier.github.io/polestar-2/#parts?q=windshield%20trim) stay on the body. Compare [door trim and lamps](docs/PANEL-JOINTS.md), [windshield trim](docs/PILLARS.md) or [the cargo floor](docs/CABIN.md#cargo-floor-section).

### Find a part or a complete unit

Search **Parts** by name, model ID or number. Try `3168 8222` for the windshield or `32134984` for four candidate wheel caps. Browse **By assembly** or use **Filters** to narrow the list. **Clear filters** keeps the search text. **CSV** saves the complete catalog for the selected wheel setup. If a part fails to load, select its row again.

In **Parts → Diagrams**, search 4,139 numbers across 237 assembly drawings. Choose a linked part to see it in 3D. **No direct 3D match here** means you can copy the number and inspect nearby parts for context. Positions, notes and model links work offline. The [Sweden Parts drawings](https://sweden-parts.pl/schematy/polestar-2/?rok=2024&silnik=E400V36) open online.

Check the drawing position and vehicle variant before ordering. For example, `32208554` points to [different braces](docs/STRUCTURE.md#coolant-tank-and-pumps) in two drawings. In **Parts**, `31690370` groups five pieces under the left liftback drive. **Related model only** groups those pieces under a candidate unit number. See [assembly diagrams](docs/VERIFICATION.md#assembly-diagrams) and [related units](docs/VERIFICATION.md#related-assembly-views).

### Follow a drawing or a wire

Open **Parts → Wiring**. Search by part, device ID or PDF page. Choose a linked part to inspect it in 3D. **Results** returns to the drawing. On a linked part, choose **Wiring** to go the other way.

**Onboard charger.** Enter `32324575` (Polestar OE module) or `32324662` (board hardware ID) to find device `4/238` on PDF pages 30, 48 and 54. These rows have no 3D link. Searching `OBC` also finds under-hood fuse 27 on page 7 by name only. [Polestar TJ 36664.1.0](https://static.nhtsa.gov/odi/tsbs/2023/MC-10239100-0001.pdf) lists the two identifiers for US and Canadian MY24 type 534, structure weeks 202317–202417. Installed revision, fit and separate board availability remain unverified.

**Compare the rear lamps.** On PDF page 129, select the lead under `10/314` and then the one under `10/415`. Open the liftback. The left outer lead stays on the body. The upper lead follows the lid. [Both ends of each lead are unassigned](docs/VERIFICATION.md#rear-lamp-leads).

On [PDF page 95](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=95), compare the [parking sensor harnesses](docs/VERIFICATION.md#parking-sensor-harnesses). Search `94/512` for the front connector and `94/541` for the rear floor socket. Locations are estimates and both leads end open. See [wiring examples](docs/VERIFICATION.md#wiring-lookup) for other devices.

The index covers 60 system drawings and two fuse diagrams in [Polestar SJ 1001860P](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf). This interim US and Canadian MY24 reference spans several vehicle configurations from structure week 202317. Use the PDF page number to open a drawing. To look up a printed sheet, type `sheet 6/146`. **3D group only** shows the surrounding assembly. Use the links for orientation only. Wiring routes, connections and vehicle-specific equipment remain unverified.

Try `centre-console-loom` in **Wiring** to inspect plugs, leads and rear tails by device. The [center tunnel harness](docs/VERIFICATION.md#center-tunnel-harness) has five estimated branches. The shared sleeve does not establish an electrical connection.

Choose [12 V fuses](https://zouvier.github.io/polestar-2/#parts?q=fuses) in **Parts** to filter by box or system. Search [rear lighting](https://zouvier.github.io/polestar-2/#parts?q=rear%20lighting), `hood 19`, `glove 25`, `TCAM` or `7.5 A`. A slot number can occur in both boxes. Open a 3D example to see a related part. Select **Results** to return to the same entry.

The [fuse index](config/fuses.json) covers all 80 positions with listed functions in the US 2024 manual, 34 [under the hood](https://www.polestar.com/us/manual/polestar-2/2024/article/22c64e4fe887d2dac0a801517ce1fb48/) and 46 [under the glove compartment](https://www.polestar.com/us/manual/polestar-2/2024/article/48dccea5e35bcf02c0a801515cf8b49a/). Another 43 positions show no function or rating. Do not assume these are available. Polestar reserves MCase replacement for a workshop. Equipment varies. The groupings and 3D examples are visual aids. Individual wiring, shared circuits and installation remain unverified.

Find the [12 V battery](https://zouvier.github.io/polestar-2/#parts?q=12V%20battery) by searching `12 V battery` or `H6 AGM`. Its [published dimensions](https://www.polestar.com/us/manual/polestar-2/2024/article/308b0a98bfc63e62c0a8015172fd2960/) describe the nominal envelope. The [external charging points](https://www.polestar.com/us/manual/polestar-2/2024/article/d6c009b8516746fec0a80151776e5bdf/) do not locate the case or its mounts. [Battery](https://zouvier.github.io/polestar-2/#battery) opens the 3D traction pack. A fuse position identifies a circuit. Use the part record for order numbers.

### Read the part numbers

Select a result to compare **In context**, **Part only** and **Assembly**. Adjust **Surroundings** to see where the part sits. **Sources & fit** lists the evidence behind each number. **Results** returns to the same row. **Restore all** clears isolation and hidden components.

Try [3237 1568](https://zouvier.github.io/polestar-2/#parts?q=3237%201568) for the rear USB-C module. [Polestar](https://www.polestar.com/us/manual/polestar-2/2024/article/f53ed53efc018abec0a801512e560e84/) documents the two rear ports. [SKANDIX](https://www.skandix.de/en/spare-parts/electrics/audio-communication/usb-port-usb-c-rear-tunnel-console/1094741/) and a [2024 donor listing](https://www.ebay.co.uk/itm/168678433014) support the candidate module number. Model year and equipment restrictions apply. The upper and lower sockets have separate model IDs and no identified individual numbers.

The [stock catalog](docs/VERIFICATION.md#part-number-lookup) has **1,136 IDs with individual references**. Two are documented, 381 have candidate references and 753 have possible matches. A candidate may depend on equipment. A possible match may describe a related piece, a different year or a different quantity. Another 4,498 IDs have no individual number.

**Kits & units** lists 58 kits and 2,167 separate entries. Try `32324575` for the onboard charger and `32324662` for the board marking. These references have no individual mesh. Some open a group of related parts. A kit number applies to the whole set.

The [catalog](config/part-numbers.json) contains 3,005 distinct codes after normalization. These include OE and manufacturer references, supplier IDs, hardware markings and a Eurocode. A marking, fuse position or 3MF identifier cannot establish an OE order number. Verify the part with an authorized source before ordering.

### Explore the hosted scenes

The [US 2024 manual](https://www.polestar.com/us/manual/polestar-2/2024/article/b73395681f54a7d0c0a8015113c70838/) describes welcome lighting in daylight and darkness. The replay uses dusk and keeps the current camera. It illustrates the front guides and headlights, rear sweep, plate and selected cabin lamps. Timing and brightness are illustrative. Door handle and cargo lighting, the full vehicle timer logic and wiring are outside this demo.

The links in this table open the [hosted viewer](https://zouvier.github.io/polestar-2/). For the same scene in a local build, append the link’s `#` fragment to the local page address.

| View | What to try |
| --- | --- |
| [Vehicle](https://zouvier.github.io/polestar-2/) | Drag to orbit. Pinch or scroll to zoom. Use the arrows, ±, or the on-screen controls. Selecting a surface keeps your viewing angle. Use **Fit part** to zoom in and **Surroundings** to fade nearby parts. Press F to frame. |
| [Motion](https://zouvier.github.io/polestar-2/#motion) | Open the hood, hatch and doors. Pause, reverse, or move a slider. Inspect a hinge, strut or the first 3.5° of [latch release](https://zouvier.github.io/polestar-2/#latch). Move either front seat from fully forward to fully back. |
| [Liftback](https://zouvier.github.io/polestar-2/#trunk) | Follow the [powered support](https://zouvier.github.io/polestar-2/#drive) at the roof and the [lock](https://zouvier.github.io/polestar-2/#catch) moving past its [striker](https://zouvier.github.io/polestar-2/#receiver) at the sill. |
| [Key and lamps](https://zouvier.github.io/polestar-2/#key) | Try lock, unlock, tailgate and panic. Replay [Welcome lights](https://zouvier.github.io/polestar-2/#lights) at both ends from your current angle. The red triangle runs the hazards independently. |
| [Finishes](https://zouvier.github.io/polestar-2/#colors) | Try six exterior colors or choose a custom color. Change the [seat trim](https://zouvier.github.io/polestar-2/#seats). The three finishes share a common seat shape. |
| [Battery](https://zouvier.github.io/polestar-2/#battery) | Place the case in the car, lift the cover and inspect the [module layout](https://zouvier.github.io/polestar-2/#modules), [plates](https://zouvier.github.io/polestar-2/#plates), [disconnect housing](https://zouvier.github.io/polestar-2/#disconnect) and [its recess](https://zouvier.github.io/polestar-2/#pocket). Layout and appearance only. |
| [Charging tray](https://zouvier.github.io/polestar-2/#phone) | Use Side and slide each test block down toward the dash. Show the gap or first contact. Check [USB covers](https://zouvier.github.io/polestar-2/#usb), [charger](https://zouvier.github.io/polestar-2/#charger) and [shifter sleeves](https://zouvier.github.io/polestar-2/#selector). |
| [Doors](https://zouvier.github.io/polestar-2/#trim) | Pick the door, then tap a [switch](https://zouvier.github.io/polestar-2/#switches) and move the [glass](https://zouvier.github.io/polestar-2/#window). Change the opacity to follow the motor, carriage and rails. |
| [Overhead](https://zouvier.github.io/polestar-2/#visor) | Lower a visor, open its [vanity mirror](https://zouvier.github.io/polestar-2/#vanity) and turn the visor sideways. Try the [reading lights](https://zouvier.github.io/polestar-2/#reading) and inspect the [mirror mounting](https://zouvier.github.io/polestar-2/#mirror). |
| [Driver area](https://zouvier.github.io/polestar-2/#driver) | Inspect the keys, [pedals](https://zouvier.github.io/polestar-2/#pedals) and [mats](https://zouvier.github.io/polestar-2/#mats). Lift either front mat at the inner or outer pin. |
| [Air ducts](https://zouvier.github.io/polestar-2/#air) | Trace the blue routes to the face vents and the amber routes to the glass. Use Below to inspect the air box. |
| [Cargo](https://zouvier.github.io/polestar-2/#cargo) | [Fold the backrests](https://zouvier.github.io/polestar-2/#load), move the [divider](https://zouvier.github.io/polestar-2/#divider) and inspect a [floor section](docs/CABIN.md#cargo-floor-section). Both test boxes hit the closed liftback. Open the [charge flap](https://zouvier.github.io/polestar-2/#port) separately. |
| [Surface check](https://zouvier.github.io/polestar-2/#survey) | Review registered measurements against the selected surface in the reset pose. Use the parent ID for a shared detail. |

## Pick a file

> **Unofficial model and print files.** For non-commercial educational visualization and prototype or display evaluation. The software's MIT license does not cover these files. No commercial asset use is authorized. Check [rights, fit and safety](#before-using-a-part) before downloading.

Use the files from [v2.2.0](https://github.com/zouvier/polestar-2/releases/tag/v2.2.0) together. Compare each file’s SHA-256 with [SHA256SUMS.txt](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/SHA256SUMS.txt).

| File | What to do with it |
| --- | --- |
| [Offline viewer](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/Polestar-2-offline.html) | Open the HTML directly in your browser. Use the same tools as the [hosted viewer](https://zouvier.github.io/polestar-2/). |
| [GLB assembly](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/Polestar-2.glb) · [Layers](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/Polestar-2-layers.zip) | Import the parked car with materials, or combine the exterior, cabin and one wheel layer. Transparent glass needs `KHR_materials_transmission`. Reflections, textures and lamp brightness vary with the renderer and lights. |
| [3MF assembly](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/Polestar-2-assembly-mm.3mf) · [Parts](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/Polestar-2-parts.zip) | Keep the 5,396 solids in their installed positions. The parts ZIP has STLs, wheel variants and a catalog. The other 238 IDs share a larger surface. Walls and returns are estimates. |
| [STEP sets](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/Polestar-2-STEP.zip) | The hood and carpet assemblies contain 132 unique products. The locks, linkage and floor pins repeat hardware in those assemblies. [Check which set you need](docs/VERIFICATION.md#native-cad-and-component-meshes). |
| [1:24 display print](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/Polestar-2-1to24.3mf) · [Print kit](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/Polestar-2-print-kit.zip) | At 100%, the display car spans 192.426 × 80.346 × 60.070 mm. It is one filled shape with simplified recesses, fixed wheels and no textures or moving parts. The kit adds wheel studies and [full-size samples](docs/MEASUREMENT.md#compare-a-pair-of-printed-surfaces). Printability is unverified. |
| [Dimensions](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/dimensions.pdf) · [Reference pack](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/Polestar-2-reference.zip) | Compare five pages of drawings with the model. The pack adds sections, opening sweeps, surface grids and reports. |
| [Field sheets](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/print-at-100-percent.pdf) · [Door creases](https://github.com/zouvier/polestar-2/releases/download/v2.2.0/door-creases.pdf) | Print at actual size. Check the 100 mm bar and [position the gauges](docs/MEASUREMENT.md#quick-field-check) on the right side only. |

STEP, STL, DXF and 3MF use millimeters. X increases aft from the **nominal** front plane, Y to vehicle right and Z up from nominal ground. The front lip reaches X = −35.597 mm. GLB uses meters and maps the axes to (X, Z, −Y). [Keep the common origin](docs/MEASUREMENT.md#coordinate-contract).

To find a solid, match `component_id` in `parts/parts.csv` to `partnumber` in `parts/P2-assembled-mm.3mf`. If `individual_stl` is false, follow `shared_owner` to the parent. These are model IDs. Use **Sources & fit** for manufacturer references.

## Build

Use a C++20 compiler and CMake 3.24 or later. On Apple silicon, `sh tools/bootstrap-mac.sh` sets up the local Open CASCADE dependency, builds and runs CTest. With an existing compatible Open CASCADE installation use the following from the project root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DP2_STEP=ON -DP2_FACETED=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

For a preview build without Open CASCADE, use a separate build directory and set `-DP2_STEP=OFF -DP2_FACETED=OFF`. Substitute that build path below. Run `build/p2 --help` for the command list.

Wheel options live in [config/wheels.json](config/wheels.json). The stock front is 8 × 20 ET50 and the rear is 9 × 20 ET53 with 245/40 R20 tires. The other three presets are envelope studies. Polestar [excludes the standard 19- and 20-inch rims from Performance cars](https://www.polestar.com/uk/manual/polestar-2/2024/article/2bdfa513685a4481c0a80151642cf7b2/). A compatible diameter and offset say nothing about a particular spoke or barrel clearing the brakes.

## Generate the viewer and verify the set

Run from a complete checkout with Python 3.12, Node.js with JSON import attributes and `node:zlib` CRC32 support, npm and Chrome. The viewer reads [CHANGELOG.md](CHANGELOG.md). The initial dependency setup needs network access. Use new output directories.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r tools/requirements-qa.txt
npm ci --prefix viewer
sh tools/generate-set.sh build/p2 review-model full --site build/site
sh tools/verify-set.sh build/p2 review-model
```

`full` is the default. It includes the five installed STEP sets. Use `preview` to omit STEP. Both build the same parked car, offline viewer, solids, drawings and samples. Omit `--site build/site` if you only want the files. Keep the intermediate `review-model.native` directory separate. [Verification](docs/VERIFICATION.md#repeating-checks) covers reusing inputs and checking the files.

For a single part or study, use the generated `review-model` directory with `--bundle`. Keep the source and Python environment for GLB and 3MF exports. Choose a new destination outside the model for each command.

```sh
build/p2 extract --bundle review-model --part panels-front-door-r --out door.3mf
build/p2 pose --bundle review-model --open front-door-l=45,liftback=40 --out open.glb
build/p2 section --bundle review-model --part panels-front-door-r --axis x --at 1900 --out section.dxf
build/p2 reach --bundle review-model --out openings
build/p2 phone --bundle review-model --length 148 --width 72 --thickness 9.6 --out phone-study
```

## Serve a local copy

After generating with `--site build/site`, keep `index.html` beside `blocks/` and run

```sh
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/site
```

Open [localhost](http://127.0.0.1:8000/). The stream checks requested geometry blocks against their SHA-256 digests. Use localhost or HTTPS. For an offline copy open `review-model/Open model.html` directly. See [viewer checks](docs/VERIFICATION.md#viewer-checks) for desktop and phone tests.

## Software license

The [MIT License](LICENSE) covers only the project's original software, including the C++ generator, viewer code and tools. You may modify and redistribute it, use it commercially or sell copies. Keep the copyright and permission notices in all copies or substantial portions of the software.

The license does not cover OEM materials, logos, photos, model assets or print files. This includes CAD drawings, meshes and printable parts. Third-party dependencies keep their [own licenses and notices](docs/THIRD-PARTY.md).
