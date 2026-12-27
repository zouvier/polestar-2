# Polestar 2 · MY24 Pilot, Plus and Performance

> **Unofficial digital twin.** This is an independent, non-commercial educational and hobby project. It is not affiliated with, sponsored by, endorsed by or approved by Polestar or any other original equipment manufacturer (OEM).
>
> The [MIT License](LICENSE) permits commercial use of the original software. It does **not** cover the model or print files. This project authorizes no commercial use of those assets. [Read the use and safety notes](#before-using-a-part).

A full-size C++20 reference model for the US left-hand-drive Long range Dual motor. It starts in Magnesium with Zinc Nappa upholstery and staggered 20-inch Performance wheels.

**[Open the 3D viewer](https://zouvier.github.io/polestar-2/)** · [Download the model and print files](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0) · [Dimension drawings](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/dimensions.pdf) · [Changelog](CHANGELOG.md) · [Contributing](CONTRIBUTING.md)

[![Studio render of the model in Midnight, with the 20-inch Performance wheels and Zinc Nappa seats](docs/viewer.png)](https://zouvier.github.io/polestar-2/)

The render above shows the model in **Midnight**. Select **Colors** in the viewer to try it.

The [stock GLB from this source](docs/VERIFICATION.md#stock-assembly-and-display-print) has 5,517 named parts in 125 assemblies. Select a panel to fade its surroundings, open the doors and liftback, or inspect the [steering controls](https://zouvier.github.io/polestar-2/#driver) and [floor mat pins](https://zouvier.github.io/polestar-2/#clips). The online viewer loads geometry as you go. The [v2.0.0 offline viewer](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/Polestar-2-offline.html) is a single self-contained HTML file.

## Before using a part

**Rights and reuse.** Names, trademarks, logos, vehicle designs and other intellectual property belong to their respective rights holders. This project grants no permission to use them. The model and print files are provided for non-commercial educational visualization and evaluation of prototypes and display models. This notice grants no asset license. Including the model in a game, distributing it or reusing it in other ways may require separate permission from the relevant rights holders.

**Safety and limits.** These experimental reconstructions and estimates are uncertified. To the fullest extent permitted by law, they are supplied as-is without warranties of accuracy, fit, fitness for any purpose, safety or noninfringement. You must independently check what rights you have, whether the files suit your purpose and what risks you face. Never install unvalidated printed parts on a real vehicle or use them in safety-critical applications.

**Scale is 1:1. Physical fit is unverified.** The published length is 4,606 mm, the width is 1,859 mm or 1,985 mm with the mirrors extended, and Performance height is 1,473 mm. The wheelbase is 2,735 mm. Front and rear tracks are 1,602 mm and 1,601 mm. [Polestar gives the reference conditions here](https://www.polestar.com/us/manual/polestar-2/2024/article/600bb602685314bdc0a80151151322eb/).

The surfaces, panel thicknesses, attachment coordinates, moving joints and clearances are reconstructions. No verified complete scan, body datum table, original engineering CAD or Performance brake template was available for this build. Confirm the part number, measure its interfaces and check a low-cost sample on the actual car. A shared wheelbase or common accessory listing cannot establish that 2022 and 2024 mounting points match.

Treat the results as layout, visual and prototype studies. Never use these estimates to locate drilling, certify wheel or brake fit, design load-bearing hardware, work on the high-voltage system or determine safe vehicle operation.

[Sources and model-year comparison](docs/SOURCES.md) · [Measurement workflow](docs/MEASUREMENT.md) · [Structure](docs/STRUCTURE.md) · [Cabin](docs/CABIN.md) · [Verification](docs/VERIFICATION.md)

## Inspect it

The [live viewer](https://zouvier.github.io/polestar-2/) opens with a simplified exterior and visible cabin details. Choose **Load full detail** for the whole car. Selecting a part loads its original mesh. Measurements, cuts and STL exports use full-resolution geometry. The viewer links below open the hosted site. Its version and the v2.0.0 downloads can differ from this source. [Generate a local copy](#generate-the-viewer-and-verify-the-set) for the part counts, controls and checks described here.

On taller phones in portrait, the initial car view groups the wheel selector and [fit warning](#before-using-a-part) on a light background. Let each STL download finish before starting another.

The first full-car motion loads the original parts. You can then close and reopen doors or revisit assemblies without rebuilding them on every click. The viewer keeps recently used parts in the tab and frees older, unused detail after an idle period or when the tab goes into the background. A later visit may need to unpack some parts again.

In a viewer built from this source, try **Explode** with the doors closed. **Assembly spacing** moves groups apart. **Within assemblies** separates their pieces. The wheel speed sensors move with their screws and the four fan mounting screws change direction as the groups separate. [Parts can still pass through each other](docs/VERIFICATION.md#clearance-and-movement-limits). These movements illustrate grouping. Downloaded STLs keep their installed positions.

On a phone, swipe up or down in **Explode** to scroll, even over a slider. Tap the track or drag sideways to change a value. **Frame visible** brings the spread parts into view. **Reassemble** resets both sliders.

Tap the front wheel’s center cap to open its details. To compare wheel setups, isolate a valve core with **Part only**, then use **Views → Change wheel setup**. The viewer keeps the viewing angle and reframes the selected valve core. On a small screen, controls can cover part of the core. Close the panel and tap the center of the core to reopen its details.

The [door cladding](https://zouvier.github.io/polestar-2/#parts?q=door%20cladding) follows each door opening. The outer tail lamp covers now have separate dark edges that follow the rear quarters. [Compare the panel joints and see the measurements](docs/PANEL-JOINTS.md). The v2.0.0 downloads keep the original shapes.

The [windshield trim](https://zouvier.github.io/polestar-2/#parts?q=windshield%20trim) has a wider middle on both sides. Use the matching viewer for component STLs. [Compare the two versions and see the clearance checks](docs/PILLARS.md).

Open [Parts](https://zouvier.github.io/polestar-2/#parts) and browse eight vehicle areas, choose **By assembly** to see the complete groups, use **All parts** or choose [**Part numbers**](https://zouvier.github.io/polestar-2/#parts?status=numbered) to scroll through the reference list. Search by name, internal ID or reference. Try [windshield trim](https://zouvier.github.io/polestar-2/#parts?q=windshield%20trim), [3168 8222](https://zouvier.github.io/polestar-2/#parts?q=3168%208222) for the windscreen or [32134984](https://zouvier.github.io/polestar-2/#parts?q=32134984) for the four candidate Performance wheel caps.

If a streamed part fails to load, select its row again. The viewer restores the row and scroll position when the list is unchanged. If you have moved on, it leaves the newer selection or scroll position alone.

Use **Filters** for a category, assembly or reference status. Try [front wheel candidates](https://zouvier.github.io/polestar-2/#parts?category=Front%20wheels&status=candidate). Remove a filter with its × button or use **Clear filters** to keep the search text and widen the scope. **CSV** downloads the complete catalogue for the selected wheel setup.

Open [**Diagrams**](https://zouvier.github.io/polestar-2/#diagrams) in **Parts** to search 4,139 numbers across 237 assembly drawings. Try [31108768](https://zouvier.github.io/polestar-2/#diagrams?q=31108768) to inspect a possible left front door glass run or [32301649](https://zouvier.github.io/polestar-2/#diagrams?q=32301649) for a front bumper harness and related wiring. Select a number to copy it. Select a 3D part to locate it, then return to the same diagram. A shared number can have different 3D links at each position. **No direct 3D match here** keeps the number available to copy. Nearby parts show the area only. The numbered positions work offline. The [Sweden Parts drawings](https://sweden-parts.pl/schematy/polestar-2/?rok=2024&silnik=E400V36) open online. Check the variant and VIN before ordering.

The right front tow-eye cap [39795011](https://zouvier.github.io/polestar-2/#diagrams?q=39795011) appears at position 2 on **Front bumper cover** and position 12 on **Front grille and bumper fittings**. Both lead to the same cap. The second drawing still says **Different configuration** because it shows an open grille. Check the cap finish separately.

In a viewer built from this source, search **Parts** for `Rear ABS wheel speed sensor`. Both rear numbers select the same two sensors. The [chassis ranges](docs/STRUCTURE.md#wheel-speed-sensors) differ. Neither number confirms fit. In **Wiring**, search `7/56` for the left rear sensor or `6/57` for the [left rear lock group](docs/VERIFICATION.md#wheel-speed-and-door-locks).

Open [Wiring](https://zouvier.github.io/polestar-2/#wiring) in **Parts**. Search by model part, device ID or PDF page. Try [the front axle inverter](https://zouvier.github.io/polestar-2/#wiring?q=4%2F378) or [the rear light bar](https://zouvier.github.io/polestar-2/#wiring?q=10%2F416). Select a result to inspect it in 3D. **Results** returns to the drawing. In the other direction, open **Wiring** on a linked part.

In a local build, search **Wiring** for `centre-console-loom`. Open page 105 and select **Loom rear switch tail** under device `4/170`. Change wheels in **Views → Change wheel setup**, then choose **Parts → Results**. The viewer returns to the same row on page 105 even though page 38 lists that part too.

The index covers 60 system drawings and two fuse diagrams in [Polestar SJ 1001860P](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf). This interim US and Canadian MY24 reference spans several vehicle configurations from structure week 202317. Use the PDF page number to open a drawing. To look up a printed sheet, type `sheet 6/146`. **3D group only** shows the surrounding assembly. Use the links for orientation only. Wiring routes, connections and vehicle-specific equipment remain unverified.

Find the [center tunnel harness](https://zouvier.github.io/polestar-2/#diagrams?q=center%20tunnel%20harness) in **Diagrams** to see the sleeve, clips and five estimated branches. [Console wiring](https://zouvier.github.io/polestar-2/#wiring?q=centre-console-loom) shows the plugs, leads and rear tails by device group. The tails stop short of the rear USB case and switch panel. View all 12 pieces in **Cabin → Charging mat → Wiring**. The shared sleeve does not establish an electrical connection. [Sources and limits](docs/VERIFICATION.md#center-tunnel-harness).

Follow the estimated parking sensor branches across the [front bumper](https://zouvier.github.io/polestar-2/#wiring?q=Front_Bumper) and [rear bumper](https://zouvier.github.io/polestar-2/#wiring?q=Rear_Bumper). [PDF page 95](https://static.nhtsa.gov/odi/tsbs/2023/MC-10236792-9999.pdf#page=95), printed 94/146, shows an optional layout with six sensors at each end. The [wiring index](https://zouvier.github.io/polestar-2/#wiring?q=95) keeps the sensor positions separate from the two harness groups. The front body connection (94/512) and rear floor connection (94/541) have no known location in the model. The rear cap marks where the study ends. [Scope and checks](docs/VERIFICATION.md#parking-sensor-harnesses).

Choose [12 V fuses](https://zouvier.github.io/polestar-2/#parts?q=fuses) in **Parts** to filter by box or system. Search [rear lighting](https://zouvier.github.io/polestar-2/#parts?q=rear%20lighting), `hood 19`, `glove 25`, `TCAM` or `7.5 A`. A slot number can occur in both boxes. Open a 3D example to see a related part. Select **Results** to return to the same entry.

The [fuse index](config/fuses.json) covers all 80 positions with listed functions in the US 2024 manual, 34 [under the hood](https://www.polestar.com/us/manual/polestar-2/2024/article/22c64e4fe887d2dac0a801517ce1fb48/) and 46 [under the glove compartment](https://www.polestar.com/us/manual/polestar-2/2024/article/48dccea5e35bcf02c0a801515cf8b49a/). Another 43 positions show no function or rating. Do not assume these are available. Polestar reserves MCase replacement for a workshop. Equipment varies. The groupings and 3D examples are visual aids. Individual wiring, shared circuits and installation remain unverified.

Find the [12 V battery](https://zouvier.github.io/polestar-2/#parts?q=12V%20battery) by searching `12 V battery` or `H6 AGM`. Its [published dimensions](https://www.polestar.com/us/manual/polestar-2/2024/article/308b0a98bfc63e62c0a8015172fd2960/) describe the nominal envelope. The [external charging points](https://www.polestar.com/us/manual/polestar-2/2024/article/d6c009b8516746fec0a80151776e5bdf/) do not locate the case or its mounts. [Battery](https://zouvier.github.io/polestar-2/#battery) opens the 3D traction pack. A fuse position identifies a circuit. Use the part record for order numbers.

Select a result to compare **In context**, **Part only** and **Assembly**. Adjust **Surroundings** to see how the part sits in the vehicle. **Sources & fit** lists the evidence behind each number. **Results** returns you to the same row. Scroll through every match in one list. Search and filters stay in reach. Use **Top** to get back to the beginning. Use **Restore all** to clear isolation and hidden components.

Try [3237 1568](https://zouvier.github.io/polestar-2/#parts?q=3237%201568) for the rear USB-C module. [Polestar](https://www.polestar.com/us/manual/polestar-2/2024/article/f53ed53efc018abec0a801512e560e84/) documents the two rear ports. [SKANDIX](https://www.skandix.de/en/spare-parts/electrics/audio-communication/usb-port-usb-c-rear-tunnel-console/1094741/) and a [2024 donor listing](https://www.ebay.co.uk/itm/168678433014) support the candidate module number. Model year and equipment restrictions apply. The upper and lower sockets have separate model IDs and no identified individual numbers.

The [source catalogue](docs/VERIFICATION.md#part-number-lookup) lists **1,118 individually referenced 3D parts** on the factory wheels. There are [2 documented](https://zouvier.github.io/polestar-2/#parts?status=known), [372 candidates](https://zouvier.github.io/polestar-2/#parts?status=candidate) and [744 possible matches](https://zouvier.github.io/polestar-2/#parts?status=possible). A candidate depends on equipment or needs corroboration. A possible match may describe a related piece, a different year or a different quantity. Select one to see the specific uncertainty. The [4,399 unidentified parts](https://zouvier.github.io/polestar-2/#parts?status=unknown) keep their model IDs.

**Kits & units** jumps to [58 kits](https://zouvier.github.io/polestar-2/#parts?status=kits) and [2,180 separate entries](https://zouvier.github.io/polestar-2/#parts?status=standalone). Try [32324575](https://zouvier.github.io/polestar-2/#parts?q=32324575) for the onboard charger and [32324662](https://zouvier.github.io/polestar-2/#parts?q=32324662) for the board marking. These entries have no individual mesh. Kit numbers apply to the set as a whole.

The [catalogue](config/part-numbers.json) contains 3,005 distinct codes including aliases, OE and manufacturer references, supplier IDs, hardware markings and a Eurocode. Several 3D parts can share a number. A hardware marking, fuse position or 3MF identifier cannot establish an OE order number. Verify vehicle fit with an authorized parts or service source before ordering.

The [US 2024 manual](https://www.polestar.com/us/manual/polestar-2/2024/article/b73395681f54a7d0c0a8015113c70838/) describes welcome lighting in daylight and darkness. The replay uses dusk and keeps the current camera. It illustrates the front guides and headlights, rear sweep, plate and selected cabin lamps. Timing and brightness are illustrative. Door handle and cargo lighting, the full vehicle timer logic and wiring are outside this demo.

Use a WebGL 2 browser. For offline viewing, download the HTML file and open it locally. Allow time for the initial load on lower-memory devices. The STEP download contains selected subassemblies.

| View | What to try |
| --- | --- |
| [Vehicle](https://zouvier.github.io/polestar-2/) | Drag to orbit. Pinch or scroll to zoom. Use the arrows, ±, or the on-screen controls. Select a part to focus, then change context opacity to see where it sits. Press F to frame. |
| [Motion](https://zouvier.github.io/polestar-2/#motion) | Open the hood, hatch and doors. Pause, reverse, or move a slider. Inspect a hinge, strut or the first 3.5° of [latch release](https://zouvier.github.io/polestar-2/#latch). |
| [Liftback](https://zouvier.github.io/polestar-2/#trunk) | Follow the [powered support](https://zouvier.github.io/polestar-2/#drive) at the roof and the [lock](https://zouvier.github.io/polestar-2/#catch) moving past its [striker](https://zouvier.github.io/polestar-2/#receiver) at the sill. |
| [Key and lamps](https://zouvier.github.io/polestar-2/#key) | Try lock, unlock, tailgate and panic. Replay [Welcome lights](https://zouvier.github.io/polestar-2/#lights) at both ends from your current angle. The red triangle runs the hazards independently. |
| [Finishes](https://zouvier.github.io/polestar-2/#colors) | Try six exterior colors or choose a custom color. Change the [seat trim](https://zouvier.github.io/polestar-2/#seats). The three finishes share a common seat shape. |
| [Battery](https://zouvier.github.io/polestar-2/#battery) | Place the case in the car, lift the cover and inspect the [module layout](https://zouvier.github.io/polestar-2/#modules), [plates](https://zouvier.github.io/polestar-2/#plates) [disconnect housing](https://zouvier.github.io/polestar-2/#disconnect) and [its recess](https://zouvier.github.io/polestar-2/#pocket). Layout and appearance only. |
| [Charging tray](https://zouvier.github.io/polestar-2/#phone) | Use Side and slide each test block down toward the dash. Show the gap or first contact. Check [USB covers](https://zouvier.github.io/polestar-2/#usb), [charger](https://zouvier.github.io/polestar-2/#charger) and [shifter sleeves](https://zouvier.github.io/polestar-2/#selector). |
| [Doors](https://zouvier.github.io/polestar-2/#trim) | Pick the door, then tap a [switch](https://zouvier.github.io/polestar-2/#switches) and move the [glass](https://zouvier.github.io/polestar-2/#window). Change the opacity to follow the motor, carriage and rails. |
| [Overhead](https://zouvier.github.io/polestar-2/#visor) | Lower a visor, open its [vanity mirror](https://zouvier.github.io/polestar-2/#vanity) and turn the visor sideways. Try the [reading lights](https://zouvier.github.io/polestar-2/#reading) and inspect the [mirror mounting](https://zouvier.github.io/polestar-2/#mirror). |
| [Driver area](https://zouvier.github.io/polestar-2/#driver) | Inspect the keys, [pedals](https://zouvier.github.io/polestar-2/#pedals) and [mats](https://zouvier.github.io/polestar-2/#mats). Lift either front mat at the inner or outer pin. |
| [Air ducts](https://zouvier.github.io/polestar-2/#air) | Trace the blue routes to the face vents and the amber routes to the glass. Use Below to inspect the air box. |
| [Cargo](https://zouvier.github.io/polestar-2/#cargo) | [Fold the backrests](https://zouvier.github.io/polestar-2/#load), move the [divider](https://zouvier.github.io/polestar-2/#divider) and export a floor section. Open the [charge flap](https://zouvier.github.io/polestar-2/#port) separately. |
| [Surface check](https://zouvier.github.io/polestar-2/#survey) | Review registered measurements against the exact component. The supplied examples are synthetic. |

## Pick a file

> **Unofficial model and print files.** For non-commercial educational visualization and prototype or display evaluation. The software's MIT license does not cover these files. No commercial asset use is authorized. Check [rights, fit and safety](#before-using-a-part) before downloading.

These downloads belong to [v2.0.0](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0). That [earlier model](docs/VERIFICATION.md#v200-stock-assembly) has 5,380 parts. Check downloads against [SHA256SUMS.txt](https://github.com/zouvier/polestar-2/releases/download/v2.0.0/SHA256SUMS.txt).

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

- **Inspect separate parts at 1:1** in `parts/P2-assembled-mm.3mf`. Keep all 5,517 parts separate and in their installed positions. Import individual STLs in millimeters.
- **Print a display model** from `print/factory20-1to24.3mf` or `print/factory20-full-mm.3mf`. Each is one solid with fixed wheels. The [digital checks](docs/VERIFICATION.md#stock-assembly-and-display-print) cover scale and mesh integrity. Printer settings, material behavior and physical fit remain untested.

## Build

Use a C++20 compiler and CMake 3.24 or later. On Apple silicon, `sh tools/bootstrap-mac.sh` sets up the local Open CASCADE dependency, builds and runs CTest. With an existing compatible Open CASCADE installation use the following from the project root.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DP2_STEP=ON -DP2_FACETED=ON
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
```

Both `preview` and `full` generate the [display models and component files](docs/VERIFICATION.md#stock-assembly-and-display-print).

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

Use the locked Node dependencies, a local Chrome browser and the Python QA environment. The seam check needs Python 3.11 or newer. The first dependency install needs network access. Both workflows below require a new output folder. Use `preview` for the viewer, samples and mesh tests or `full` for the CAD files and additional native checks. Full generation and verification can take hours. Slicing is a separate [simulation](docs/VERIFICATION.md#slicing).

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r tools/requirements-qa.txt
npm ci --prefix viewer
sh tools/generate-set.sh build/p2 review-model preview
sh tools/verify-set.sh build/p2 review-model
```

After generating all four wheel setups, run the [two optional motion checks](docs/VERIFICATION.md#checks-on-generated-motion). The [browser checks](docs/VERIFICATION.md#viewer-checks) cover part selection, retry, touch and wheel changes.

For a complete CAD run substitute `full` and a fresh directory. See the [verification record](docs/VERIFICATION.md) for the scope of each check. For registration, actual survey data and interference studies, see [measurement](docs/MEASUREMENT.md). Preserve original scans and record the model revision with each comparison.

## Serve a local copy

Run the following commands after generating `review-model`. The output is an HTML entry page and a folder of compressed geometry. Each requested group is checked against its SHA-256 digest. The browser needs localhost or HTTPS for this feature.

```sh
node viewer/stream.mjs review-model build/site
mv build/site/fast.html build/site/index.html
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/site
```

Open [localhost](http://127.0.0.1:8000/). The public site serves this layout from the `gh-pages` branch. The `main` branch holds the source. No external model service or API key is required.

To check the streamed Performance configuration, run `node viewer/stream-check.mjs http://127.0.0.1:8000/ review-model` with that server running. The test checks the face normals on both reduced lamp pocket trims, compares the downloaded windscreen STL with the local file and checks assembly reuse. To include whole-car motion, append `output/playwright/stream --motion`. This loads the full vehicle on both screen sizes. Run `node --test viewer/mesh-cache.test.mjs` to exercise eviction and interrupted loads without a browser.

## Software license

The [MIT License](LICENSE) covers only the project's original software, including the C++ generator, viewer code and tools. You may modify and redistribute it, use it commercially or sell copies. Keep the copyright and permission notices in all copies or substantial portions of the software.

The license does not cover OEM materials, logos, photos, model assets or print files. This includes CAD drawings, meshes and printable parts. Third-party dependencies keep their [own licenses and notices](docs/THIRD-PARTY.md).
