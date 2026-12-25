"""Check layout and seams of the illustrative MY24 disconnect equipment.

Pixels are hand picks on page 4 of Polestar SMB 00-043P, dated 2023-11-06.
The corners map to our *assumed* pans. These comparisons check handedness,
relative location and gross drift, never vehicle-space accuracy. No pin,
terminal or conductor geometry is inferred.
"""

import argparse
import itertools
import json
from pathlib import Path

import numpy as np
from p2_geometry import glb, require, sha256


REFERENCE = {
    "url": "https://static.nhtsa.gov/odi/tsbs/2023/MC-10248832-9999.pdf#page=4",
    "sha256": "8210e54d9dadca29024e1191da520e5ca3b39e71c1b7cad45a612d27b5539df4",
    "crop_pt": [52, 218, 432, 334],
    "pixels_per_point": 3.21,
}
# Four inner rim landmarks per field. Order is near nose to tail, clockwise
# from the left forward corner when one looks down with the nose at the top.
CORNERS = {
    "L": [(114, 62), (514, 94), (470, 286), (75, 251)],
    "R": [(712, 114), (1055, 152), (1024, 352), (663, 289)],
}
MARKS = {
    "L": {
        "Charge contactor A": (183, 90),
        "Charge contactor B": (184, 153),
        "Main contactor L": (306, 129),
        "Filter cage": (306, 222),
        "Twin guard": (441, 199),
    },
    "R": {
        "Main contactor R": (774, 180),
        "Fast breaker": (968, 238),
        "Sensor block": (797, 285),
    },
}


def projection(side):
    # Keep the assumed registration independent of today's exported geometry.
    system, target = [], []
    offset = 210 if side == "R" else -210
    for (u, v), x, dy in zip(CORNERS[side], [2787, 2787, 2995, 2995], [-145, 145, 145, -145]):
        y = dy + offset
        system.extend(([u, v, 1, 0, 0, 0, -u * x, -v * x], [0, 0, 0, u, v, 1, -u * y, -v * y]))
        target.extend((x, y))
    return np.append(np.linalg.solve(system, target), 1).reshape(3, 3)


def match(centers):
    out = {}
    for side in CORNERS:
        h = projection(side)
        for name, (u, v) in MARKS[side].items():
            x, y, scale = h @ [u, v, 1]
            reference = np.array([x, y]) / scale
            delta = centers[name] - reference
            out[name] = dict(
                side=side,
                pixel=[u, v],
                estimated_xy=reference.tolist(),
                model_xy=centers[name].tolist(),
                offset=float(np.linalg.norm(delta)),
            )
    return out


def fits_layout(test):
    # The illustrated tops sit at different heights. Allow the deliberate
    # shift away from the rim but reject swapped or reflected housings.
    return all(item["offset"] < 25 for item in match(test).values())


def equipment_sections(solids):
    """Probe finished caps, both hinge lands and the three grip ridges."""
    checks = []

    def witness(names, origin, axis, expected):
        point = np.array(origin, dtype=float)
        direction = np.eye(3)[axis]
        coords = sorted(
            hit.position[axis] - point[axis]
            for name in names
            for hit in solids[name].ray_cast(point - direction, point + direction)
        )
        require(
            len(coords) == len(expected) and np.allclose(coords, expected, rtol=0, atol=0.00039),
            f"Wrong cross section at {origin} on axis {axis} ({coords})",
        )
        checks.append(dict(center=point.tolist(), axis=axis, expected=expected, glb=coords))

    for name, x, y, w, d, h, s in (
        ("Charge contactor A", 2830, -301, 55, 56, 469, -1),
        ("Charge contactor B", 2898, -296, 56, 58, 488, 1),
        ("Main contactor L", 2856, -208, 67, 61, 482, 1),
        ("Main contactor R", 2864, 137, 64, 61, 486, 1),
    ):
        cap = name + " shroud"
        band = cap + " retainer"
        edge = x + s * (0.24 * w - 0.24)
        for k in range(-3, 4):
            v = y + k * 0.103 * d
            witness((cap, band), [edge, v, h - 3.41], 0, [-0.24, 0.24])
            for part, t in [(cap, -s), (band, s)]:
                witness((name + " enclosure", part), [edge + t * 0.93, v, h - 6.275], 2, [-0.225, 0.225])
        for g in (-1, 1):
            # Each cap has a pair of inspection windows. Check the open
            # middle, then a nearby section that must remain closed.
            u = edge - 9.3 * s
            witness((cap,), [u, y + g * 7.4, h - 0.15], 2, [])
            witness((cap,), [u, y + g * 11.93, h - 0.15], 2, [0.15])
    cap, tab = "Pocket disconnect cap", "Pocket cap latch"
    for sign in (-1, 1):
        for angle in np.arange(12) * np.pi / 6:
            witness(
                (cap, tab),
                [2506 + 22.34 * sign, 384 + 1.85 * np.cos(angle), 281.6 + 1.85 * np.sin(angle)],
                0,
                [-0.19, 0.19],
            )
    for x in (2497.0, 2502.0, 2506.0, 2510.0, 2515.0):
        for n in range(-2, 3):
            witness((tab,), [x, 341.56 + n * 1.325, 291.3], 2, [-0.54] if n % 2 else [0.54])
    require(len(checks) == 149, "Unexpected number of cover sections")
    return checks


def step_seats(path, probes, checks):
    from OCP.gp import gp_Pnt, gp_Dir, gp_Lin
    from OCP.STEPControl import STEPControl_Reader
    from OCP.IFSelect import IFSelect_RetDone
    from OCP.IntCurvesFace import IntCurvesFace_ShapeIntersector

    reader = STEPControl_Reader()
    require(reader.ReadFile(str(path)) == IFSelect_RetDone and reader.TransferRoots() > 0, str(path))
    caster = IntCurvesFace_ShapeIntersector()
    caster.Load(reader.OneShape(), 1e-7)
    gaps = []
    for probe in probes:
        if not probe["under"].startswith("Cradle pad "):
            continue
        x, y = probe["xy"]
        caster.Perform(gp_Lin(gp_Pnt(x, y, 449.1), gp_Dir(0, 0, 1)), -1.0, 1.0)
        require(caster.IsDone(), f"STEP chord failed at {x}, {y}")
        z = sorted({round(caster.Pnt(i + 1).Z(), 6) for i in range(caster.NbPnt())})
        require(z == [449.0, 449.32], f"Missing support at {x}, {y} in {path.name} ({z})")
        gaps.append(abs(z[1] - z[0] - probe["gap"]))
    require(len(gaps) == 104 and max(gaps) < 0.00046, "STEP-to-mesh support check failed")
    skin = []
    for check in checks:
        pt, axis = check["center"], check["axis"]
        caster.Perform(gp_Lin(gp_Pnt(*pt), gp_Dir(*np.eye(3)[axis])), -1.0, 1.0)
        require(caster.IsDone(), f"STEP equipment section failed at {pt}")
        q = sorted({round(caster.Pnt(i + 1).Coord(axis + 1) - pt[axis], 6) for i in range(caster.NbPnt())})
        require(
            len(q) == len(check["expected"]) and np.allclose(q, check["expected"], rtol=0, atol=0.000002),
            f"Unexpected equipment section at {pt} in {path.name} ({q})",
        )
        skin.extend(abs(x - y) for x, y in zip(q, check["glb"]))
    return dict(
        file=path.name,
        sha256=sha256(path),
        rays=len(gaps),
        max_gap_delta_mm=max(gaps),
        equipment_sections=len(checks),
        max_section_delta_mm=max(skin),
    )


def inspect(root):
    src = root / "vehicle.glb"
    pack = [p for p in glb(src) if p.meta["class"].startswith("Battery")]
    by_name = {p.meta["component"]: p for p in pack}
    items = {k: v for k, v in by_name.items() if v.meta["class"] == "Battery disconnect"}
    require(len(by_name) == len(pack), "Duplicate pack component name")
    require(len(items) == 40, "Unexpected disconnect part count")
    require(
        all(not p.meta["fit_verified"] and p.meta["individual_stl"] and not p.track for p in items.values()),
        "Unexpected fit, visibility or motion claim",
    )
    solids = {k: p.solid() for k, p in by_name.items()}
    seams = []
    centers = {}

    def joint(one, two, reference):
        actual = solids[one].min_gap(solids[two], 3.0)
        require(abs(actual - reference) < 0.00046, f"Model joint changed between {one}, {two} ({actual})")
        seams.append(dict(first=one, second=two, model_gap_mm=actual))

    probes = []

    def vertical(one, two, xy, seam_z, nominal):
        start = np.r_[xy, seam_z]
        down = solids[one].ray_cast(start, start - [0, 0, 1])
        up = solids[two].ray_cast(start, start + [0, 0, 1])
        require(len(down) == len(up) == 1, f"No support under {two} at {xy}")
        gap = up[0].position[2] - down[0].position[2]
        require(abs(gap - nominal) < 0.00046, f"Wrong vertical seam at {xy} for {two}")
        probes.append(dict(under=two, xy=xy.tolist(), gap=gap))

    for side, keys in MARKS.items():
        pan, liner = ("Cradle lower pan " + side, "Cradle liner " + side)
        joint("Aft saddle " + side, pan, 0.35)
        joint(pan, liner, 0.4)
        for row, col in itertools.product(("front", "rear"), ("outer", "inner")):
            foot = f"Cradle pad {row} {col} {side}"
            pts = items[foot].vertices[:, :2]
            xy = (pts.min(0) + pts.max(0)) / 2
            vertical(liner, foot, xy, 449.1, 0.32)
            for a in np.linspace(0, 2 * np.pi, 12, endpoint=False):
                vertical(liner, foot, xy + 4.5 * np.array([np.cos(a), np.sin(a)]), 449.1, 0.32)
            joint(liner, foot, 0.32)
        for name in keys:
            small = name in ("Twin guard", "Filter cage", "Sensor block")
            case = name + (" housing" if small else " enclosure")
            cap = name + (" cap" if small else " shroud")
            joint(liner, case, 0.36)
            joint(case, cap, 0.40 if small else 0.45)
            points = items[cap].vertices[:, :2]
            if "contactor" in name:
                bar = cap + " retainer"
                joint(case, bar, 0.45)
                joint(cap, bar, 0.48)
                points = np.vstack([points, items[bar].vertices[:, :2]])
            centers[name] = (points.max(0) + points.min(0)) / 2
        # Keep both caps and their supports inside this particular tray.
        sign = 1 if side == "R" else -1
        require(all(65 < sign * centers[k][1] < 355 for k in keys), f"Wrong well on {side}")
    joint("Fast breaker shroud", "Fast breaker cap band", 0.34)
    joint("Aft top cover", "Centre bridge shoe", 0.65)
    joint("Centre bridge shoe", "Centre bridge tray", 0.40)
    joint("Centre bridge tray", "Control unit envelope", 0.38)
    joint("Control unit envelope", "Control unit shroud", 0.35)
    # The edge seam is narrower than the seam at the centre.
    vertical("Pocket top relief R", "Pocket disconnect collar", np.array([2506.0, 380.0]), 261.7, 0.43)
    joint("Pocket top relief R", "Pocket disconnect collar", 0.2482)
    joint("Pocket disconnect collar", "Pocket disconnect cap", 0.47)
    joint("Pocket disconnect cap", "Pocket cap latch", 0.38)
    checks = equipment_sections(solids)
    participants = {s[f] for s in seams for f in ("first", "second")}
    require(set(items) <= participants, "Equipment without a model seat")
    require(fits_layout(centers), f"Reference drift {match(centers)}")
    rejected = []
    for a, b in [
        ("Charge contactor A", "Charge contactor B"),
        ("Sensor block", "Fast breaker"),
        ("Main contactor L", "Main contactor R"),
    ]:
        bad = dict(centers)
        bad[a], bad[b] = centers[b], centers[a]
        require(not fits_layout(bad), f"Swapped fields still passed {a}, {b}")
        rejected.append([a, b])
    return dict(
        glb_sha256=sha256(src),
        fit_verified=False,
        units="mm",
        meaning="Offsets relative to an assumed pan projection. These are not measurements of a vehicle.",
        source=REFERENCE,
        corners=CORNERS,
        features=match(centers),
        seams=seams,
        rejected_swaps=rejected,
        items=len(items),
        support_probes=probes,
        equipment_sections=checks,
        native=step_seats(root / "cad/battery-disconnect.step", probes, checks)
        if (root / "cad/battery-disconnect.step").exists()
        else None,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    data = inspect(args.root)
    path = args.out or args.root / "reports/disconnect-check.json"
    path.write_text(json.dumps(data, indent=2) + "\n")
    print(
        data["items"],
        "bodies,",
        len(data["seams"]),
        "seams,",
        len(data["features"]),
        "illustration landmarks",
        flush=True,
    )
