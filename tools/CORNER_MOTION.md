# Check closure motion at the lamp corners

Run the optional audit from the source root with Python 3.10 or later and the unmodified stock model directory.

```sh
python3 tools/corner_motion.py --self-test
python3 tools/corner_motion.py path/to/model
```

Only the standard library is used. The script reads the GLB JSON chunk and the three reports under `reports/` named `parts.json`, `motion.json` and `playback.json`. It prints results to standard output and returns a nonzero exit status for disagreement. It expects the stock root channels, 58° four-bar hood, 60° liftback and the existing component IDs. It checks the corner tracks against both registrations, identity at rest, all integer, tenth-degree and early hundredth-degree root poses, and the listed linked joints across each table. The small numerical bounds compare equivalent rigid transforms in double precision. They are unrelated to mechanical tolerances.

Source X points aft, Y right and Z up. The liftback rotates about negative Y through the gate axis. Hood tilt fixes the angle between the moving chord and the body. Intersecting the two link circles gives the translation on the closed branch. The controls follow `include/p2/linkages.hpp` and `src/linkages.cpp`. A deliberate linkage redesign requires review of those constants and fresh motion evidence.

The inboard lamp returns belong to the fixed body. The light edges and returns carried by the liftback move together. Explode and stack vectors describe inspection views and are never applied by this check. The audit reads registrations and poses only. It does not inspect triangle distances, certify hardware, set fit limits or change seam classifications.
