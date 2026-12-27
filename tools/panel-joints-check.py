"""Read a stock GLB and measure visible joints in vehicle coordinates.

These checks guard this reconstruction against detached edges, merged trim
and cladding offset from its door. They specify no production tolerances.
"""
import json
from pathlib import Path
import sys

import numpy as np
from shapely.geometry import MultiLineString, box
from trimesh import Trimesh, intersections

from p2_geometry import glb, require, sha256


# Each pair is in increasing vehicle X. At the rear joint the wheel flare
# itself supplies the fixed edge of the opening.
FLARE = "cladding-front-wheel-flare"
FRONT = "cladding-front-door-cladding"
REAR = "cladding-rear-door-cladding"
ARCH = "cladding-rear-wheel-flare"
DOORS = ("panels-front-door", "panels-rear-door")
JOINTS = (
    ("fender", (FLARE, FRONT), ("panels-front-fender", DOORS[0]), (1295, 848, 1410, 938)),
    ("center", (FRONT, REAR), DOORS, (2345, 852, 2470, 938)),
    ("arch", (REAR, ARCH), (DOORS[1], ARCH), (3080, 845, 3210, 940)),
)
RAIL = "panels-rear-quarter-and-roof-rail"
UPPER = "tail-lamps-upper-outer-lamp-mask"
LOWER = "tail-lamps-lower-outer-lamp-mask"
LENS = "tail-lamps-outer-tail-lamp-cover"
BEZEL = "front-bumper-fog-bezel"
BUMPER = "panels-rear-bumper-cover"
NOSE = "panels-front-bumper-cover"
DUCT = "front-bumper-lower-grille-duct"


def section(mesh, axis, station, window=None):
    normal = np.eye(3)[axis]
    edges = intersections.mesh_plane(mesh, normal, normal * station)
    lines = MultiLineString(np.delete(edges, axis, axis=2).tolist())
    if window is not None:
        lines = lines.intersection(box(*window))
    require(not lines.is_empty, f"Empty section at {station} mm")
    return lines


def check_side(parts, side):
    suffix = "-" + side
    sign = -1 if side == "l" else 1
    for trim, skin in zip((FRONT, REAR), DOORS, strict=True):
        track = skin.removeprefix("panels-") + suffix
        require(parts[trim + suffix].track == parts[skin + suffix].track == track, track)
    for name in (FLARE, ARCH, UPPER, LOWER, LENS, RAIL, BEZEL):
        require(not parts[name + suffix].track, name)

    # Mirror Y to use the same windows on both sides. Only distances and
    # edge coordinates are measured, with no dependence on winding.
    meshes = {}

    def cut(name, axis, station, window=None):
        if name not in meshes:
            part = parts[name if name in (BUMPER, NOSE, DUCT) else name + suffix]
            meshes[name] = Trimesh(part.vertices * [1., sign, 1.], part.faces, process=False)
        return section(meshes[name], axis, station, window)

    def edges(pair, z, window):
        return cut(pair[0], 2, z, window).bounds[2], cut(pair[1], 2, z, window).bounds[0]

    rows = []
    for joint, trim, skin, window in JOINTS:
        stations = [297, 313, 328, 344, 345]
        if joint == "center":
            stations.extend([360, 375])
        for z in stations:
            a, b = edges(trim, z, window)
            c, d = edges(skin, z, window)
            error = (a + b - c - d) / 2
            rows.append(dict(joint=joint, z_mm=z, trim_mm=[a, b], body_mm=[c, d],
                             reveal_mm=b - a, offset_mm=error))

    rear = []
    for y in (660, 700, 745, 760):
        lens = cut(LENS, 1, y)
        for mask, panel in ((UPPER, RAIL), (LOWER, BUMPER)):
            backing, body = cut(mask, 1, y), cut(panel, 1, y)
            rear.append(dict(mask=mask, abs_y_mm=y, mask_to_panel_mm=backing.distance(body),
                             lens_to_panel_mm=lens.distance(body), mask_to_lens_mm=backing.distance(lens)))

    front = []
    for y in (545, 565, 600):
        for edge, z, x in (("upper", 416, .58 * y - 230), ("lower", 381, .58 * y - 220)):
            window = (x - 16, z - 16, x + 16, z + 16)
            gap = cut(BEZEL, 1, y, window).distance(cut(NOSE, 1, y, window))
            front.append(dict(edge=edge, abs_y_mm=y, gap_mm=gap))
    window = (47, 494, 93, 540)
    duct = cut(BEZEL, 2, 394, window).distance(cut(DUCT, 2, 394, window))
    return dict(doors=rows, lamp=rear, bezel=front, duct_gap_mm=duct)


def check(root):
    path = root / "vehicle.glb"
    names = {RAIL, UPPER, LOWER, LENS, BEZEL}
    for _, trim, skin, _ in JOINTS:
        names.update(trim, skin)
    ids = {BUMPER, NOSE, DUCT} | {name + "-" + s for name in names for s in "lr"}
    parts = {p.id: p for p in glb(path) if p.id in ids}
    require(parts.keys() == ids, f"Missing {ids - parts.keys()}")
    sides = {s: check_side(parts, s) for s in "lr"}
    for side, values in sides.items():
        for row in values["doors"]:
            require(2 < row["reveal_mm"] < 9 and abs(row["offset_mm"]) < 1,
                    f"Check {side} cladding alignment {row}")
        for row in values["lamp"]:
            require(.1 < row["mask_to_panel_mm"] < 1.5 and
                    1 < row["lens_to_panel_mm"] < 5 and row["mask_to_lens_mm"] > .1,
                    f"Check {side} lamp perimeter {row}")
        for row in values["bezel"]:
            require(.5 < row["gap_mm"] < 3, f"Check {side} fog surround {row}")
        require(.5 < values["duct_gap_mm"] < 4, f"Check {side} bezel at intake")
    report = dict(source=sha256(path), sides=sides, fit_verified=False,
                  scope="Selected model sections only. No physical dimensions or fit verified.")
    (root / "reports/panel-joints-check.json").write_text(json.dumps(report, indent=2) + "\n")
    print("Both sides passed cladding alignment, lamp perimeter and fog surround checks")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
