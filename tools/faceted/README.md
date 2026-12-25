# Individual faceted STEP companions

Use this offline tool to open an individual mesh-only component as a solid in a STEP editor. Each STL triangle becomes one planar face, at its installed coordinates in mm. X runs aft from the nose, Y right and Z up from the nominal ground plane. The files preserve the mesh's facets and float32 precision. They add no measured detail, curved CAD or fit validation.

## Build

The writer needs a C++20 compiler. The checker uses Open CASCADE with the TKDESTEP library. From this folder, set `CAD` to your Open CASCADE installation prefix.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$CAD"
cmake --build build --parallel 1
python3 tests/test_companion.py build
```

For the writer alone, configure with `-DP2_FACETED_READBACK=OFF` or compile `c++ -std=c++20 -O2 faceted_step.cpp -o p2_faceted_step`. On a multi-configuration build use the configuration's executable directory.

## One component

Set `MODEL` to the folder containing `parts/parts.csv`. Run from outside that folder and use a fresh output name.

```sh
part=jambs-entry-mark-aft-r
src="$MODEL/parts/stl/body-structure/$part.stl"
build/p2_faceted_step "$src" "$part.step"
build/p2_check_step "$src" "$part.step"
```

The writer uses the STL filename stem for the product ID. Supply an optional third argument to set the ID explicitly. Use an ASCII name with letters, digits, dots, hyphens or underscores. The input must be one outward-oriented closed binary STL without self-intersections. The writer shares only exactly equal coordinates, ignores stored normals and rejects invalid topology. Its connectivity checks alone cannot detect all self-intersections. Use sources validated by the project's mesh checks.

## Export missing components

Use Python 3.10+ and a **new directory outside the model**. The batch runs one reader at a time.

```sh
python3 batch.py "$MODEL" ./faceted-parts --writer build/p2_faceted_step --checker build/p2_check_step
```

Only rows with an empty `step_file` qualify. Envelopes, tyre sections and other existing native entries stay untouched. The output has one `<component_id>.step` per success, a catalogue digest and `manifest.csv` with source and output hashes, volume and bounds. Failed checks leave the corresponding STEP unpublished and return a nonzero exit code. Review the manifest and process exit status before using the set. The native catalogue and vehicle assembly are unchanged.

For a faster export without import checks, replace `--checker build/p2_check_step` with `--write-only`. Those files are marked `unverified`. Set `SOURCE_DATE_EPOCH` to a fixed Unix timestamp for repeatable headers. The quoted STEP uncertainty describes the exchange calculation, never the accuracy of the physical vehicle.
