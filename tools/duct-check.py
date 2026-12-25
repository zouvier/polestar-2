"""Read back the cabin outlets from the exported GLB, in vehicle mm.

These are geometric passage samples under one estimated registration, not
predictions of airflow or evidence that a real component will mate.
"""

import json
import sys
from functools import lru_cache
from pathlib import Path

import numpy as np
from scipy.spatial.transform import Rotation

from p2_geometry import glb, require, sha256

X, Y, Z = np.eye(3)


def dashboard(x, y, z):
    if abs(y) > 518:
        y = np.sign(y) * (518 + 0.58 * (abs(y) - 518))
    return np.array([1714.6, 0, 930.05]) + Rotation.from_euler("y", -4, degrees=True).apply(
        np.array([x, y, z]) - [1621.0, 0, 829.0]
    )


def passage_lines():
    # Independent waypoints follow the empty space, including a gap
    # between fins. A ray straight through a control should be stopped.
    for side in [-1, 1]:
        label = "Left" if side < 0 else "Right"

        def at(x, y, z):
            return [x, side * y, z]

        def dash(x, y, z):
            return dashboard(x, side * y, z)

        def face(y):
            return [at(1414, y, 772), at(1445, y, 772), at(1474, y, 784), at(1489, y, 816)]

        yield (
            label + " centre",
            face(0)
            + [
                at(1489, 10, 899),
                at(1494, 23, 948),
                at(1502, 43, 977),
                at(1509, 59, 994),
                dash(1437, 57, 923),
                dash(1437, 57, 970),
            ],
        )
        arm = face(81) + [
            at(1489, 81, 867),
            at(1489, 96, 902),
            at(1490, 131, 917),
            at(1492, 295, 923),
            at(1495, 467, 920),
        ]
        y = 587 if side < 0 else 551
        arm.extend(
            [
                at(1498, 506 if side < 0 else 489, 916),
                at(1511, 540 if side < 0 else 520, 916),
                dash(1447, y, 827),
                dash(1520, y, 826),
                dash(1550, y, 826),
            ]
        )
        yield label + " outer", arm
        throat = [at(1303, 47, 873), at(1303, 47, 962)]
        yield (
            label + " split",
            throat + [at(1317, 54, 988), at(1317, 54, 999), at(1320, 65, 1035), at(1320, 65, 1088)],
        )
        yield (
            label + " windshield",
            throat + [at(1281.5, 54, 988), at(1281.5, 54, 1008), at(1282, 56, 1019.5), at(1279, 56, 1059.5)],
        )
        bend = throat + [
            at(1315, 75, 963),
            at(1315, 100, 963),
            at(1325, 155, 963),
            at(1344, 207, 963),
            at(1404, 302, 963),
            at(1462, 394, 963),
            at(1496, 460, 963),
            at(1507, 523, 963),
            at(1507, 545, 972),
            at(1507, 554, 994),
        ]
        yield label + " side glass", bend + [at(1507, 558.4, 1000), at(1505, 558.4, 1041)]


def inspect(root):
    src = root / "vehicle.glb"
    parts = []
    bounds = []
    for p in glb(src):
        a, b = p.vertices.min(0), p.vertices.max(0)
        if (b < [1230, -600, 735]).any() or (a > [1685, 600, 1115]).any():
            continue
        parts.append(p)
        bounds.append([a, b])
    lo, hi = np.array(bounds).transpose(1, 0, 2)
    ids = [p.meta["component"] for p in parts]

    @lru_cache(None)
    def body(i):
        return parts[i].solid()

    def member(name):
        require(ids.count(name) == 1, name)
        return body(ids.index(name))

    comparisons = 0
    paths = {}
    for name, path in passage_lines():
        hits = set()
        n = 0
        for shift in (np.zeros(3), 0.32 * X, -0.32 * X, 0.32 * Y, -0.32 * Y, 0.32 * Z, -0.32 * Z):
            q = np.asarray(path) + shift
            for j, (a, b) in enumerate(zip(q, q[1:])):
                n += 1
                for i in np.flatnonzero(((np.minimum(a, b) <= hi) & (np.maximum(a, b) >= lo)).all(1)):
                    comparisons += 1
                    if body(i).ray_cast(a, b):
                        hits.add((j, ids[i]))
        if hits:
            print(name, sorted(hits))
        paths[name] = dict(segments=n, blocked=sorted(hits), waypoints_mm=np.round(path, 4).tolist())
    require(len(paths) == 10 and not any(line["blocked"] for line in paths.values()), "Blocked outlet")
    print(len(paths), comparisons)

    walls = {}

    def cross(name, a, b, count):
        h = member(name).ray_cast(a, b)
        require(len(h) == count, f"{name} should have {count} wall boundaries, got {len(h)}")
        walls.setdefault(name, []).append(dict(a_mm=list(a), b_mm=list(b), count=count))

    cross("Climate face register", [1434, -125, 772], [1434, 125, 772], 8)
    cross("Climate face gasket", [1442, -125, 772], [1442, 125, 772], 8)
    cross("Climate distribution box", [1424, -131, 772], [1424, 131, 772], 8)
    cross("Climate demister outlet", [1303, -110, 899], [1303, 110, 899], 6)
    cross("Climate centre riser", [1489, -120, 878], [1489, 120, 878], 4)
    pairs = []

    def seat(a, b, limit=2.5):
        gap = member(a).min_gap(member(b), limit + 1.0)
        require(0.015 < gap < limit, f"Interface distance {gap:.4f}, {a} and {b}")
        pairs.append(dict(components=[a, b], model_distance_mm=gap))

    seat("Climate distribution box", "Climate face register")
    seat("Climate face register", "Climate face gasket")
    seat("Climate centre riser", "Climate face gasket")
    seat("Climate distribution box", "Climate demister outlet")
    for side in [-1, 1]:
        name = "Left " if side < 0 else "Right "
        d = name + "demister "
        outer = "Climate face branch " + ("L" if side < 0 else "R")
        for a in [outer, d + "side run"]:
            z = 963 if a != outer else 923
            cross(a, [1345, side * 338, z], [1555, side * 338, z], 4)
        cross(d + "chamber", [1243, side * 46, 937], [1365, side * 46, 937], 4)
        cross(d + "pad feed", [1287, side * 62, 1013], [1352, side * 62, 1013], 4)
        cross(d + "rail feed", [1262, side * 49, 1003], [1297, side * 49, 1003], 4)
        seat("Climate demister outlet", d + "chamber")
        seat(d + "chamber", d + "side run")
        seat(d + "chamber", d + "rail feed")
        seat(d + "chamber", d + "pad feed")
        seat(d + "side run", name + "glass recess", 4.0)
        seat(d + "rail feed", "Demister plenum")
        seat(d + "pad feed", name + "demist duct")
        seat(name + "glass nozzle", "Instrument panel")
        seat(outer, "Climate face gasket")
        seat(outer, "Brow carrier")
        seat("Climate centre riser", name + "centre outlet")
    # Each perforation passes through the actual mesh. A texture or
    # empty glare mask would have no such handles.
    ports = {
        k: member(k).genus() for k in ("Speaker grille", "Speaker baffle", "Top defrost", "Instrument panel")
    }
    print(ports)
    require(
        ports["Speaker grille"] > 1750
        and ports["Speaker baffle"] == 2
        and ports["Top defrost"] == 19
        and ports["Instrument panel"] == 5,
        "Top pad apertures",
    )
    controls = {}
    for key, a, b in [
        ("Climate distribution box", [1412.0, 54.0, 772.0], [1432.0, 54.0, 772.0]),
        ("Climate face register", [1416.0, 0.0, 749.0], [1449.0, 0.0, 749.0]),
        ("Climate demister outlet", [1303.0, 0.0, 877.0], [1303.0, 0.0, 910.0]),
        ("Split demister frame", [1321.0, 17.0, 1036.0], [1321.0, 17.0, 1097.0]),
    ]:
        hits = len(member(key).ray_cast(a, b))
        require(hits >= 2, key + " missed obstruction control")
        controls[key] = hits
    result = dict(
        scope="Installed mesh and sampled passages. No flow or pressure model.",
        fit_verified=False,
        glb_sha256=sha256(src),
        paths=paths,
        segment_body_tests=comparisons,
        contact_checks=pairs,
        wall_checks=walls,
        ports=ports,
        blocked_controls=controls,
    )
    (root / "reports/duct-check.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print(len(pairs), "component interfaces", len(walls), "wall checks", len(controls), "blocked controls")


if __name__ == "__main__":
    inspect(Path(sys.argv[1]))
