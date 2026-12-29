# Installed STEP subsets

The five STEP files contain 132 unique products in millimetres. The three hardware subsets repeat 120 products from the two parent assemblies. X points aft, Y to the right and Z up. The closed hood follows the parked project exterior. Its backing, returns and thickness are estimates. No clearances, latching, travel, mounting points, fabrication process or physical fit are verified. The project's [use and safety notes](../README.md#before-using-a-part) apply.

| File | Contents |
| --- | --- |
| `hood-assembly-119.step` | 118 native products and the faceted project hood |
| `bonnet-locks.step` | The same 52 lock and keeper products |
| `hood-linkage.step` | The same 56 linkage products |
| `carpet-and-pins.step` | Carpet and 12 retainers |
| `floor-pins.step` | The same 12 retainers |

Loading a parent together with its hardware duplicates parts. Import the assembly with its occurrence transforms enabled. The native products retain their original surfaces, colours, tolerances and local coordinates. The parent places each translated component once. The hood itself already has installed coordinates. Each triangle in the closed hood STL becomes one plane. Its solid colour represents the base paint. STEP does not carry the viewer's texture and lighting response.

## Build and check

A [full project build](../README.md#generate-the-viewer-and-verify-the-set) produces all five files in `review-model/cad/`. Use `P2_STEP=ON`, `P2_FACETED=ON` and the [QA Python environment](requirements-qa.txt). A preview omits STEP.

To rebuild only these sets, start with the installed `review-model` and its separate `review-model.native` input. After running the matching [CTest build](../README.md#build), pass the CAD modules from `build/test-output/cad`. Use a new output directory.

```sh
.venv/bin/python tests/project_step_contract.py build
.venv/bin/python tools/project_step.py review-model.native review-model step-output \
  --build build --cad build/test-output/cad
build/p2 inspect-step --file step-output/cad/hood-assembly-119.step
```

The native input supplies stock product names and IDs in `reports/parts.json`. If you need to regenerate that input from the same source, choose a fresh directory and run

```sh
build/p2 generate --technical-input --wheel factory20 --paint magnesium --seats zinc \
  --all-wheels --no-step --out review-model.native
```

This intermediate input has no CAD. Supply `--cad DIR` with the corresponding seven modules (`bonnet-locks`, `hood-linkage`, `floor-pins`, `closure-inners`, `end-rails`, `compartments` and `cabin-trim`). The standalone script only looks under the native input’s `cad/` directory when `--cad` is omitted.

The installed solid metadata comes from `review-model/reports/parts.json` and the skin from `review-model/parts/stl/hood/panels-hood.stl`. The parked scene supplies the translations. If the scene is in a separate directory, pass `--map project/project-map.json` with `vehicle.glb` beside that map. An optional `--placements FILE` checks each selected ID against an additional mapping of `solid_source` and, for translated parts, `delta_mm`.

No prior release, vehicle STEP, complete per-part conversion or historical name file is needed. The CLI extracts 131 native products with `p2_products`. It verifies the hood's exterior triangles at STL precision and assembles the solids using `p2_collect`. The `p2_kit_check` reader checks geometry before placement. A separate XDE import then checks every final occurrence, product label, transform, solid, topology count, bound and volume. `reports/project-step.json` records input and output digests, per-product results and assembled dimensions.

For a single local part, resolve any shared ID to its owner first. An existing native component with unchanged shape can be extracted from just its module and placed in a one-product assembly with the parked translation. For a fitted, exterior or mesh-only part, use the [faceted writer and checker](faceted/README.md) on that owner's already installed STL. The writer requires one closed shell. Do not translate that STL again or substitute an older native surface when a solid cannot be converted.
