# Changelog

Entries are newest first. Dates use UTC. Viewer updates can ship independently of model downloads.

## 2027-01-02 · [PR #36](https://github.com/zouvier/polestar-2/pull/36)

Search Parts for negative battery cable or earth lead. Open the 12 V ground cable at diagram position 1 from the result or battery guide. Back returns to your search.

### Changed

- The catalog and CSV show the evidence for candidate `32359834`. US Performance fit and routing remain unverified.
- The cable has no 3D part. The nearby shroud and bin keep their own numbers. The monitor and fuse box remain separate at positions 4 and 7.

## 2027-01-01 · [PR #35](https://github.com/zouvier/polestar-2/pull/35)

Find the onboard charger in Wiring by module or board number. In Parts, use 4/221 for the 12 V battery monitor and 15/42 for the fuse box. Both shortcuts return to the reference you opened.

### Fixed

- Restored charger lookup and the two battery shortcuts after their changes overlapped. The cable drawing now distinguishes which pages show each device.
- Added a browser check for switching between the two battery searches, including keyboard focus and scroll position. These devices have no 3D link. Installed variants and fit remain unverified.

## 2027-01-01 · [PR #34](https://github.com/zouvier/polestar-2/pull/34)

Search Parts for BFB or 15/42 to find the 12 V battery fuse box. Open Wiring from the candidate or the battery guide to compare three drawings. Back returns to your search.

### Changed

- The battery fuse box appears on PDF pages 15, 67 and 68. The cable diagram also keeps its page 38 link.
- The catalog lists `32359043` as a candidate. Fit remains unverified. The box has no 3D link and no assigned fuse slots in this viewer.

## 2026-12-31 · [PR #33](https://github.com/zouvier/polestar-2/pull/33)

Search Parts for 12 V BMS or 4/221 to compare three battery monitor references. Open Wiring from any result to see both drawings, then go back to the same reference.

### Changed

- The 12 V battery guide also links to device `4/221` on PDF pages 15 and 38. Page 67 covers the fuse box.
- The catalog lists one candidate and two possible matches. The installed variant, fit and cable routing remain unverified. The monitor has no 3D assignment.

## 2026-12-29 · [PR #32](https://github.com/zouvier/polestar-2/pull/32)

Search Wiring for the onboard charger module (32324575) or its circuit board (32324662) to find three drawings. Searching OBC also finds under-hood fuse 27 by name.

### Changed

- Device `4/238` shows the documented Polestar module and board references separately on PDF pages 30, 48 and 54. Neither identifier selects a 3D part.
- Wiring and Parts accept the same common number separators. Installed revision, fit and separate board availability remain unverified.

## 2026-12-29 · [PR #31](https://github.com/zouvier/polestar-2/pull/31)

The hosted and offline viewers now show the same exterior as the parked model. The assembly, printable parts and drawings follow that shape. Shared details point to the part that owns the surface.

### Changed

- All 5,634 component IDs remain in 129 assemblies. There are 5,396 separate solids and 238 references to shared surfaces.
- The project keeps the detailed cabin, seats parked at 55% of travel and Magnesium paint. The CLI and five STEP subsets use the installed parts.

### Checks and limits

- The 1:1 parked model measures 4,618.224 mm long, 1,928.297 mm across the mirrors and 1,441.678 mm to the roof. These dimensions differ from the nominal vehicle dimensions.
- Both cargo test boxes touch the closed liftback. Print backing, thicknesses and closed edges are estimates. Physical fit remains unverified.

## 2026-12-28 · [PR #30](https://github.com/zouvier/polestar-2/pull/30)

The hosted viewer keeps the full cabin visible before, during and after Motion. The first view takes longer to load. The README now shows the car in Space.

### Changed

- The assembled car loads all 1,577 cabin parts and 335 nearby parts from the start. Opening the hood no longer changes the steering wheel, seats or trim behind the glass.
- The README explains how to inspect parts, move panels and take measurements. Choose Colors → Space to match the image. The default paint remains Magnesium.

### Checks and limits

- The first view loads about 121 MB of model data, up from 15 MB. After the first full Motion in the stock configuration, both versions have loaded the same 305 MB of model data.
- Desktop and emulated touch checks covered selection, motion, pause, reset, section cuts and exploded views. Small rendering differences can remain around windows and trim. Physical fit remains unverified.

## 2026-12-28 · [PR #29](https://github.com/zouvier/polestar-2/pull/29)

The hosted viewer keeps the same exterior when you select a part or switch tools. Both front seats now start farther back to line up with the fixed belts.

### Changed

- Views, Parts, Motion, Explode and Section share the same exterior. Selecting a surface keeps your viewing angle. Use Fit part to zoom in or Surroundings to fade nearby parts.
- Both front seats start and reset at 55% of travel. The sliders keep their full range. Buckles move with the seats while the webbing and anchors stay fixed.
- The viewer adjusts the door seals, pillar trim and liftback hardware for the displayed body. Measure and Section use the visible surfaces. Surface checks and saved studies use the original components.

### Checks and limits

- Desktop and emulated touch checks covered selection, moving parts, cuts and reset. Shared surfaces can represent an assembly. Display alignment is approximate and preview parts can overlap.
- The model data, standalone viewer and exports stay separate from the streamed exterior. Existing asset permissions and software notices still apply.

## 2026-12-28 · [PR #28](https://github.com/zouvier/polestar-2/pull/28)

The assembled car has a new exterior. Both raised stars follow your paint color. Select a surface to inspect the corresponding part or assembly in the procedural model.

### Changed

- The hosted viewer streams the exterior separately. The front keeps the original sensor assembly. The trim meets the painted panels beside both rear doors, and the rear plate still reads ZOUVIER.
- The viewer keeps the existing handles, side markings, wheels, tires, brakes and underbody. Measurements, sections, motion, isolated parts, the standalone viewer and exports use the procedural model.

### Checks and limits

- Desktop and touch checks covered selection on both sides. Full-detail checks covered the underside edges and inner liftback panel. Reflections can differ between lamps.
- The streamed surfaces and appearance data are adapted with permission. The software license grants no rights to those assets. The display does not establish physical fit.

## 2026-12-28 · [PR #27](https://github.com/zouvier/polestar-2/pull/27)

The hood now has a flatter center and sharper corners above the headlights. A narrow seam runs under each rear quarter trim, and the rear plate reads ZOUVIER.

### Changed

- The assembled view reshapes the hood, lamp surrounds and bumper. The painted panels now reach closer to the fixed trim beside both rear doors.
- The lettering sits on the existing plate insert. Paint, part IDs and the original geometry in technical views stay the same.

### Checks and limits

- In full detail, the mean vertical gap under the trim fell from 15.05 mm to 2.51 mm at 65 sample points per side. These are visual estimates in the viewer. They do not establish physical clearance.
- Desktop checks covered preview and full detail. Phone checks used touch emulation. Some surfaces still intersect within individual parts. A small glint can appear at the tow cover seam in quick preview.

## 2026-12-28 · [PR #26](https://github.com/zouvier/polestar-2/pull/26)

Inspect the charging indicator or DC cap from the charge port. In the charging preview, switch from Early to Near full to see the green pulses slow down.

### Changed

- Search Parts for “charging indicator” or “DC cap” to find each part directly. “Charge port LED” is now an exact alias for the indicator.
- The guide updates when you switch between Pocket and Hinge, even with the door paused.

### Checks and limits

- Desktop and phone checks covered both parts, search, keyboard and touch controls. Reduced motion keeps the light steady.
- The pulse speeds are illustrative. The viewer uses no live vehicle data. The indicator’s OE number remains unknown. The cap’s possible reference is 32265998.

## 2026-12-27 · [PR #25](https://github.com/zouvier/polestar-2/pull/25)

Turn the assembled car to the side to see the crease across both doors and the roof taper into the hatch. Isolate a part or open Measure to see its original shape.

### Changed

- The hood slopes into the nose. The lamp surrounds, side glass and lower trim follow the new contours. Paint, lighting, camera settings and part IDs stay the same.
- The viewer changes only the assembled display. Section, Motion and Explode use the original geometry. The model files and downloads are unchanged.

### Checks and limits

- Desktop and phone checks covered part selection, isolation and the return to the assembled view. Mesh checks found no new flipped or collapsed triangles.
- The contours are visual estimates. They do not establish physical fit or clearance.

## 2026-12-27 · [PR #24](https://github.com/zouvier/polestar-2/pull/24)

In Wiring, open page 129 and compare the leads under 10/314 and 10/415. Open the liftback to see which lead moves and which stays on the body.

### Changed

- The stock model now has 5,634 parts. The 35 additions include four lamp leads, cargo floor supports and mounts for the front extensions, drive shelf, rear liners and plate light.
- The hood, liftback and windshield seal have revised profiles. In Diagrams, try 32319766 for the driver’s window and mirror controls. The possible front side sensor retainer numbers now point to the sleeves.
- Native STEP now covers more lamp, brake and front belt parts. The simplified display prints are unchanged.

### Fixed

- Back fits the vehicle in view after a Wiring close-up. It keeps your camera angle and leaves a manual zoom or orbit alone.
- If you press Escape while a part loads and the request fails, the view controls now match the model still on screen.

### Checks and limits

- All 54 native tests passed, including both optional motion checks. The stock STEP file reopened with 3,514 solids. Another 2,120 parts have meshes only.
- Installed overlap checks passed on four wheel setups. Parts still cross in Explode. Lowering just the rear liner flaps by 24 mm hits both tires. The leads have unassigned ends. Mounts and wiring are estimates. Physical fit remains unverified.

## 2026-12-27 · [PR #23](https://github.com/zouvier/polestar-2/pull/23)

In Wiring, search for 94/512 to inspect the front parking lead or 94/541 to see the rear socket, grommet and clip. Open a door to see the cable jacket and its three saddles move with it.

### Changed

- The model keeps all 5,572 IDs and adds 27 parts. The two inner front seat lift pins have stops. The cargo floor drawing now includes the rear lead.
- The rear plate has a revised carrier and fasteners. In Diagrams, try 32266081 to inspect the right steering wheel controls together. Copy preserves text you selected by hand.

### Checks and limits

- Installed overlap checks passed with four wheel setups. Parts can still cross in Explode. Wiring and mounts are estimates. Pin assignments and physical fit remain unverified.
- At 320 pixels, use the drawing buttons for tiny grouped switches. Bright trim remains visible above the plate. Native STEP covers only part of the model.

## 2026-12-27 · [PR #22](https://github.com/zouvier/polestar-2/pull/22)

In Diagrams, search for 32334084. Choose position 2 to see the front passenger window switch or position 4 to see both rear switches. In Explode, each wheel speed sensor now moves with its screw and short lead.

### Changed

- The stock model keeps all 5,568 IDs. Four plugs with short leads bring the count to 5,572. Two bands mark where each lead stops.
- The hood rolls down over the lamps. The door trim has new edges at the center post. Open the hatch to see the rear glass seal move while the roof edge stays in place.
- The source ZIP includes the changelog and contribution guide and can be packed from files dated before 1980.

### Checks and limits

- Four wheel setups passed the installed overlap checks. Parts can still cross in Explode. The fixed-wheel display print leaves out the four leads.
- The four right-side gauges met the gap targets on the panel meshes but fell short on the smooth surfaces. Wiring and mounts are estimates. Physical fit remains unverified.

## 2026-12-27 · [PR #21](https://github.com/zouvier/polestar-2/pull/21)

In Diagrams, search for 32208554. Open each drawing to see where the same brace fits around two different coolant pumps in the model. If a wheel change fails, the retry message leaves the selected part in view.

### Changed

- The stock model keeps all 5,517 IDs and adds 51 parts, including the tank, three pumps, tray supports and door lock leads. In Wiring, 10/243 and 10/244 select the rear opener lights.
- Six assembly views keep related pieces together. Fit leaves room for phone controls. The 3MF writer streams compressed data, and the door print sample keeps shallow bends.
- The manual Copy instructions disappear when the text is no longer selected.

### Checks and limits

- Checked all four wheel setups for overlap in the installed position. Parts can still cross in Explode, and the tank cap hits the surround on a straight lift.
- Checked assembly views on emulated phones and compared both halves of the door and hood samples digitally. Mounts and wiring are estimates. Connector and physical fit remain unverified.

## 2026-12-27 · [PR #20](https://github.com/zouvier/polestar-2/pull/20)

In Parts → Wiring, search for 7/56 to see the left rear wheel speed sensor or 6/57 for the left rear door lock group. Change wheels and choose Results to return to the same row.

### Changed

- After a wheel change, Diagrams keeps the exact reference you chose and Copy uses that number. If the reference is gone, Diagrams clears the choice.
- The stock model keeps all 5,433 part IDs and adds 84 parts, including sensor screws, door lock plugs and tray hardware. The hood, roof, glass and door edges have new profiles.
- Swipe vertically to scroll Explode. Drag sideways to move a slider. STL downloads keep each part in its installed position.

### Checks and limits

- Four wheel setups passed the installed overlap checks. Parts can still cross in Explode, and lamp screws can hit trim on the way out. Mounts and loom routes are estimates. Physical fit remains unverified.
- Checked Wiring returns on desktop and emulated phones. At 320 × 568, controls can cover part of the isolated valve core. Use full detail to inspect the glass seals.

## 2026-12-27 · [PR #19](https://github.com/zouvier/polestar-2/pull/19)

In Parts → Diagrams, try 30622925 and 31308581. Both lead to the same sill screws. Each keeps its own confidence label. Back returns to the number you chose.

### Fixed

- Repeated numbers now link to the parts shown at each drawing position. If a part fails to load, you can retry from the same row.
- The right tow-eye cap appears on both bumper drawings. The open grille still carries a different configuration warning.

### Checks and limits

- Checked selection and return on desktop and emulated phones, including offline use. Tested a failed load and retry in the streamed viewer.
- The 50 window carrier bolts and the lower charging inlet cap have possible matches only. Confirm the equipment and physical fit separately.

## 2026-12-27 · [PR #18](https://github.com/zouvier/polestar-2/pull/18)

Open Cabin → Charging mat → Wiring to inspect the center console loom. Zoom in on the three front plugs or the two capped rear ends. Choose Loom only to hide the console.

### Added

- The cutaway shows 12 fixed pieces. Three plugs meet the modeled sockets for the charger, switches and selector. The rear ends stop short of the USB and seat heater controls.
- Wiring links eight pieces to device groups in SJ 1001860P. The sleeve and three clips have assembly links only.

### Checks and limits

- Checked the plug seats and rear gaps in the model. The route is an estimate. The harness option, pin assignments and physical fit remain unverified.
- The native STEP set and v2.0.0 downloads still omit the loom.

## 2026-12-27 · [PR #16](https://github.com/zouvier/polestar-2/pull/16)

In Parts, open Wiring and search for Front_Bumper or Rear_Bumper to follow the estimated parking sensor harness across each bumper. Select a sensor separately to see its position.

### Added

- Inspect four new sockets behind the lower front sensors. A bridge joins the two rear branches. The stock model gains 41 parts.
- Find both harness groups on page 95 alongside the twelve sensor positions. The two connections to the car have no known 3D location.

### Checks and limits

- Checked four front sensor seats, six rear bores and 59 harness interfaces in the model. Tested Wiring and Diagrams on desktop and phone, including offline use.
- The geometry and wiring routes are illustrative. Physical fit, fitted equipment and pin assignments remain unverified. The rear cap marks where the model ends.

## 2026-12-27 · [PR #15](https://github.com/zouvier/polestar-2/pull/15)

Parts now includes **Diagrams**. Look up 4,139 numbers on 237 assembly drawings, copy the number at a position and follow a 3D reference or wiring link.

### Changed

- Try **31108768** for a possible left front door glass run. The viewer keeps your place on the diagram when you return from the part.
- Search **32301649** for a front bumper harness. The diagram lists the options separately and links to the related circuits.
- Search and positions work offline. Source drawings and the electrical journal open online.

### Checks and limits

- Checked every recorded position and tested selection, copying and return on desktop and phone.
- Nearby parts help locate an assembly. Only a matching drawing and code can supply a numbered 3D reference. Confirm the equipment and VIN before ordering.

## 2026-12-27 · [PR #14](https://github.com/zouvier/polestar-2/pull/14)

The Part numbers tab now links 1,060 components on the factory wheels. A search shows the evidence for the number you entered, including related kits and separate units.

### Changed

- Browse 58 kits and 2,183 separate references in the same scrolling list. Open a result to check the source and equipment details.
- Keep confidence labels consistent in search results, part records and the exported catalogue when a part has several numbers.

### Checks and limits

- Checked all 5,380 component records and compared 7,888 exported reference rows on desktop and phone.
- The linked components include 2 documented matches, 368 candidates and 690 possible matches. Check the year, market, fitted options and side before ordering. A kit number applies to the complete set.

## 2026-12-27 · [PR #13](https://github.com/zouvier/polestar-2/pull/13)

Parts now has a Wiring tab. Search by name, device number or drawing page, then jump between a part in the car and its electrical drawing. Fuse details also link to the relevant pages.

### Added

- Search 58 system drawings and two power distribution sheets. Return to your place in the list after inspecting a model part.
- Connect 80 listed fuse positions to their source pages. Keep the other 43 positions visible without assigning a function.

### Checks and limits

- Checked 223 device references against Polestar Service Journal 1001860P. Tested both directions on desktop and phone in the streamed and offline viewers.
- The interim drawings cover multiple configurations. An assembly link shows the surrounding equipment. It cannot establish the fitted option, connector, pinout or cable route on an individual car.

## 2026-12-27 · [PR #12](https://github.com/zouvier/polestar-2/pull/12)

The black trim now lines up with the door openings. The outer tail lamps sit against a continuous dark border, and the power labels stay legible in the first view.

### Fixed

- Shape the door molding ends around their opening paths. Keep the wheel flares, sill and hinge posts separate from the moving doors.
- Close the sightlines behind the outer lamp covers and tighten the front fog lamp surrounds. Preserve thin panel edges in the initial preview.

### Checks and limits

- Compare matching views and measure both sides. All 5,380 stock component IDs remain. The dimensions are estimates. Check physical fit on the vehicle.
- Use the online viewer for the revised STLs. The v2.0.0 downloads retain the previous parts.

## 2026-12-27 · [PR #11](https://github.com/zouvier/polestar-2/pull/11)

Choose Part numbers to browse 325 referenced 3D parts, 15 kits and 139 separate entries on the factory wheel setup. Possible matches now show what remains uncertain.

### Added

- Search by printed code or alias, including onboard charger assemblies, circuit boards, telematics hardware and accessory sets. Jump to kits and units without paging through results.
- Clearly mark 44 possible matches in the list, part details, C++ reports and CSV. Check the year, market and exact piece before relying on a number.

### Checks and limits

- Test shared numbers, wheel changes, unassigned kits, hardware labels, leading zeroes, mobile navigation and CSV exports. All 404 distinct codes are research references. Physical fit remains unverified.

## 2026-12-26 · [PR #10](https://github.com/zouvier/polestar-2/pull/10)

The car keeps the same shading while you rotate, pan or zoom. The windscreen, seats and body no longer change brightness when you stop dragging.

### Fixed

- Keep contact shadows and color processing consistent through camera movement. Retain the existing fallback for unsupported graphics hardware.
- Check every rendered frame during desktop and touch rotation and zoom. Reflections still respond to the viewing angle.

## 2026-12-26 · [PR #9](https://github.com/zouvier/polestar-2/pull/9)

Welcome lights now plays the white front lights and red rear sweep together without changing your angle or zoom. Use Front and Rear when you want to switch views.

### Changed

- Added dusk illumination to the plate and selected ceiling and footwell lenses. Timing and brightness are illustrative. Door handles and cargo illumination are outside this demonstration.
- Checked the rendered lights from both ends, camera position, replay, reduced motion, lock, unlock and hazards in desktop and touch browser tests.

## 2026-12-26 · [PR #8](https://github.com/zouvier/polestar-2/pull/8)

Parts now scrolls through every match in one list. Search and filters stay in reach, Top jumps to the beginning, and Results returns to the row you opened.

### Changed

- Removed range selectors and page buttons for the full car, individual assemblies and filtered searches. Kept category browsing, keyboard focus and CSV download.
- Tested all 5,380 stock IDs in the list, returned to deep selections by touch and keyboard, and checked the offline viewer, fuse examples, wheel options and STL output. Phone checks use browser emulation. No geometry changed.

## 2026-12-26 · [PR #7](https://github.com/zouvier/polestar-2/pull/7)

Search all 80 assigned US 2024 fuse positions in Parts and filter by box or system. Try H6 AGM for the 12 V battery dimensions, or choose Battery for the 3D traction pack.

### Added

- Linked the [fuse index](config/fuses.json) to the [hood](https://www.polestar.com/us/manual/polestar-2/2024/article/22c64e4fe887d2dac0a801517ce1fb48/) and [glove compartment](https://www.polestar.com/us/manual/polestar-2/2024/article/48dccea5e35bcf02c0a801515cf8b49a/) tables. The 43 positions without a listed function have no inferred rating or use.
- Added a [12 V battery reference](https://www.polestar.com/us/manual/polestar-2/2024/article/308b0a98bfc63e62c0a8015172fd2960/) and visual examples for 36 fuse entries. Installation, wiring, mounting and physical fit remain unverified.

### Fixed

- Kept 12 V battery searches separate from numbered traction components. Returning from an example restores the exact slot even when several entries share one part.

### Checked

- Compared both tables and checked lookup, filters, navigation, motion and individual exports in Chrome on desktop and an emulated phone. No changes to geometry or release downloads.

## 2026-12-26 · [PR #6](https://github.com/zouvier/polestar-2/pull/6)

Choose 12 V fuses in Parts to explore six US 2024 manual entries. Search for rear lighting to compare both listings, or try 3237 1568 for the rear USB-C module.

### Added

- Each [fuse reference](config/fuses.json) links to its manual table and keeps its enclosure, slot, function, rating and type. Seven existing parts provide visual examples.
- Added candidate 32371568 for the rear port module. The [stock catalogue](config/part-numbers.json) now has 78 referenced components. The individual sockets remain unidentified.

### Changed

- Clarified the evidence for the removable charging mat and kept its number separate from the electronics.

**Tests.** Checked duplicate labels, slot identity, optional equipment, number variants and filter counts. Compared seven isolated parts and their STL downloads with the model on desktop and in touch emulation.

**Known limitations.** The manual covers multiple equipment options. The cargo outlet and exact USB module fit are unconfirmed. The entries establish no wiring, circuit relationships or service procedures. The v2.0.0 downloads are unchanged.

## 2026-12-26 · [PR #4](https://github.com/zouvier/polestar-2/pull/4)

Both windshield covers are wider through the middle. The door seams stay visible and the covers remain fixed as the doors open. Search for windshield trim in Parts to inspect either side or download its updated STL.

### Changed

- Reworked the two A-pillar covers and their folded edges. The windscreen, seals, doors and motion paths retain their previous shapes and positions.
- Picking a cover in Parts starts on its side of the car. Its assembly label now includes the roof rail.
- Added the existing model-use notice and project URL to newly generated GLB and 3MF files.

### Fixed

- Reduced the exposed strip of paint beside both front doors. The model gap to the outer sash at mid-height decreased from 13.4 mm to 2.3 mm. [See the comparison and sources](docs/PILLARS.md).

**Tests.** Compared 5,380 installed STLs. Only the two covers changed. Checked matched views, closed solids, normals, five sections and 68 door positions per side, both browser downloads and export metadata.

**Known limitations.** The cover profiles are estimates. The images do not establish an exact glass contour, factory mounting coordinates or real-world clearance. The v2.0.0 archives retain their original trim.

## 2026-12-26 · [PR #3](https://github.com/zouvier/polestar-2/pull/3)

Reopen a door or revisit a recently viewed assembly without unpacking its parts on every click. The viewer still starts with the small exterior preview.

### Changed

- Keep recently used parts available and release older, unused detail after inactivity or when the tab goes into the background.
- Frame the car faster by skipping components that are already fully inside the measured view.

### Fixed

- Stop a failed load before it can move the simplified preview or overwrite the error with a progress update. Restore the previous detail and isolation controls for retry.

**Tests.** Checked repeated motion and assembly selection in desktop Chrome and emulated touch, camera framing, wheel changes, interrupted loads, memory cleanup and installed STL bytes.

**Known limitations.** The first whole-car motion still loads full geometry. Revisiting older parts may require unpacking them again. Timing and memory use depend on the device.

## 2026-12-26 · [PR #2](https://github.com/zouvier/polestar-2/pull/2)

Browse Parts by vehicle area or assembly. Search 77 components by reference, then switch between the part, its assembly and the car.

### Added

- Eight vehicle areas cover all 61 categories. The assembly list groups parts that move or fit together.
- Added references for 70 more stock components, including A-pillar trim, door glass, Performance rims and brake discs. The wiper set and textile mat set appear separately.

### Changed

- One search accepts names, internal IDs and numbers. Filters show counts for the current search. Results show the matching code and its status. Select a part to copy the number or read the source and fit notes.
- In context, Part only and Assembly show the active 3D view. Results returns to the previous page.

### Fixed

- An old search could hide the category you just picked. A search for a windscreen could put the header ahead of the glass.

**Tests.** Checked desktop Chrome and emulated touch, keyboard navigation, category and assembly counts, search order, reference aliases, alternate wheels, isolation, CSV and a byte-for-byte windscreen STL export.

**Known limitations.** Two stock components have corroborated references and 75 have candidates. The remaining 5,303 have no identified OE or manufacturer number. Four sets are listed separately. Fit remains unverified. No geometry or archived download changed.

## 2026-12-25 · [PR #1](https://github.com/zouvier/polestar-2/pull/1)

Browse Parts by category, see examples and filter by reference status. Use Reset filters to search the whole vehicle.

### Added

- A category guide with examples from the selected model, linked lists for corroborated references, unverified candidates and unidentified components, and a separate optional kit list.
- A viewer summary from this changelog, a [contributor guide](CONTRIBUTING.md) and a pull request template.

### Changed

- Search within a category and assembly or look up a complete ID or reference across the vehicle. Results show sources, number types, applicability and confidence where available.
- Pages of up to 35 results replace the expanding list. The CSV still covers the selected configuration.

### Fixed

- A search that returns nothing inside a filter can now retry across the vehicle without losing the query.

**Tests.** Chrome desktop and emulated touch checks covered the guide, keyboard navigation, combined filters, paging, normalized numbers, optional kits, unloaded part inspection, isolation, CSV and an exact STL comparison. The stock model has 5,380 IDs across 61 categories. One ID has a corroborated reference, six have candidates and 5,373 are unidentified.

**Known limitations.** References do not verify fit. This update changes no measurements, model geometry or archived downloads. Phone checks used browser emulation.

## 2026-12-25 · [v2.0.0](https://github.com/zouvier/polestar-2/releases/tag/v2.0.0)

The model release includes the C++ generator, offline viewer, separate parts, drawings and print files.

**Tests and limits.** See the [verification record](docs/VERIFICATION.md) for digital checks. Physical fit and safety remain unverified. The archived viewer predates the [lighter online preview and reference search](https://github.com/zouvier/polestar-2/commit/55421bdd8cdf036676d344ff32659b93cd09c3f6).
