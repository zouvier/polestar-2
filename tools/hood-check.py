"""Trace the estimated four-bar and compare full-scale hood joints in STEP and glTF.
The clearances are digital study values. There is no measured pivot or strength claim.
"""

import argparse
import json
from pathlib import Path
from math import sin, cos, pi
import numpy as np
from scipy.spatial.transform import Rotation
from p2_geometry import glb, require, sha256
from OCP.BRepCheck import BRepCheck_Analyzer
from p2_paired import PairedSections, shapes


class Probe(PairedSections):
    def __init__(self, d, step):
        super().__init__(d, step)
        self.wall = []
        self.clamp = []
        self.pins = []

    def turning(self, n, origin, axis, station, r, wall, dir1, dir2, mode="bore", num=24):
        o = origin + axis * station
        vals = []
        for i in range(num):
            t = (i + 0.277) * 2 * pi / num
            ray = cos(t) * dir1 + sin(t) * dir2
            hits = self.line(n, o, o + ray * 24.0)
            assert hits.shape[1] >= 1, (n, o, ray, hits)
            assert np.max(np.abs(hits[:, 0] - r)) < 0.035, (n, o, hits, r)
            if mode == "bore":
                # A ray ending inside the part supplies a conservative lower bound.
                vals.extend((hits[:, 1] if hits.shape[1] > 1 else 24.0) - hits[:, 0])
        self.wall.append(
            dict(
                part=n,
                axis_station=station,
                kind=mode,
                radius_mm=r,
                samples=num,
                min_radial_stock_mm=round(min(vals), 5) if vals else "",
                requested_min_mm=wall,
            )
        )
        if vals:
            assert min(vals) >= wall, (n, min(vals), wall)

    def pivot(self, tag, s, x, z, shaft, end0, end1, part1, r1, y1, part2, r2, y2, pr):
        suf = " R" if s > 0 else " L"
        shaft, part1, part2 = ["Hood " + name + suf for name in (shaft, part1, part2)]
        X, Y, Z = np.eye(3)
        u = Y * s
        o = np.array([x, 0.0, z])
        z0, z1 = end0 - 4, end1 + 5
        for name, r, y in [(part1, r1, y1), (part2, r2, y2)]:
            self.turning(name, o, u, y, r, 2.7, X, Z)
            for radial in (0.0, r - 0.10):
                assert not self.axial(name, o, u, z0, z1, X * radial).size, (tag, name, radial)
            self.turning(shaft, o, u, y, pr, 0, X, Z, "pin", 12)
        pin = self.axial(shaft, o, u, z0, z1, 0.0)
        assert pin.shape == (2, 2) and np.max(abs(pin - [end0 - 1.88, end1 + 2.67])) < 0.01
        lands = []
        for i in range(12):
            t = (i + 0.23) * pi / 6
            r = 5.87 * (X * cos(t) + Z * sin(t))
            flange = self.axial(shaft, o, u, z0, z1, r)
            m = [self.axial(n, o, u, z0, z1, r) for n in (part1, part2)]
            assert flange.shape == (2, 4) and all(a.shape == (2, 2) for a in m), (tag, flange, m)
            l, h = sorted(m, key=lambda b: b[0, 0])
            gaps = np.column_stack((l[:, 0] - flange[:, 1], h[:, 0] - l[:, 1], flange[:, 2] - h[:, 1]))
            assert gaps.min() > 0.25 and gaps.max() < 1.4, (tag, gaps)
            lands.append(gaps)
        self.pins.append(
            dict(
                pivot=tag,
                side=suf.strip(),
                axle=shaft,
                bearings=part1 + " | " + part2,
                shaft_radius=pr,
                diametral_play_1_mm=round((r1 - pr) * 2, 4),
                diametral_play_2_mm=round((r2 - pr) * 2, 4),
                min_axial_gap=round(np.min(lands), 5),
                max_axial_gap=round(np.max(lands), 5),
            )
        )

    def mount(self, s, stem, bracket, origin, axis, lower, upper, radii, radial, dirs, top=False):
        side = " R" if s > 0 else " L"
        host = "Hood inner pressing" if top else "Front fender stay" + side
        thread = "Hood " + stem + " screw" + side
        collar = "Hood " + stem + (" nut" if top else " collar") + side
        group = [collar, host, "Hood " + bracket + side]
        radii = [3.36, 3.63, 3.53] if top else radii
        postrad = 3.0 if top else 2.56
        local = lambda n, off: self.axial(n, origin, axis, lower, upper, off)
        shaft = local(thread, 0.0)
        assert shaft.shape == (2, 2)
        records = []
        for name, rad in zip(group, radii):
            assert not local(name, 0.0).size, (name, origin)
            for j in range(8):
                a = (j + 0.1901) * pi / 4
                v = dirs[0] * cos(a) + dirs[1] * sin(a)
                assert not local(name, v * (rad - 0.11)).size, (name, rad, origin)
                assert local(name, v * (rad + 0.11)).shape == (2, 2), (name, rad, origin)
        for j in range(16):
            t = (j + 0.1582) * pi / 8
            off = (dirs[0] * cos(t) + dirs[1] * sin(t)) * radial
            stack = [local(n, off) for n in group + [thread]]
            assert all(q.shape == (2, 2) for q in stack), (group, stack)
            matrix = np.stack(stack[::-1] if top else stack, axis=1)
            gaps = matrix[:, 1:, 0] - matrix[:, :-1, 1]
            wall = matrix[:, 2 if top else 1, 1] - matrix[:, 2 if top else 1, 0]
            assert gaps.min() > 0.25 and gaps.max() < 1.6 and wall.min() > 1.0, (stem, gaps, wall)
            assert (shaft[:, 0] < matrix[:, 1, 0]).all() and (shaft[:, 1] > matrix[:, 2, 1]).all()
            records.append(np.column_stack([gaps, wall]))
        m = np.vstack(records)
        self.clamp.append(
            dict(
                stem=stem,
                side=side.strip(),
                through=host,
                shaft_mm=2 * postrad,
                host_bore_mm=2 * radii[1],
                seat_sample_radius=radial,
                min_stack_gap_mm=round(m[:, :3].min(), 5),
                max_stack_gap_mm=round(m[:, :3].max(), 5),
                min_wall_mm=round(m[:, 3].min(), 5),
                max_wall_mm=round(m[:, 3].max(), 5),
            )
        )

    def inspect(self):
        for s in [1, -1]:
            self.pivot(
                "A",
                s,
                1130,
                874,
                "forward spindle",
                797.1,
                816.7,
                "hinge shoe",
                5.15,
                810.0,
                "hinge forward link",
                5.2,
                801.0,
                4.55,
            )
            self.pivot(
                "B",
                s,
                1232,
                878,
                "aft spindle",
                808.4,
                825.7,
                "hinge shoe",
                5.15,
                812.0,
                "hinge aft link",
                5.2,
                822.0,
                4.55,
            )
            self.pivot(
                "C",
                s,
                1275.25,
                928,
                "upper forward spindle",
                797.1,
                813.7,
                "upper bracket",
                5.15,
                810.0,
                "hinge forward link",
                5.2,
                801.0,
                4.55,
            )
            self.pivot(
                "D",
                s,
                1326,
                941,
                "upper aft spindle",
                807.3,
                825.7,
                "upper bracket",
                5.15,
                812.0,
                "hinge aft link",
                5.2,
                822.0,
                4.55,
            )
            self.pivot(
                "F",
                s,
                690,
                838,
                "rail boss",
                777.44,
                800.6,
                "rail lug",
                4.94,
                797.0,
                "strut lower eye",
                4.98,
                784.0,
                4.46,
            )
            self.pivot(
                "H",
                s,
                1006,
                899,
                "upper eye pin",
                758.4,
                790.56,
                "upper bracket",
                4.94,
                769.0,
                "strut upper eye",
                4.98,
                784.0,
                4.46,
            )
            X, Y, Z = np.eye(3)
            side = " R" if s > 0 else " L"
            for name, x, z in [
                ("rail forward", 695, 800),
                ("rail aft", 722, 804),
                ("shoe forward", 1044, 843),
                ("shoe aft", 1150, 826),
            ]:
                self.mount(
                    s,
                    name,
                    "rail lug" if "rail" in name else "hinge shoe",
                    np.array([x, 0.0, z]),
                    s * Y,
                    804.0,
                    832.0,
                    [2.88, 3.17, 3.11],
                    4.23,
                    [X, Z],
                )
            for name, x, y, z0, z1 in [
                ("upper forward", 1029, 763.5, 900.0, 959.0),
                ("upper aft", 1172, 760.0, 904.0, 980.0),
            ]:
                self.mount(
                    s, name, "upper bracket", np.array([x, s * y, 0.0]), Z, z0, z1, None, 5.08, [X, Y], True
                )
            for top in [False, True]:
                p = np.array([1006, s * 784.0, 899]) if top else np.array([690, s * 784.0, 838])
                u = np.array([316.0, 0.0, 61.0])
                u = u / np.linalg.norm(u) * (-1 if top else 1)
                normal = np.cross(u, Y)
                self.turning(
                    "Hood strut " + ("case" if top else "rod") + side, p, u, 20.0, 4.15, 1.85, Y, normal
                )
                self.turning(
                    "Hood strut " + ("upper" if top else "lower") + " eye" + side,
                    p,
                    u,
                    20.0,
                    3.73,
                    0,
                    Y,
                    normal,
                    "tenon",
                )
            shroud = "Front side service shroud" + side
            for x in [670.0, 681.0, 690.0, 700.0, 750.0, 800.0, 850.0, 900.0, 910.0]:
                for y in [770.0, 771.0, 777.0, 784.0, 791.0, 797.5, 801.0, 805.0, 806.0]:
                    pair = self.axial(shroud, np.array([x, s * y, 0.0]), Z, 810.0, 904.0, 0.0)
                    assert pair.shape[1] == (2 if abs(y - 788.0) > 17.5 or x < 675.0 else 0), (x, y, pair)
        require(len(self.lines) >= 3102, "Incomplete comparison")
        return {
            "mounts": self.clamp,
            "pivots": self.pins,
            "bearings": self.wall,
            "rays": len(self.lines),
            "max_step_mesh_delta_mm": max(err for _, err in self.lines),
        }


def transform(sequence, p):
    rotations = Rotation.from_quat([r["q"] for r in sequence])
    return rotations.apply(p) + np.array([r["mm"] for r in sequence])


def trace(file):
    doc = json.loads(file.read_bytes())
    tracks = doc["tracks"]
    angles = np.arange(59)
    require(len(tracks["hood"]) == len(angles) and doc["channels"]["hood"]["max"] == 58, "Hood limits")
    # Independent joint-centre constraints. A and B are fixed, C and D are
    # shared by the lid and the corresponding link, F and H carry the eyes.
    total = 0
    worst = 0.0

    def joint(part, p, other=None):
        nonlocal total, worst
        a = transform(tracks[part], np.array(p))
        b = transform(tracks[other], np.array(p)) if other else np.array(p)
        residual = np.linalg.norm(a - b, axis=1)
        require(np.max(residual) < 0.000001, part + " separated joint")
        worst = max(worst, np.max(residual))
        total += len(residual)
        return a

    yrot = Rotation.from_quat([p["q"] for p in tracks["hood"]]).as_rotvec(degrees=True)
    require(
        np.allclose(yrot, np.c_[np.zeros(59), angles, np.zeros(59)], atol=1.0e-6, rtol=0),
        "Expected hood pitch and unchanged lateral plane",
    )
    c = joint("hood/forward", [1275.25, 0.0, 928.0], "hood")
    d = joint("hood/aft", [1326.0, 0.0, 941.0], "hood")
    a = joint("hood/forward", [1130.0, 0.0, 874.0])
    b = joint("hood/aft", [1232.0, 0.0, 878.0])
    linkage = np.stack([np.linalg.norm(x - y, axis=1) for x, y in [(a, c), (b, d), (c, d)]])
    require(np.ptp(linkage, axis=1).max() < 1e-6, "Four-bar length drift")
    spans = []
    for sign, side in [(-1, "-l"), (1, "-r")]:
        base = [690.0, 784.0 * sign, 838.0]
        head = [1006.0, 784.0 * sign, 899.0]
        f = joint("hood/rod" + side, base)
        h = joint("hood/case" + side, head, "hood")
        delta = h - f
        span = np.linalg.norm(delta, axis=1)
        require(
            np.min(np.diff(span)) > 0 and np.min(span) > 317 and np.max(span) < 509,
            "The selected substitute spring range was exceeded",
        )
        spans.append(span)
        line = np.subtract(head, base)
        for path in ("hood/rod", "hood/case"):
            v = transform(tracks[path + side], line) - transform(tracks[path + side], np.zeros(3))
            require(
                np.allclose(v / np.linalg.norm(line), delta / span[:, None], rtol=0, atol=1e-7),
                "Misaligned gas spring",
            )
    require(np.allclose(*spans, atol=1.0e-6), "Asymmetric spring travel")
    return {
        "frames": len(angles),
        "pivot_checks": total,
        "worst_residual_mm": worst,
        "spring_span_mm": spans[0].tolist(),
        "link_lengths_mm": linkage[:, 0].tolist(),
        "remaining_insertion_mm": float(256 + 280 - spans[0][-1]),
    }


def inspect(root, cad_root):
    names = {"Hood inner pressing"}
    for side in (" L", " R"):
        for stem in ("Front fender stay", "Front side service shroud"):
            names.add(stem + side)
    plate = cad_root / "cad" / "hood-linkage.step"
    step = dict(shapes(str(plate)))
    require(len(step) == 56 and not names.intersection(step), "Wrong set of hood hardware")
    catalog = json.loads((cad_root / "reports/parts.json").read_bytes())["components"]
    sources = {}
    for r in catalog:
        if r["component"] in names:
            entry = r["native_step"]
            filepath = entry["file"]
            require(filepath.startswith("cad/") and ".." not in filepath, "Bad host filename")
            sources.setdefault(filepath, {})[entry["product"]] = r["component"]
    for filename, pick in sources.items():
        for product, shape in shapes(str(cad_root / filename)):
            if product in pick:
                require(pick[product] not in step, "Repeated attachment land")
                step[pick[product]] = shape
    require(len(step) == 61 and names.issubset(step), "Missing host")
    require(all(BRepCheck_Analyzer(s).IsValid() for s in step.values()), "Invalid STEP partner")
    car = root / "vehicle.glb"
    meshes = {}
    for body in glb(car):
        key = body.meta["component"]
        if key not in step:
            continue
        require(key not in meshes, "Ambiguous GLB name")
        meshes[key] = body.solid()
    require(step.keys() == meshes.keys(), "Missing glTF partner")
    result = Probe(meshes, step).inspect()
    result.update(
        glb_sha256=sha256(car),
        motion_sha256=sha256(root / "reports/motion.json"),
        inputs={p: sha256(cad_root / p) for p in list(sources) + ["cad/hood-linkage.step"]},
        units="mm",
        fit_verified=False,
        scope="Radial material, pin passages, paired interfaces and track motion in the model only.",
        motion=trace(root / "reports/motion.json"),
    )
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--cad-root", type=Path)
    parser.add_argument("--out", type=Path)
    opts = parser.parse_args()
    result = inspect(opts.root, opts.cad_root or opts.root)
    (opts.out or opts.root / "reports/hood-check.json").write_text(
        json.dumps(result, indent=2, allow_nan=False) + "\n"
    )
    print(
        result["rays"], "paired STEP/GLB rays and", result["motion"]["pivot_checks"], "joint positions passed"
    )
