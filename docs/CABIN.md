# Seats, tunnel console and driver controls

All coordinates are millimeters in the installed vehicle frame. The working configuration is US, left-hand drive, with Pilot, Plus and Performance. These numbers describe the reconstruction. A matching photograph, a clean digital sweep or a reopened STEP file cannot establish vehicle fit. No restraint, rail, wiring, alarm or airbag installation is specified.

For the checks below, [generate a local copy](../README.md#generate-the-viewer-and-verify-the-set) in `review-model`. Scene links open an [earlier hosted viewer](../README.md#inspect-it). Use the matching local offline file or stream to inspect these parts.

## Separating the parts

- `seat-mechanisms.step` contains the modeled front floor bridges, anchors, channels, runners, lift parts, drive components, pressed tray, springs and retainers. The carpet has real openings. The floor pan is a separate part. Use the mesh assembly for the cushions, upholstery, switches and parked belt webbing.
- `console-inserts.step` contains the two wells, cup deck, insert, finger profiles, release pieces, cassette, liner, pad, support, socket carrier, charger bezel, housing, plate and arm pad runners. The [center tunnel harness](VERIFICATION.md#center-tunnel-harness) has its own 12-piece `console-loom.step` in a full build. Use the component meshes to inspect wires, trim, hinges and switches together.
- In the inspector, select a part in the parts list and isolate its assembly. The assembly remains in its installed frame. Moving the controls is for examining the geometry. Individual STL downloads use the installed pose. Use `p2 pose` to save a posed assembly.

## How the rails were reconstructed

The [32338541 runner listing](https://aletoparts.com/detail/passenger-seat-runner-right-polestar-2-21-25-electric-without-frame/) and its [numbered mat](https://aletoparts.com/uploads/detail-hd/c24/6af2eac2c9c24.jpeg) show a loose right rail on its side. I picked 30 grid intersections on a 1392 × 783 image and assumed 50 mm between successive five-unit marks. The robust planar fit has 1.49 px median and 6.00 px peak residual at those picks. Those values only describe the grid. The rail is above the mat. Assuming a parallel plane and centered pinhole camera gives this sensitivity.

| Height assumed above mat | Hole spacing | Overall span | Mean slot spacing |
| --- | --- | --- | --- |
| 0 | 477.4 | 539.2 | 22.5 |
| 20 | 456.3 | 515.3 | 21.5 |
| 40 | 435.2 | 491.5 | 20.5 |
| 50 | 424.6 | 479.5 | 20.0 |
| 60 | 414.0 | 467.6 | 19.5 |

The model uses 426 mm between holes. This is a working choice within the range. Dividing distances on the axis by the same apparent hole spacing cancels a common plane height. At that chosen scale the 15 window centers fit a 20.086 mm spacing beginning 59.916 mm after the forward hole. Maximum deviation from that line is 1.50 mm. The model uses 20.1 and 60. It puts the two end features 29 mm aft of the first hole and 41 mm ahead of the last hole. Correspondence of those two features to spindle supports is inferred. Out-of-plane features, distortion and nonparallel surfaces break the ratio assumption.

The [first dismantled driver frame](https://www.ebay.com/itm/377331320882) and [second frame](https://www.ebay.com/itm/127799296112) are advertised for earlier cars. In [A5](https://i.ebayimg.com/images/g/~EoAAeSw3iVqT5yW/s-l1600.webp) and [B6](https://i.ebayimg.com/images/g/2FEAAeSwJfBp1ntM/s-l1600.webp), the four picks per frame approximate the seat mounting rectangle. Varying focal length from 650 to 1100 pixels at 914 × 609 gives width to length ratios about 0.97–0.99 and 0.93–0.97. The largest trial focal lengths in B6 also depart farthest from perpendicular axes. The model ratio is 410/426. [The stripped inclination view](https://i.ebayimg.com/images/g/vpwAAeSwkXBp1ntM/s-l1600.webp) and the [paired seat underside](https://cdn.pacificmotors.com/parts/277499927679/set-front-rear-left-right-seat-np02-nu03-weavetech-slate-rfa000-polestar-2-20-22-14.jpg) inform the spring layout, perforated beam, motor, controller and cross shafts. The inside of the gearboxes, threaded engagement, wiring routes, upholstery loads and anchors remain unresolved. The two sides use mirrored mechanism layouts.

In `include/p2/seat_tracks.hpp` the model hole rows are X1815 and X2241. The rail pairs sit at signed Y174 and Y584. The 216 mm study stroke is a manual packaging choice. The front seat and rear fold are coupled in the viewer to avoid model interference. A rear fold limits the front seat on that side to 40 percent of the trial travel. A slide farther aft returns that backrest upright. This rule describes the inspection tool.

Search **Parts** for `32260827 left` or `32260827 right`. Position 17 on the [left power seat base](https://sweden-parts.pl/schemat/zawieszenie-siedzenia-regulacja-elektryczna-lh-p-033108502700-10900c8af89022010) and [right power seat base](https://sweden-parts.pl/schemat/zawieszenie-siedzenia-regulacja-elektryczna-rh-p-033108502750-10900c8af8902d419) links to the corresponding **Plinth**. The number is a candidate for the pressed cushion tray only. The extension pan, wire mat and clip are separate.

Each tray moves with its seat above the fixed tracks. On each [inner front lift pin](../tests/lift_stop.cpp), a flange sits between the inner lift rail and cross tube. With both held in alignment, the centered pin has 0.15 mm of travel each way before the flange meets a stop. The other six pins lack that flange. None of the eight pins has an assigned number. The model does not establish rail retention, access for removal or powered lift motion.

## Console cross-checks

Polestar’s [2024 US tunnel console](https://www.polestar.com/us/manual/polestar-2/2024/article/0374e67e682c294bc0a8015118e53a90/) places a removable holder below the sliding armrest. Follow the manual’s warning about the alarm sensor under the holder. The model omits that sensor and its keep-out volume. The [open US 2024 unit](https://cdn.pacificmotors.com/parts/286931955435/front-center-console-armrest-assembly-w-vents-charcoal-oem-polestar-2-2024-8.jpg), [closed view](https://cdn.pacificmotors.com/parts/286931955435/front-center-console-armrest-assembly-w-vents-charcoal-oem-polestar-2-2024-4.jpg) and [selector](https://cdn.pacificmotors.com/parts/306598125625/transmission-shifter-gear-selector-lever-switch-w-trim-32335832-polestar-2-2024-5.jpg) constrain orientation, opening order and proportions.

The [marked 31694720](https://cdn.autoriven.eu/orig/18814438611_5.jpg), [open underside](https://cdn.autoriven.eu/orig/18814438611_3.jpg), [insert on grid](https://aletoparts.com/uploads/detail-hd/ef5/68b958da14ef5.jpeg) and [loose 32226076](https://aletoparts.com/uploads/detail-hd/417/6945654def417.jpeg) rule out a completely boxed insert. The grip reliefs, low bridge under the handle slot, sleeve, retaining wires and divider are independent of the outer storage cassette. The [charging pad](https://aletoparts.com/uploads/detail-hd/04e/6945699ee904e.jpeg) and [underside](https://aletoparts.com/uploads/detail-hd/892/6945699f40892.jpeg) inform the split tray and tabs. The [32226169 armrest](https://aletoparts.com/detail/polestar-2-21-25-center-console-armrest-gray/) shows a [wide cover and narrow hinge neck](https://aletoparts.com/uploads/detail-hd/d28/6964a6cdcbd28.jpeg). The rails inside are a working interpretation. The lid opens through 99 degrees about (2455, 0, 726). The pad can slide forward 68 mm. These are study values.

I checked the ratio of the storage opening’s length to its width by extending the four straight edges into a tangent rectangle and varying focal length from 0.7 to 1.1 times the longer image dimension. The [installed opening](https://www.protonord.no/cdn/shop/files/polestar-2-koppholder-ppo-fs-t-p-0469-s-protonord-protonord-183614.jpg?v=1750385417&width=1200) suggests 1.10–1.13. This is an accessory photo, used only for the surrounding rim. The US open view gives 1.04–1.11 and the bare cassette gives 1.21–1.33. They show different trim levels and perspectives. The prior 192 × 136 cavity was too long for these observations. The revised choice is 154 × 136. Reproduce the projections with `.venv/bin/python tools/cabin-photos.py`.

| Digital feature | Location or test in mm |
| --- | --- |
| Floor liner | Flat area at Z567.6, border at Z570 |
| Box at Z651 with insert removed | X2239–2393, Y−68 to +68, trial corner radius 19 |
| Fixed cup | X2172, Y0. Centered rigid vertical probe from Z591 to Z699 meets the four fingers around Ø72.5 |
| Removable cup | X2325, Y0. Centered probe from Z571 to Z689 meets the fingers around Ø74.9 |
| Empty storage height | With the lid closed and retracted, 986 vertical samples in the inner region give 126.4 to 139.2. Corners and wall features excluded |
| Removal | All 12 insert pieces follow a vertical 160 mm inspection stroke with the lid fully raised. The catches are rigid. Releasing a real clip is outside this model |

The two digital probe limits depend on height, alignment, grip shape and the model’s rigid assumption. Neither is a real bottle size limit. For a bin accessory, measure the actual rim, wall draft, corner radii, bottom mat, latch sweep, slide envelope, finger travel and insertion route before drawing its interfaces. Retain service access and verify with a removable low-cost template. The [survey workflow](MEASUREMENT.md) explains how to register measured points.

## Charging tray, controls and phone placement

Use **Cabin → Charging mat**, or append `#phone` to the viewer URL. Choose **Side** to see the charger below the control strip. The ledge and the mat share one rotated frame. Travel toward the dashboard lowers the block. On this left-hand-drive model the phone is beside the driver. Both sockets are on the passenger side. The raised stop and two tabs are at the nose end. The charging mark and play/pause dial are at the seat end.

**USB-C covers** (`#usb`) lifts both lids. Select one lid or its button to reverse it. Only the two movable faces turn. The short backing strips stay fixed. The [donor close-up](https://i.ebayimg.com/images/g/5PEAAOSwV85mV5qq/s-l1600.jpg) shows transverse sockets. A [white frame identifies the media port](https://www.polestar.com/us/manual/polestar-2/2024/article/f53ed53efc018abec0a801512e560e84/). The model approximates each fold with a pin and a 104° arc. This is a visual control. The hinge construction, port depth and stop angle have no measured basis.

Search **Parts** for `centre-console-front-socket-backing-strip`. This single strip behind the housing receives two screws. It is separate from the two short cover strips. The [socket check](../tests/socket_seats.cpp) found 5.76 mm of straight reach and 0.52 mm to the blind end for each screw. The bores are smooth. The model gives no thread, grip or preload specification.

**Under tray** (`#charger`) highlights 16 parts in the local model. Nine belong to the charger and seven to the front socket, including the backing strip. Choose **Charger only** to isolate the nine. The [2024 listing](https://www.ebay.com/itm/306598126999) and [detached assembly](https://i.ebayimg.com/images/g/-nQAAOSwikFmV5q4/s-l1600.jpg) inform the arrangement. Treat 32389379 as a donor reference. [Polestar technical journal 36697](https://static.oemdtc.com/NHTSA-PDFs/MC-10239707-0001.pdf) also names hardware 32359823 in a MY24 case. Check the actual part and suffix before comparing interfaces. The [center tunnel harness](VERIFICATION.md#center-tunnel-harness) shows an estimated lead and plug at the charger header. The model omits the electrical circuit, internal electronics and charging field.

**Wiring** (`#loom`) shows all 12 loom parts inside the faded console. Choose **Front plugs** or **Rear ends** for a closer look. **Loom only** hides the console. Positions are estimates. Both rear ends stop short of the hardware.

### What the images constrain

The [loose tray](https://aletoparts.com/detail/polestar-2-21-25-wireless-charging-center-console-pad/) and [replacement mat 31689535](https://mamoparts.com/en/polestar-2-rubber-mat-charging-tray-cover-31689535) show nine rows of six raised dots. The new layout uses a 15.75 mm longitudinal pitch and 15 mm transverse pitch. The main rectangle is 170 mm wide by 160 mm long, 171 mm long including tabs. The control-side origin is (1823.35, 0, 770.77) mm. Local U points toward the nose, V toward the driver, with the normal pointing away from the contact face. The tray slopes down 38.5° toward the display in this study. The switch panel rises 8° in the same direction. The dot centers drop 78.44 mm between the first and ninth rows. A 16 mm slide along the bed drops 9.96 mm in Z.

Run `.venv/bin/python tools/tray-photos.py --out tray-study.json` to repeat the image estimates without a network connection. The script contains pixel observations and source file hashes. It fits a pinhole camera with a radial correction to 53 marks in the [underside image](https://aletoparts.com/uploads/detail-hd/892/6945699f40892.jpeg), assuming 50 mm between grid lines. A separate fit omitting 13 marks gives 1.51 pixels median error on those marks. At the grid plane the mean edges are about 171 by 160 mm. At 9 mm above it they are 165 by 154 mm. Changing only edge picks, grid picks and plane height gives the following sensitivity.

| Assumed 0–9 mm height, 256 trials | 5th percentile | Median | 95th percentile |
| --- | ---: | ---: | ---: |
| Mean width in mm | 164.9 | 168.2 | 170.7 |
| Mean length in mm | 154.5 | 157.5 | 160.3 |

These ranges exclude scale error, tilt, edge bias and part variation. The additional photos use the chosen outline for scale. Only feature ratios are independent. The images do not settle the installed angle.

### Checking the bend against installed views

Two earlier right-hand-drive views from [CarExpert](https://www.carexpert.com.au/car-reviews/2023-polestar-2-long-range-single-motor-review) and [TotallyEV](https://totallyev.net/polestar-2-review-tesla-model-3-bmw-i4/) suggest a 47° angle between the plane across the little rubber dots and the dial face. The full dial view in [Carscoops' 2024 US gallery](https://www.carscoops.com/2023/09/driven-the-2024-polestar-2-is-now-a-faster-dark-horse-in-the-ev-segment/) suggests 46.53° when fitted separately. This is a relative angle. Assuming a level cup rim suggests about 39° of drop on the pad, with a sensitivity range of roughly 31–48°. Using the trial display lean as the datum instead suggests 32°. The selected 38.5° is a working choice. A measured vehicle datum could change both pitches.

Run `.venv/bin/python tools/selector-check.py review-model` on a working copy. The script reads the actual GLB cap rings and the upper dark bevel on the audio dial. For each image a pinhole camera was fitted to dot centers. No camera moves when the two installations are compared. The observations and camera poses in [selector.json](../config/reference/selector.json) include source URLs and file digests. Coordinates use the original pixels with the mirrored cases normalized to the same column direction. The errors below measure the nearest distance from observed lip samples to the projected circle, expressed as root mean square in pixels.

| View | Earlier 16° bend | Current 46.5° bend |
| --- | ---: | ---: |
| [US 2024, full dial](https://www.carscoops.com/wp-content/uploads/2023/09/2024-Polestar-2-Stephen-Rivers-for-Carscoops-65-scaled-e1693865811679.jpg) | 50.91 | 4.69 |
| [US 2024, partial arc](https://www.carscoops.com/wp-content/uploads/2023/09/2024-Polestar-2-Stephen-Rivers-for-Carscoops-88-scaled.jpg) | 129.39 | 9.23 |
| [Earlier Chinese image](https://p8.itc.cn/images01/20200811/9f83ca58d71e4b3b9ffc51620542285c.png) | 46.44 | 4.72 |
| Australian reference | 98.31 | 6.16 |
| UK reference | 86.37 | 3.28 |

The first comparison informed the revision. Repeating it here checks for regression. The pictures differ in focal length and resolution. None gives a physical gap, a surveyed installation axis or proof of model-year compatibility. Moving the bed alone had also caused interference with the pockets. The current pocket returns, ledge, switch panel, covers and dial share the updated installation.

### Shifter support and underside

Open **Shifter** (`#selector`) and choose **Carrier** or **Sleeves**. Rotate below the four sleeves, then adjust the surrounding car opacity. The labels follow the actual mesh. The DXF uses the local switch-panel plane. Its horizontal dimension runs along the car. A tilted plane will measure shorter if projected onto the floor.

The installed dial center is (1864, 0, 792) mm. The model applies a factor of 0.88 to the selector panel and its mounting sketch. The cover follows the same 8° deck tilt. Use the installed part or its local DXF for a layout. The unscaled sketch in the code uses a different origin.

The [loose MY24 selector seen from above](https://cdn.pacificmotors.com/parts/306598125625/transmission-shifter-gear-selector-lever-switch-w-trim-32335832-polestar-2-2024-5.jpg) and [the same assembly seen from below](https://cdn.pacificmotors.com/parts/306598125625/transmission-shifter-gear-selector-lever-switch-w-trim-32335832-polestar-2-2024-6.jpg) show the support web, four sleeve positions and the lower case. Using an assumed 244.64 × 156.64 mm panel, varying the focal length and 13–29 mm relief gives 89.0–99.5 mm longitudinal and 51.9–57.8 mm transverse spacing. The model uses a 96.8 × 56.672 mm pattern in that plane. The sleeve bores are 6.336 mm and the widest collars are 12.2496 mm across. These digits record the scaling operation. Both pictures show the same part. Neither gives a verified scale or fastener size. Measure the sleeve centers, bore, head seat, local angle and stack depth on the actual console before making anything to fit it.

`tools/selector-check.py` checks the trial pattern and rejects shifted probes. With the two native files present, it also casts 192 rays in each of `cad/console-inserts.step` and `cad/selector-support.step`. Those results compare two exports of the model. Use the negative controls in `reports/selector-check.json` to check sensitivity.

### Printing a control

```sh
build/p2 phone --bundle review-model --length 148 --width 72 --thickness 9.6 --out trial-phone
```

Print only `block.3mf`. The other solids show the block in the car or the volume swept during a move. **Show gap** and **Show contact** locate the closest pair in the viewer. The downloadable section DXF crosses that pair in tray coordinates.

| Rounded test block | Result in this model |
| --- | --- |
| 148 × 72 × 9.6 mm | Clears the lowering motion and full 16 mm slide. Smallest sliding gap about 0.46 mm. |
| 163 × 82 × 9.6 mm | About 0.03 mm remaining during lowering. Hits the mat after about 2.03 mm of slide. |

`tools/pad-check.py` reads the GLB, checks 54 raised features, both sockets, their closed and open visibility, both pin axes and the separate backplate. `tools/travel-check.py` cross-checks the swept volumes and first contact against the installed STL parts. Each segment is a translation with fixed orientation. The model leaves out camera bumps, flexible cases, loose cables, temperature and pad compression. A model gap smaller than the uncertainty cannot predict actual fit. Follow the [manual for wireless charging](https://www.polestar.com/us/manual/polestar-2/2024/article/70b58a919711d26cc0a8015111332ec6/).

## Independent readback

Run `.venv/bin/python tools/seat-track-check.py review-model` and `.venv/bin/python tools/console-check.py review-model` from the project root. Both read back the actual GLB. They report geometry in the source frame with the GLB and motion hashes. Their controls include 60 rail windows, 72 bores with ring witnesses, 101 guided positions, two digital cylinder sizes, the spindle and both runners, and holder extraction. `tools/motion-check.py` checks moving pairs against the rest of the car. These tests sample discrete positions.

The [front head restraint design](../src/seat_trim.hpp) sets the top at Z = 1,300 mm. The [seat track check](../tools/seat-track-check.py) samples both posts and collars on each seat and checks the closed ends of all four sockets. The crown height, bore positions and depths are estimates. The position of the rear row and its head restraints still needs a vehicle check.

## Zinc Nappa and the manual extension

The selected finish is Zinc Nappa. Use **Colors → Seats** to see it or choose Slate or Charcoal. The finish selector also changes the trim and stitching. All three previews share one modeled seat shape. The default body color is Magnesium. The palette is illustrative and is unsuitable for matching dyes, paint or grain.

The [front doorway](https://us-west-2.graphassets.com/ALxjZdtQIQOudrzeO6hSgz/OISixdS0RfuVv2n6hdAw), [2024 review](https://www.thedrive.com/car-reviews/2024-polestar-2-review) and [Polestar Nappa image](https://www.polestar.com/dato-assets/125404/1720168255-08-1-polestar-2-upgrades-plus-pack-nappa-front-ventilated-seats-d.png) inform the forward curl of the head restraints, covered cushion drops, lighter trim, split rear backs and hinge openings. The named pieces in `seat-returns.step` carry separate trim around the frame. The covering, seams and ventilation appearance do not establish stitch spacing, internal airflow paths, wiring or occupancy sensor locations.

The [removed slate set](https://cdn.pacificmotors.com/parts/277499927679/set-front-rear-left-right-seat-np02-nu03-weavetech-slate-rfa000-polestar-2-20-22-1.jpg), [cushion](https://cdn.pacificmotors.com/parts/277499927679/set-front-rear-left-right-seat-np02-nu03-weavetech-slate-rfa000-polestar-2-20-22-5.jpg) and [pocket](https://cdn.pacificmotors.com/parts/277499927679/set-front-rear-left-right-seat-np02-nu03-weavetech-slate-rfa000-polestar-2-20-22-12.jpg) are earlier donors. The [US 2024 interior](https://hips.hearstapps.com/hmg-prod/images/2024-polestar-2-dual-motor-113-666750065a07c.jpg) helps distinguish the dark shoulder bands and gold straps. Those donors inform the underlying shapes. The owner specified Nappa. The exact leather color and switch equipment remain unconfirmed.

The reconstruction separates the covers, shaped pads, seam returns, open-channel frame, upper bridges, head restraint pads with two posts, pocket surround, open net, buckle, switches and fascia. The side controls follow the [power controls](https://www.polestar.com/us/manual/polestar-2/2024/article/30a741c7539b003ec0a801515ab0826d/) and [lumbar adjustment](https://www.polestar.com/us/manual/polestar-2/2024/article/8cb45f7c539b0704c0a8015177c0d41f/) in the US manual. [Its extension handle](https://www.polestar.com/us/manual/polestar-2/2024/article/07fcbfc4539b056ec0a801514a8929c4/) moves with the pad. In the viewer the seat slide carries a second movement of 48 mm, on two separate blades per seat. That travel is an assumption.

A camera fit to oblique donor photos consistently favored a wider back. Simply scaling the original by 10% struck the arm pad. The revised width increases from the shield upward, reaching about 468 mm near Z795 and 440 at Z920. The end of the arm pad turns back toward the door and the lower post lining has a new return. These are coordinated design estimates. Camera pose, fore-aft setting and back inclination remain uncertain. Check a real seat at both travel stops, especially near the outboard wing.

## Front belt construction

[Polestar’s 2022 workshop illustrations, pages 10–16](https://www.polestar.com/dato-assets/11286/1641931722-kr-main-parts-removal-installation-manual.pdf#page=11) show the upper loop and runner, two screws at a second guide and a housing recessed behind the post. The [removed gold unit](https://www.ebay.com/itm/157730601407) is also an earlier example. For the outer cover see this [MY24 side](https://cdn.pacificmotors.com/parts/306598124556/left-upper-lower-b-pillar-post-cover-trim-panel-31651893-31651891-polestar-2-24-2.jpg), [reverse](https://cdn.pacificmotors.com/parts/306598124556/left-upper-lower-b-pillar-post-cover-trim-panel-31651893-31651891-polestar-2-24-4.jpg) and [molded labels](https://cdn.pacificmotors.com/parts/306598124556/left-upper-lower-b-pillar-post-cover-trim-panel-31651893-31651891-polestar-2-24-5.jpg). The pierced tongue and date stamp follow [the 2024 detail](https://agirlsguidetocars.com/winter-is-here-and-so-is-the-2024-polestar-2/) and [an earlier close-up](https://www.carexpert.com.au/car-reviews/2023-polestar-2-review).

Select **Front belt L** or **Front belt R**. The belt remains on the post when the front seat moves. One continuous parked ribbon emerges beside the winding, runs under the trim, turns over the shoulder roller, crosses the tongue sleeve and folds back round the lower pin. Separate contours define the coil, cheeks, fasteners, inner and outer covers, roller, moving plate and guide. The matching openings are present in the jamb facing, inner post and both trim panels. The dimensions and attachment scheme in `src/restraints.cpp` are inferred. The spool internals, crash mechanisms, sensing, fastener threads and loaded web path are outside the study.

In a full build, [`post-belt.step`](../tests/belt_products.hpp) covers 66 pieces on the two front posts. `belt-bridges.step` contains four head restraint plates that move with the seats. The [gold belt searches](VERIFICATION.md#related-assembly-views) show ten pieces per side, including the webbing and tongue. Each number refers to a complete unit.

`tools/front-belt-check.py` reads back both GLB assemblies. It checks fourteen pin stacks at 36 angles each and the openings, web route, plate, sleeve and roller gaps. A deliberately displaced head must hit its first seat. These checks describe separation in an unloaded illustration. Do not derive restraint or structural modifications from the openings or fasteners here.

## Steering column

The [MY24 left-hand-drive takeoff](https://finndel.no/delinfo.aspx?dnr=482274&f=805) is listed as 32246996. Its [own label](https://img.finndel.no/805/l482274a.webp) reads 32315187. Compare the [complete shaft](https://img.finndel.no/805/l482274b.webp), [fork](https://img.finndel.no/805/l482274c.webp) and [slotted support](https://img.finndel.no/805/l482274d.webp) to the [rack input on another 2024 car](https://img.finndel.no/159/l623656c.webp). These loose parts do not establish a common pose. The [manual](https://www.polestar.com/us/manual/polestar-2/2024/article/f4ac1026539b03a9c0a8015150ad17c7/) describes wheel adjustment.

The 53 added meshes include split couplers, forks, caps, a sliding profile, support, lever, seal and diaphragm. There is a known proportion mismatch. In the photo the joint span is about 69% of the distance from upper pivot to wheel tip. At the present panel position the model gives 65.6% (381.65 / 582 mm). The joint centers are (1060.24, −254.13, 487.52) and (1340.26, −375, 716.94). The lower and upper bends are 47.40° and 24.46°. The adjacent drive return follows a new path. It is a static arrangement. No steering movement is simulated.

The 66.2 mm bulkhead passage near (1172.20, −302.46, 579.25) follows this shaft. The original opening around Y−448, Z623 remains unresolved. Both openings are assumptions. Before using the surroundings, measure the two pivot centers, support and sheet exit at a recorded wheel setting. `tools/column-check.py` checks assembly geometry including 72 coaxial sections and the seal profiles.

### Switches and footwell

For the multimedia controls, search **Parts** for `32350222`. The [unit view](VERIFICATION.md#related-assembly-views) shows 14 pieces of the left-hand-drive C101 layout. It includes the socket shell and leaves out the loom plug, socket key, electronics and fasteners. **Wiring** groups the housing with different neighbors on different pages under `4/222`. Confirm the actual layout and supplied trim separately.

The [steering view](https://zouvier.github.io/polestar-2/#driver) separates the seven switch faces on each side from their symbols. The [pedal view](https://zouvier.github.io/polestar-2/#pedals) shows the underside panel, trim, footrest, brake and accelerator. Pedal positions are static. The individual key faces are selectable models.

In **Explode**, watch the five center display screws move relative to the receiver tray. The [post](../tests/display_posts.cpp) and [path](../tests/display_path.cpp) checks cover the modeled pilots and local screw paths. Other parts can intersect in this view. See [movement limits](VERIFICATION.md#clearance-and-movement-limits).

[Floor mats](https://zouvier.github.io/polestar-2/#mats) shows all four outlines. [Clips](https://zouvier.github.io/polestar-2/#clips) lets you raise either front mat while the pins stay fixed. The [2024 manual](https://www.polestar.com/us/manual/polestar-2/2024/article/ed7026bc6844731cc0a801515d82ed05/) describes the pins. The [textile set](https://www.vivaperformance.com/genuine-polestar-textile-floor-mats-polestar-2/) provides a visual reference. Pin spacing, socket geometry and trim contours are estimates. The model does not establish floor mat retention or pedal clearance.

## Rear row and cargo opening

The 203 rear meshes in `src/bench.cpp` and `src/seating.cpp` use separate cushions, support pads, belt parts, frame halves, pivot sleeves, through pins, feet, guide covers, wells, movable armrest and hatch. Each back carries its own restraint. The center restraint rises on two posts independently of the outer restraints. The parked latch has a recessed case and an open jaw near the striker. There is no pawl actuation, tension, latch strength, restraint deployment or crash simulation.

The [rear seat check](../tools/rear-seat-check.py) counts 11 fixed cushion aprons separately from those 203 meshes. The seat rail follows the well pressing. The pivot feet have shoulders over the slots. The small gaps are for display. No weld, fixing pattern or load capacity is established.

Search `rear-seats-backrest-outboard-pin-l` to inspect the keyed pin and its seat in the side foot. The [receiver test](../tests/rear_receiver.cpp) checks a quarter turn on each side with the side cushion out of the way. The seated pin meets a stop 0.65 mm in either direction along its axis. With the cushion in place, the rotated pin reaches it after 1.5 mm of outward movement. These are local model limits. They establish no real retention or service procedure.

The [rear cushion test](../tests/rear_cushion.cpp) checks the rolled front edges on both sides, including seams, returns and the gap to the folded restraint face. These local checks leave the support geometry and upholstery compression unresolved.

The [rear seat and carpet test](../tests/rear_roll.cpp) checks the reshaped cushion ends and the split carpet edge as the backs fold. The carpet edge follows its own crease. The sampled gap to the fixed ramp stayed between 1.45 and 1.80 mm on both sides. In **Explode**, the back panel can still cross the carpet edge. See [movement limits](VERIFICATION.md#clearance-and-movement-limits).

[Polestar's folding instructions](https://www.polestar.com/us/manual/polestar-2/2024/article/9a2fe7b66b122c69c0a8015114453b89/) describe the independent backrests, stowed armrest and closed hatch. The [ski hatch](https://www.polestar.com/us/manual/polestar-2/2024/article/7877132e02b748f9c0a8015175644f6a/) and [center restraint](https://www.polestar.com/us/manual/polestar-2/2024/article/581850496af5f359c0a801510dc9c244/) inform the passage control. The programmed sequence, fold stops and front seat limit of 40% (86.4 mm) are modeling choices. The [upper](https://www.polestar.com/us/manual/polestar-2/2024/article/17583c824f481be9c0a8015124bbe017/) and [lower](https://www.polestar.com/us/manual/polestar-2/2024/article/de6f34424f481810c0a8015162f7199e/) attachment illustrations indicate locations only. [Earlier service views, PDF pages 17–21](https://www.polestar.com/dato-assets/11286/1641931722-kr-main-parts-removal-installation-manual.pdf#page=17) show the cushion, supports and belt routing. They establish no MY24 hole coordinates.

Run `.venv/bin/python tools/bench-photos.py review-model` to regenerate a CSV with 23 ratios. The image references are [G0, front of the pair](https://aletoparts.com/uploads/detail/68b6995006d83.jpg), [G2, back of the pair](https://aletoparts.com/uploads/detail/68b69950b2d75.jpg), [R1, wider back](https://aletoparts.com/uploads/detail/6af5929a974f3.jpg) and [B8, cushion](https://aletoparts.com/uploads/detail/6af59112881c7.jpg). The [left back](https://aletoparts.com/uploads/detail/6af593ba0db94.jpg) helped resolve the side cut-out. They show removed parts with different trim, unknown camera positions and unknown production dates. Use the ratios to check proportion only. Perturbing each pixel pick by ±3 px does not account for camera angle, optical distortion or model differences.

| Feature | Image | Model |
| --- | ---: | ---: |
| Narrow fraction of combined width, G2 | 0.387 | 0.384 |
| Hatch width / pair, G2 | 0.160 | 0.160 |
| Hatch center across pair, G2 | 0.520 | 0.519 |
| Hatch width / wider back, R1 | 0.267 | 0.261 |
| Armrest width / pair, G0 | 0.221 | 0.218 |
| First / second cushion break, B8 | 0.332 / 0.618 | 0.351 / 0.619 |

The assumed divider is at Y−118, the armrest at Y+10 and the hatch at Y+19. The carrier pair spans Y−508 to +508. The 19° working rake and common pivot through X3086.5 Z652 are estimates. The hatch has a nominal 167 mm inside width, radiused corners and an offset from the middle of the vehicle. A level 1,600 × 154 × 160 mm block centered on (3262.5, 19, 851) clears the open bezel by 5.18 mm. Move it to Y0 and it hits the surround. At Y19, widening it to 166 mm leaves just 0.036 mm at a corner. A 168 mm block intersects. If you extend the 154 mm version forward to 1,800 mm while keeping its rear end at X4062.5, the center armrest becomes the closest object. That block has only 0.60 mm below it. Tipping its front down by 0.1° around X3220, Z851 produces an overlap. These values are highly sensitive to the reconstructed shape and carry no real cargo clearance guarantee.

`.venv/bin/python tools/rear-seat-check.py review-model` probes 194 nominal radii along 16 rays per slice in the exported GLB, checks the opening in three configurations and runs 32 gauge trials in total. The keyed openings add 128 ray checks across both sides. The radius count and `peak_delta_mm` cover only circular sections. Negative controls include leaving the headrest down, closing the hatch and enlarging the cup probes. The moving case checks rigid poses. Real webbing, foam and cup fingers can deform. No part here should be used as a template for a seat, belt, child restraint or passenger safety component.

### Cargo floor section

Search **Parts** for `cargo-load-floor-support-l`. Each side has a support rail, three screws and two clips. All 12 parts stay fixed in **Cargo**. The rails bear against the floor, pocket shelf and side flange. The [support check](../tests/cargo_support.cpp) probes both faces, the six screw passages and the head paths. The model leaves the pan and flange uncut. Attachment and load capacity remain unknown.

In the local cargo view, choose **Plan · divider closed** and **Save 1:1 DXF**. The viewer saves `p2-cargo-floor.dxf` at the named pose regardless of slider positions. The floor cut at Z = 658.25 mm includes a small outline of the [rear parking loom](VERIFICATION.md#parking-sensor-harnesses) near the left side. Search **Parts** for `cargo-rear-floor-loom-branch`. The branch stays on the body as the hatch, divider and seats move.

The [section check](../tools/cargo-check.py) compares `references/cargo/floor.dxf` with the installed GLB. The plan has 29 closed outlines. One loop with 52 edges belongs to the branch. The three side cuts each have 47 outlines. The four floor loom parts belong to **Cargo** in the exterior layer. The cabin layer alone omits them.

## Interior door panels and moving glass

In **Diagrams**, search `32334084`. Position 2 isolates the right front rocker on this left-hand-drive model. Position 4 isolates the two rear rockers. The cap, foot and inlay on each door move together. See [the switch groups and device links](VERIFICATION.md#related-assembly-views) for their limits.

Open [Doors](https://zouvier.github.io/polestar-2/#trim) and change sides. A single tap on a [window rocker](https://zouvier.github.io/polestar-2/#switches) selects the matching [regulator](https://zouvier.github.io/polestar-2/#window). Raise, lower, pause or scrub the glass, then open the door with the glass partway down. The taps are inspection shortcuts. Polestar describes the real [window controls](https://www.polestar.com/us/manual/polestar-2/2024/article/9123dd2a532821c2c0a8015129b77871/) and [central locking](https://www.polestar.com/us/manual/polestar-2/2024/article/6b5f6dad5429aa83c0a801512e136c77/) separately.

Compare the [2024 driver panel](https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/front-left-interior-door-trim-panel-w-switches-charcoal-32344520-polestar-2-24), [passenger panel](https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/front-right-interior-door-trim-panel-charcoal-oem-32344523-polestar-2-2024), [Zinc interior on page 45](https://www.polestar.com/dato-assets/11286/1697112395-fleet_polestar-2_brochure_my24_eu_230904.pdf#page=45) and [installed test car](https://www.greencarreports.com/news/1140724_2024-polestar-2-ev-test-drive-review). The model follows the rearward sweep of the pull and the upper trim, the rising switch well and the lower memory switches. The pale arm pads and shoulder inserts contrast with dark textiles. The front release sits around X1860, the rear near X2800. The switch pairs in the driver door are at X1976 and X2016. The pocket turns around the window drive. These are modeling choices based on visible relationships, without an orthographic drawing or a measured trim datum.

To follow the left rear opener, search **Wiring** for `10/243` and select the light. It travels with the door. The rear pocket light on the same drawing is `10/311`. [Compare both sides](VERIFICATION.md#rear-door-lights). The [opener check](../tests/release_light.cpp) tests the seat in the cup. A straight approach meets the lever. The installed pose alone cannot establish how the lamp attaches.

To follow the left rear lock lead, search **Parts** for `door-hardware-rear-door-lock-loom-lead-l`, then `door-hardware-rear-door-carrier-jacket-l`. The [jacket and three saddles](STRUCTURE.md#striker-latch-and-release) move with the door. The jacket ends on the carrier. The crossing to the body is unknown.

`tools/door-card-check.py` reads the installed GLB. It compares both sets of animation keys and bounds pane travel against the cards at all 1,001 indexed positions per door. For each interval it subtracts the largest displacement of a box corner from the gap at an anchor position. If that does not establish separation it splits the interval. Displacing a service cover toward a pane provides a deliberate failed fit. The test does not account for flex, window rattle, loaded seals or tolerance stack-up.

Use the [front and rear window paths](../include/p2/linkages.hpp) with the matching glass and seals. The [sash check](../tests/sash_return.cpp) requires more than 0.15 mm of separation from the guide, wiping lip and inner waist seal at five pane positions per door. It does not establish continuous clearance.

## Headlining, mirrors and lamps

Compare the [removed left visor](https://aletoparts.com/detail/left-visor-polestar-2-21-25-black-plastic-without-hook-backlight-dry-cleanable/), [mirror cover](https://aletoparts.com/detail/interior-mirror-cover-polestar-2-21-black/), [MY24 overhead module](https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/overhead-roof-console-dome-light-lamp-sos-switch-32366785-oem-polestar-2-2024) and [installed view](https://www.cem.es/sites/default/files/2024-06/05_protocolo_polestar_2_rev00_0.pdf#page=20). Polestar shows the [visor](https://www.polestar.com/us/manual/polestar-2/2024/article/a4dbd47d682c2803c0a80151679826dd/) and describes [lighting](https://www.polestar.com/us/manual/polestar-2/2024/article/de0a2c665315b0ebc0a8015111ec37fe/). These references informed the double-ended retainer, short mirror stem, split ventilated shroud and the switch arrangement. The pitch of the headliner, joint centers, thicknesses, light intensity and mirror direction remain estimates.

[Lower the visor](https://zouvier.github.io/polestar-2/#visor). The first half of the slider turns the leaf 101° about its transverse axle. The second half swings the elbow 91° about the local roof normal. The [mirror cover](https://zouvier.github.io/polestar-2/#vanity) can turn 97° about its own pin when the visor is in the forward position. The viewer closes it before stowing the visor or turning it sideways. These stops and this sequence are model constraints. The [front reading lamps](https://zouvier.github.io/polestar-2/#reading) respond independently to the lens and switch. The [rearview mirror](https://zouvier.github.io/polestar-2/#mirror) is shown at one fixed adjustment.

## Dashboard vents and ducts

In **Parts**, compare `31688645` on the left with `31688646` on the right. Each [outlet view](VERIFICATION.md#related-assembly-views) includes the vanes, slider and dial. To see the connecting duct, leave the unit view. The duct and mounting screw are separate. Check the finish and supplied controls independently.

[Show the air routes](https://zouvier.github.io/polestar-2/#air). Follow the blue ducts from the three horizontal outlets to the face vents. The amber paths use the two upper ports feeding the demister chambers. Select **Outlets** for the windshield and side slots or **Below** for the connections. The mesh carries split ducts and real openings in the instrument panel and distribution box. The perforations over the center speaker are separate from the air passages.

The [MY24 dash](https://www.ebay.com/itm/237252201855) and [second assembly](https://www.ebay.com/itm/157730599182) show the top and reverse. Compare the [Harman Kardon grille](https://aleto.ua/detail/deflektor-vozduhovoda-perednei-paneli-centralnyi-polestar-2-21-25-seryi-s-setkoi-dinamika-harman-kardon/) with [an earlier vent](https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/center-dash-air-vent-speaker-cover-grille-trim-panel-32329293-polestar-2-2022) and [a different audio option](https://www.ebay.com/itm/407055864433). The [loose HVAC case](https://pacificmotors.com/parts/polestar/polestar-polestar-2-present/climate-hvac-ac-heater-core-box-blower-motor-housing-32329716-polestar-2-2022) predates MY24. Its port pattern is a hypothesis for the new car.

`tools/duct-check.py` checks ten sampled paths, socket and wall sections, outlet blades and the openings in the box. Blocked controls exercise the test. None of this predicts flow, noise or sealing.
