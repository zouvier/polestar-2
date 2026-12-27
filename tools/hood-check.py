"""Trace the estimated four-bar and compare full-scale hood joints in STEP and glTF.
The clearances are digital study values. There is no measured pivot or strength claim.
"""

import argparse
import json
from pathlib import Path
from math import sin, cos, pi
import numpy as np
from scipy.spatial.transform import Rotation
from p2_geometry import common, glb, require, sha256
from OCP.BRepCheck import BRepCheck_Analyzer
from p2_paired import PairedSections, shapes
from p2_sweep import follow, scan, stack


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

    def mount(self, s, stem, centre, axis, tangent):
        """Distance increases from the nominal under-head plane toward the tip."""
        side = " R" if s > 0 else " L"
        top = stem.startswith("upper ")
        rail = stem.startswith("rail ")
        host = "Hood inner pressing" if top else "Front fender stay" + side
        bracket = ("Hood upper bracket" if top else "Hood rail lug" if rail else "Hood hinge shoe") + side
        screw = "Hood " + stem + " screw" + side
        nut = "Hood " + stem + (" nut" if top else " collar") + side
        web = "Front upper rail web" + side
        if rail:
            shank, length, height, contact_radius = 3.0, 14.0, 5.2, 4.23
            overlap, beyond, station = 3.0, 0.75, 12.35
        elif top:
            shank, length, height, contact_radius = 4.0, 20.0, 5.3, 5.08
            overlap, beyond, station = 7.0, 2.02, 14.0
        else:
            shank, length, height, contact_radius = 4.0, 25.0, 6.3, 5.08
            overlap, beyond, station = 9.0, 2.90, 17.0

        def local(name, off):
            return self.axial(name, centre, axis, -60.0 if top else -10.0, length + (8.0 if rail else 3.0), off)

        shaft = local(screw, 0.0)
        assert shaft.shape == (2, 2) and abs(shaft - [-height, length]).max() < 0.01, screw

        # Bracket, sheet and receiver have different jobs. The web clears
        # the collar, not just the shank. Check the remaining land on the
        # rolled sheets using axial rays so rake cannot hide a thin edge.
        through = [(bracket, shank + 0.5, 1.5), (host, shank + 0.6, 2.0), (nut, shank + 0.18, 1.5)]
        if not top:
            through.append((web, 5.3 if rail else 6.55, 1.25))
        for name, _, _ in through:
            assert not local(name, 0.0).size, (name, centre)

        intervals = []
        for j in range(24):
            angle = (j + 0.1582) * pi / 12
            v = tangent[0] * cos(angle) + tangent[1] * sin(angle)
            for name, radius, stock in through:
                assert not local(name, v * (radius - 0.11)).size, (name, radius, centre)
                for delta in (0.11, stock):
                    wall = local(name, v * (radius + delta))
                    assert wall.shape == (2, 2) and min(wall[:, 1] - wall[:, 0]) > 1.0, (name, wall)

            # The SEMS washer is included in the length. Sample outside the
            # hex corners to recover the otherwise hidden under-head plane.
            rim = local(screw, v * 8.1)
            assert rim.shape == (2, 2) and max(abs(rim[:, 0 if top else 1])) < 0.01, (screw, rim)
            if top:
                assert max(abs(rim[:, 1] - 1.6)) < 0.01, (screw, rim)
            land = local(bracket, v * (9.5 if top else 8.3))
            assert land.shape == (2, 2) and max(abs(land[:, 0] - rim[:, 1] - 0.28)) < 0.01, land
            stack = [local(name, contact_radius * v) for name in (screw, bracket, host, nut)]
            assert all(q.shape == (2, 2) for q in stack), (stem, stack)
            head, plate, sheet, collar = stack
            gaps = np.column_stack((plate[:, 0] - head[:, 1], sheet[:, 0] - plate[:, 1],
                                    collar[:, 0] - sheet[:, 1]))
            assert gaps.min() > 0.25 and gaps.max() < 0.8 and max(abs(gaps[:, 0] - 0.28)) < 0.01, gaps
            assert (shaft[:, 0] < plate[:, 0]).all() and (shaft[:, 1] > sheet[:, 1]).all()
            assert max(abs(plate[:, 0] - rim[:, 1] - 0.28)) < 0.01, plate
            wall = sheet[:, 1] - sheet[:, 0]
            assert wall.min() > 1.0, (host, wall)
            # Measure coverage next to the receiver bore. Keep the tip
            # chamfer beyond the last station of full-diameter overlap.
            bore = local(nut, (shank + 0.29) * v)
            cover = bore[:, 1] - bore[:, 0]
            end = shaft[:, 1] - bore[:, 1]
            full = local(screw, (shank - 0.06) * v)
            assert full.shape == (2, 2) and (full[:, 1] > bore[:, 1]).all(), (screw, full)
            assert cover.min() > overlap and max(abs(end - beyond)) < 0.01, (cover, end)
            intervals.append(np.column_stack((gaps, wall, cover, end, shaft[:, 1] - rim[:, 0 if top else 1])))

        # Section the actual post and its receivers, independent of the
        # axial centreline and of the nominal dimensions in the report.
        for level in (3.0, station, length - 1.0):
            self.turning(screw, centre, axis, level, shank, 0, *tangent, "shank")
        self.turning(bracket, centre, axis, 3.0, shank + 0.5, 3.5, *tangent)
        self.turning(nut, centre, axis, station, shank + 0.18, 1.45 if rail else 1.7, *tangent)
        if top:
            self.turning(screw, centre, axis, 0.8, 9.0, 0, *tangent, "washer")
            self.turning(bracket, centre, axis, 0.8, 10.0, 2.4, *tangent)
        else:
            self.turning(screw, centre, axis, -0.6, 8.6 if rail else 8.7, 0, *tangent, "flange")

        # Clearance and deliberate failure controls on the actual mesh.
        # Bearing contact must fall between two small axial translations.
        bolt = self.d[screw]
        seat = self.d[bracket]
        free = bolt.translate(axis * 0.27).min_gap(seat, 0.1)
        contact = common(bolt.translate(axis * 0.30), seat)
        assert 0.005 < free < 0.015 and contact and contact["volume_mm3"] > 1.0, (screw, free, contact)
        shifted = bolt.translate(tangent[0])
        for name in (bracket, host, nut):
            hit = common(shifted, self.d[name])
            assert hit and hit["volume_mm3"] > 0.1, (screw, name, hit)
        pairs = [(screw, bracket, 0.25), (screw, host, 0.55), (screw, nut, 0.16),
                 (bracket, host, 0.25), (host, nut, 0.25)]
        if top:
            pairs.extend([(screw, "Hood", 5.0), (nut, "Hood", 5.0)])
        else:
            pairs.extend([(screw, web, 2.2 if rail else 2.4), (nut, web, 0.5)])
            # The forward rail barrel ends just outside the rolled web.
            # Advance it one millimetre as well as shifting it sideways.
            offset = axis + 1.15 * tangent[1] if rail else tangent[0]
            hit = common(self.d[nut].translate(offset), self.d[web])
            assert hit and hit["volume_mm3"] > 0.1, (nut, web, hit)
        clearances = {}
        for a, b, minimum in pairs:
            gap = self.d[a].min_gap(self.d[b], 20.0)
            assert gap > minimum, (a, b, gap)
            clearances[a + " / " + b] = round(gap, 5)

        m = np.vstack(intervals)
        self.clamp.append(dict(
            stem=stem, side=side.strip(), through=host, shaft_mm=2 * shank,
            host_bore_mm=2 * (shank + 0.6), seat_sample_radius=contact_radius,
            min_stack_gap_mm=round(m[:, :3].min(), 5), max_stack_gap_mm=round(m[:, :3].max(), 5),
            min_wall_mm=round(m[:, 3].min(), 5), max_wall_mm=round(m[:, 3].max(), 5),
            min_receiver_overlap_mm=round(m[:, 4].min(), 5), thread_model="smooth envelopes only",
            min_tip_beyond_receiver_mm=round(m[:, 5].min(), 5),
            under_head_mm=m[:, 6].mean().round(5), mesh_gaps_mm=clearances,
            bearing_control_mm=[0.27, 0.30], bearing_control_volume_mm3=contact["volume_mm3"],
            projected_land_probes_mm={name: stock for name, _, stock in through},
        ))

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
            for name, x, z in [("rail forward", 695, 800), ("rail aft", 722, 804)]:
                self.mount(s, name, np.array([x, s * 820.88, z]), -s * Y, [X, Z])
            for name, x, z in [("shoe forward", 1044, 843), ("shoe aft", 1150, 826)]:
                self.mount(s, name, np.array([x, s * 825.28, z]), -s * Y, [X, Z])
            for name, x, y, z in [("upper forward", 1029, 763.5, 937.26), ("upper aft", 1172, 760, 957.33)]:
                self.mount(s, name, np.array([x, s * y, z]), Z, [X, Y])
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
        require(len(self.lines) >= 8500 and len(self.clamp) == 12 and len(self.pins) == 12, "Incomplete comparison")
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


def sweep(parts, bodies, motion, playback):
    """Check indexed positions only, including the more closely spaced initial lift."""
    require(playback["steps_per_unit"] == 10 and not playback["fit_verified"], "Playback metadata")
    frames = {"": np.eye(4)[None]}
    for key, initial in motion["checks"]["hood_passage"].items():
        fine = follow(motion["tracks"], playback["tracks"], key)
        require(len(initial) == 351 and len(fine) == 581, key)
        start = np.tile(np.eye(4), (351, 1, 1))
        start[:, :3, :3] = Rotation.from_quat([row["q"] for row in initial]).as_matrix()
        start[:, :3, 3] = [row["mm"] for row in initial]
        require(np.allclose(start[::10], fine[:36], rtol=0, atol=1e-8), key + " lift drift")
        frames[key] = np.concatenate([start, fine[36:]])
    results = {}
    for side in (" L", " R"):
        def check(tag, moving, path, against, ref):
            for names, track in ((moving, path), (against, ref)):
                require(all(parts[n].track == track for n in names), (tag, track))
            # Express each follower in the frame of the plate it can hit.
            relative = np.linalg.inv(frames[ref]) @ frames[path]
            row = scan(stack(parts[n] for n in moving), relative, {n: bodies[n] for n in against}, tag + side)
            require(row["steps"] == 896, tag)
            results[tag + side] = dict(poses=row["steps"], spans=len(row["intervals"]),
                                       lower_bound_mm=row["lower_bound_mm"])

        def group(*names):
            return ["Hood " + name + side for name in names]

        top = group("upper bracket", "upper forward screw", "upper aft screw", "upper forward nut", "upper aft nut")
        shoe = group("hinge shoe", "shoe forward screw", "shoe aft screw", "shoe forward collar", "shoe aft collar")
        rail = group("rail lug", "rail forward screw", "rail aft screw", "rail forward collar", "rail aft collar")
        fixed = [name + side for name in ("Front fender stay", "Front upper rail web", "Front fender",
                                          "Front side service shroud", "Hinge slot rim", "Cowl corner cover")]
        check("Bracket against supports", top, "hood", shoe + fixed, "")
        check("Shoe against panels", shoe, "", ["Hood", "Hood inner pressing"], "hood")
        check("Rail against panels", rail, "", ["Hood", "Hood inner pressing"], "hood")
        check("Rod against rail", group("strut rod", "strut lower eye"),
              "hood/rod-" + side[-1].lower(), rail, "")
        check("Case against rail", group("strut case", "strut guide"),
              "hood/case-" + side[-1].lower(), rail, "")
        for label, track, moving in (
            ("Forward link", "hood/forward", group("hinge forward link")),
            ("Aft link", "hood/aft", group("hinge aft link")),
            ("Spring", "hood/case-" + side[-1].lower(), group("strut case", "strut guide", "strut upper eye")),
        ):
            check(label + " against bracket", moving, track, top, "hood")
            check(label + " against shoe", moving, track, shoe, "")
    return results


def inspect(root, cad_root):
    names = {"Hood inner pressing"}
    for side in (" L", " R"):
        for stem in ("Front fender stay", "Front upper rail web", "Front side service shroud"):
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
    require(len(step) == 63 and names.issubset(step), "Missing host")
    require(all(BRepCheck_Analyzer(s).IsValid() for s in step.values()), "Invalid STEP partner")
    car = root / "vehicle.glb"
    wanted = set(step) | {"Hood"}
    for side in (" L", " R"):
        wanted.update(name + side for name in ("Front fender", "Cowl corner cover", "Hinge slot rim"))
    parts = {}
    for body in glb(car):
        key = body.meta["component"]
        if key in wanted:
            require(key not in parts, "Ambiguous GLB name")
            parts[key] = body
    require(wanted == parts.keys(), "Missing glTF partner")
    meshes = {name: part.solid() for name, part in parts.items()}
    playback = root / "reports/playback.json"
    motion = root / "reports/motion.json"
    result = Probe(meshes, step).inspect()
    result.update(
        glb_sha256=sha256(car),
        motion_sha256=sha256(motion),
        playback_sha256=sha256(playback),
        inputs={p: sha256(cad_root / p) for p in list(sources) + ["cad/hood-linkage.step"]},
        units="mm",
        fit_verified=False,
        scope="Radial material, pin passages, paired interfaces and track motion in the model only.",
        motion=trace(motion),
        indexed_sweeps=sweep(parts, meshes, json.loads(motion.read_bytes()), json.loads(playback.read_bytes())),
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
