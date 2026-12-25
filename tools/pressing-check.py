"""Inspect the underhood ribbing, openings and four inclined striker fixings.
Digital samples only. No physical dimensions, retention or strength are certified.
"""

import argparse
import json
from pathlib import Path
import numpy as np

from p2_geometry import common, glb, require, sha256

INNER = "Hood inner pressing"
X, Y, Z = np.eye(3)
U = np.array([np.sqrt(1 - 0.16**2), 0.0, 0.16])
W = np.cross(U, Y)
BASE = U * np.sqrt(1 - 0.11**2) + W * 0.11
NORMAL = np.cross(BASE, Y)
EARS = [("front", -63.0, -36.0), ("rear", 16.0, 36.0)]


class MeshSections:
    def __init__(self, bodies):
        self.d = bodies
        self.lines = []

    def line(self, name, a, b):
        hits = np.sort([np.linalg.norm(a - q.position) for q in self.d[name].ray_cast(a, b)])
        self.lines.append((name, 0.0))
        return hits[np.r_[True, np.diff(hits) > 1.0e-5]][None, :] if len(hits) else np.empty((1, 0))


def components(root, native):
    wanted = {INNER, "Hood"}
    for side in (" L", " R"):
        wanted.update(
            "Hood striker " + n + side
            for n in ("saddle", "cover", "front screw", "rear screw", "front seat", "rear seat")
        )
    parts = {}
    for mesh in glb(root / "vehicle.glb"):
        name = mesh.meta["component"]
        if name not in wanted:
            continue
        require(name not in parts and mesh.track == "hood" and mesh.meta["assembly_id"] == "hood", name)
        parts[name] = mesh.solid()
    require(parts.keys() == wanted, "Incomplete hood")
    require(parts[INNER].genus() == 19 and len(parts[INNER].decompose()) == 1, "Pierced sheet topology")
    if native is None:
        return MeshSections(parts), {}
    from OCP.BRepCheck import BRepCheck_Analyzer
    from p2_paired import PairedSections, shapes

    wanted.remove("Hood")  # perimeter gap is a separate mesh distance test
    source = native / "reports/parts.json"
    files = {}
    for row in json.loads(source.read_text())["components"]:
        name = row["component"]
        if name not in wanted:
            continue
        s = row["native_step"]
        file = s["file"]
        require(
            file.startswith("cad/")
            and ".." not in file
            and file.endswith(".step")
            and s["scope"] == "component"
            and s["product"] == name,
            "Incorrect STEP association",
        )
        files.setdefault(file, set()).add(name)
    step = {}
    hashes = {}
    for file, names in files.items():
        path = native / file
        hashes[file] = sha256(path)
        for name, shape in shapes(str(path)):
            if name in names:
                require(name not in step and BRepCheck_Analyzer(shape).IsValid(), name)
                step[name] = shape
    require(step.keys() == wanted, "Missing STEP partner")
    return PairedSections(parts, step), hashes


def verify_mount(probe, side, hand, tag, x, y):
    origin = np.array([366.75, 425.0 * hand, 787.8]) + 33.0 * W + 29.0 * NORMAL + x * BASE + y * hand * Y
    prefix = "Hood striker "
    screw = prefix + tag + " screw " + side
    collar = prefix + tag + " seat " + side
    saddle = prefix + "saddle " + side
    slot = 1.45 if tag == "front" else 0.0

    def axial(name, off):
        return probe.line(name, origin + off - 10.0 * NORMAL, origin + off + 11.0 * NORMAL) - 10.0

    for name in (saddle, INNER, collar):
        require(axial(name, 0.0).size == 0, (name, origin, "blind"))
    shaft = axial(screw, 0.0)
    require(shaft.shape[1] == 2 and np.max(abs(shaft - [-4.66, 9.25])) < 0.03, (screw, shaft))
    records = []
    radii = []
    for j in range(32):
        angle = 2 * np.pi * (j + 0.213) / 32
        ray = np.cos(angle) * BASE + np.sin(angle) * Y

        def sample(name, h, expected, reach=6.0):
            start = origin + h * NORMAL
            hits = probe.line(name, start, start + ray * reach)
            require(
                hits.shape[1] >= 1 and np.max(abs(hits[:, 0] - expected)) < 0.024,
                (name, origin, h, expected, hits),
            )
            return hits[:, 0]

        # The forward screw passes through a longitudinal racetrack slot.
        c, s = abs(np.cos(angle)), abs(np.sin(angle))
        radius = 3.71 / s if 3.71 * c < slot * s else slot * c + np.sqrt(3.71**2 - (slot * s) ** 2)
        bore = [sample(saddle, -1.3, radius), sample(INNER, 0.98, 3.68), sample(collar, 2.8, 3.48)]
        shank = [sample(screw, h, 3.09) for h in (-1.3, 0.98, 2.8)]
        radii.append(np.stack(bore) - np.stack(shank))
        off = ray * 5.32
        stack = [axial(n, off) for n in (screw, saddle, INNER, collar)]
        require(all(q.shape[1] == 2 for q in stack), (screw, origin, stack))
        matrix = np.stack(stack, axis=1)
        gaps = matrix[:, 1:, 0] - matrix[:, :-1, 1]
        wall = matrix[:, 2, 1] - matrix[:, 2, 0]
        require(
            gaps.min() > 0.215 and gaps.max() < 0.57 and wall.min() > 1.065 and wall.max() < 1.225,
            (tag, gaps, wall),
        )
        require((shaft[:, 1] > matrix[:, -1, 1]).all(), screw + " shank too short")
        records.append(np.column_stack((gaps, wall)))
    records = np.vstack(records)
    clearance = np.stack(radii)
    require(0.35 < float(clearance.min()) < 0.405, "Unexpected running clearance")
    controls = []
    for host, delta in ((INNER, 0.92), (collar, 0.70), (saddle, 1.12)):
        moved = probe.d[screw].translate(delta * Y * hand)
        hit = common(moved, probe.d[host])
        require(hit and hit["volume_mm3"] > 0.08, (screw, host, hit))
        controls.append(dict(host=host, offset_mm=hand * delta, common_mm3=hit["volume_mm3"]))
    return dict(
        name=screw,
        axis=NORMAL.tolist(),
        seat_origin_mm=origin.tolist(),
        slot_extra_mm=2 * slot,
        minimum_radial_gap_mm=clearance.min(axis=(0, 2)).tolist(),
        minimum_stack_gap_mm=records[:, :3].min(axis=0).tolist(),
        maximum_stack_gap_mm=records[:, :3].max(axis=0).tolist(),
        wall_along_axis_mm=[records[:, -1].min(), records[:, -1].max()],
        shifted_controls=controls,
    )


def aperture(probe, centre, dimensions, title):
    o = np.array([*centre, 910.0])

    def line(p):
        return probe.line(INNER, p - 190.0 * Z, p + 160.0 * Z)

    require(not line(o).size, title + " closed")
    thickness = []
    for axis, span in zip((X, Y), dimensions):
        for side in (-1, 1):
            p = o + axis * side * span / 2
            require(not line(p - 0.12 * side * axis).size, title + " too narrow")
            q = line(p + 0.12 * side * axis)
            require(q.shape[1] == 2, (title, side, "missing edge", q))
            thickness.extend(q[:, 1] - q[:, 0])
    require(min(thickness) > 1.0 and max(thickness) < 1.34, (title, thickness))
    return dict(
        name=title,
        centre_xy_mm=centre,
        spans_xy_mm=dimensions,
        wall_along_z_mm=[min(thickness), max(thickness)],
    )


def inspect(root, native):
    p, files = components(root, native)
    skin = p.d[INNER].min_gap(p.d["Hood"], 8.0)
    require(1.0 < skin < 2.3, ("Perimeter closure", skin))
    gaps = {}
    for name, m in p.d.items():
        if name not in ("Hood", INNER):
            gap = m.min_gap(p.d[INNER], 4.0)
            require(0.24 < gap < 0.9, (name, gap))
            gaps[name] = gap

    holes = [aperture(p, [355.0, 0.0], [57.0, 46.0], "centre")]
    mounts = []
    blind = []
    for side, hand in (("R", 1), ("L", -1)):
        mounts.extend(verify_mount(p, side, hand, *spec) for spec in EARS)
        for x, y, l, w, key in (
            (650.0, 710.0, 59.0, 9.0, "fore slot"),
            (753.0, 710.0, 56.0, 9.0, "aft slot"),
            (690.0, 520.0, 16.0, 16.0, "inner hole"),
            (690.0, 636.0, 8.2, 8.2, "outer hole"),
        ):
            holes.append(aperture(p, [x, y * hand], [l, w], key + " " + side))
        for x, y in (
            (403.0, 656.0),
            (948.0, 455.0),
            (371.0, 141.0),
            (371.0, 251.0),
            (451.0, 62.0),
            (451.0, 188.0),
            (451.0, 307.0),
        ):
            start = np.array([x, hand * y, 715.0])
            q = p.line(INNER, start, start + Z * 330)
            require(q.shape[1] == 2 and np.max(abs(q[:, 1] - q[:, 0] - 1.18)) < 0.14, (x, y, q))
            blind.append([x, hand * y])
    require(
        len(mounts) == 4 and len(holes) == 9 and len(blind) == 14 and len(p.lines) >= 1330,
        "Incomplete sections",
    )
    return dict(
        scope=__doc__,
        fit_verified=False,
        units="mm",
        glb_sha256=sha256(root / "vehicle.glb"),
        native_sha256=files,
        rays=len(p.lines),
        maximum_step_mesh_delta_mm=max(v for _, v in p.lines) if files else None,
        mesh_minimum_skin_gap_mm=skin,
        mesh_minimum_hardware_gaps_mm=gaps,
        apertures=holes,
        blind_centres_xy_mm=blind,
        stack_order=["Head", "Saddle", "Hood inner pressing", "Seat"],
        mounts=mounts,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--cad-root", type=Path)
    parser.add_argument("--out", type=Path)
    opts = parser.parse_args()
    cad = opts.cad_root or (opts.root if (opts.root / "reports/step.json").exists() else None)
    result = inspect(opts.root, cad)
    (opts.out or opts.root / "reports/pressing-check.json").write_text(
        json.dumps(result, allow_nan=False, indent=2) + "\n"
    )
    print(
        result["rays"],
        "hood sections",
        "with STEP" if cad else "in GLB",
        "and 12 displaced-screw controls passed",
    )
