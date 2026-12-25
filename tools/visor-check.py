"""Reopen both visor mechanisms and check discrete motion in the installed GLB.
Only the reconstructed shapes and rest of the cabin in the delivery pose.
"""

import argparse
from functools import lru_cache
import json
from pathlib import Path

import numpy as np
from scipy.spatial.transform import Rotation

from p2_geometry import glb, require, sha256, common
from p2_sweep import stack, points, follow, radial, scan


def turn(point, line, angles):
    ans = np.tile(np.eye(4), (len(angles), 1, 1))
    ans[:, :3, :3] = Rotation.from_rotvec(np.deg2rad(angles)[:, None] * line).as_matrix()
    ans[:, :3, 3] = point - ans[:, :3, :3] @ point
    return ans


def coincide(poses, expected, part):
    box = points(part.bounding_box())
    actual = box @ poses[:, :3, :3].transpose(0, 2, 1) + poses[:, None, :3, 3]
    goal = box @ expected[:, :3, :3].transpose(0, 2, 1) + expected[:, None, :3, 3]
    error = float(np.linalg.norm(actual - goal, axis=2).max())
    require(error < 1e-7, ("Reconstructed hinge line", error))
    return error


def inspect(root):
    reports = root / "reports"
    vehicle = root / "vehicle.glb"
    control = reports / "motion.json"
    recorded = reports / "playback.json"
    model = json.loads(control.read_text())
    movie = json.loads(recorded.read_text())
    require(
        not movie["fit_verified"] and not model["fit_verified"] and movie["steps_per_unit"] == 10,
        "Playback basis",
    )
    keys, fine = model["tracks"], movie["tracks"]
    require(
        model["visor_limits"]
        == [dict(front=50.0, lid="vanity-" + s, visor="visor-" + s) for s in ("l", "r")],
        "Lid limit",
    )
    records = {}
    for mesh in glb(vehicle):
        lo = mesh.vertices.min(0)
        hi = mesh.vertices.max(0)
        # This box is checked against each moving envelope below.
        if np.all(hi >= [1650, -700, 1000]) and np.all(lo <= [2520, 700, 1475]):
            records[mesh.id] = mesh

    @lru_cache(maxsize=None)
    def item(k):
        return records[k].solid()

    data = dict(
        fit_verified=False,
        scope=__doc__,
        glb_sha256=sha256(vehicle),
        playback_sha256=sha256(recorded),
        motion_sha256=sha256(control),
        fields=["first", "last", "anchor", "gap_capped_mm", "max_displacement_mm", "target"],
        sides={},
    )
    for side, sgn in (("l", -1.0), ("r", 1.0)):
        name = "visor-" + side
        hinge = name + "/elbow"
        cover = "vanity-" + side

        def k(n):
            return "overhead-visor-" + n + "-" + side

        def p(n):
            return item(k(n))

        pad = {i: m for i, m in records.items() if i.startswith("overhead-visor-") and i.endswith("-" + side)}
        require(len(pad) == 14, "Leaf count changed")
        for i, m in pad.items():
            expected = (
                ""
                if i in (k("retainer"), k("hinge-plate"))
                else hinge
                if i == k("hinge-elbow")
                else cover
                if i == k("vanity-lid")
                else name
            )
            require(m.track == expected, (m.id, m.track, expected))
        main = stack([m for m in pad.values() if m.track in (name, cover)])
        elbow = p("hinge-elbow")
        lid = p("vanity-lid")
        drop, swing, flip = [follow(keys, fine, track) for track in (name, hinge, cover)]
        require(len(drop) == len(swing) == 1001 and len(flip) == 971, "Range")
        # Independent rotation of the stock in the vehicle frame.
        reflect = np.diag([1.0, sgn, 1.0])
        base = reflect @ Rotation.from_euler("YX", [-6.25, -4.15], degrees=True).as_matrix()
        origin = reflect @ [2060.0, 310.0, 1322.6]
        u, v, w = base.T

        def loc(x, y, z):
            return origin + base @ [x, y, z]

        t = np.arange(1001) * 0.1
        a = turn(loc(-61, 136, 0), v, sgn * 101.0 * np.minimum(t / 50.0, 1.0))
        b = turn(loc(-61, 136, 24), w, sgn * 91.0 * np.maximum(t / 50.0 - 1.0, 0.0))
        c = turn(loc(-45, 0, 8.6), v, -sgn * np.arange(971) * 0.1)
        errors = [coincide(drop, b @ a, main), coincide(swing, b, elbow), coincide(flip, c, lid)]
        checks = {}
        for label, y in (
            ("vanity-hinge-1", -67.0),
            ("vanity-hinge-2", -8.0),
            ("vanity-hinge-3", 54.0),
            ("vanity-lid", -51.0),
            ("vanity-lid", 37.0),
        ):
            checks[f"{label} {y:g}"] = radial(
                p("vanity-pivot"),
                p(label),
                loc(-45, y, 8.6),
                u,
                w,
                1.19 if label == "vanity-lid" else 1.10,
                0.88,
            )
        checks["elbow leaf"] = radial(elbow, p("padded-leaf"), loc(-61, 88, 0), u, w, 5.05, 4.5)
        checks["elbow plate"] = radial(elbow, p("hinge-plate"), loc(-61, 136, 12), u, v, 5.1, 4.5)
        checks["clip seat"] = radial(
            p("clip-bar"), p("retainer"), loc(-61, -124, 0), u, w, 3.58, 3.14, lambda d: d @ u > -0.15
        )
        for y in (-150.0, -98.0):
            checks[f"clip leaf {y:g}"] = radial(
                p("clip-bar"), p("padded-leaf"), loc(-61, y, 0), u, w, 3.75, 3.14
            )
        controls = []
        for probe, seat, shift in (
            ("clip-bar", "retainer", -1.0 * u),
            ("hinge-elbow", "hinge-plate", 1.3 * u),
            ("vanity-pivot", "vanity-lid", 0.65 * w),
            ("vanity-pivot", "vanity-hinge-2", 0.65 * u),
        ):
            bad = common(p(probe).translate(shift), p(seat))
            require(bad and bad["volume_mm3"] > 0.05, ("Weak control", probe, seat))
            controls.append(dict(probe=probe, seat=seat, shift_mm=shift.tolist(), overlap=bad))
        lidpath = drop[500] @ flip
        study = ((main, drop), (elbow, swing), (lid, lidpath))
        for piece, poses in study:
            corners = points(piece.bounding_box())
            path = corners @ poses[:, :3, :3].transpose(0, 2, 1) + poses[:, None, :3, 3]
            low, high = path.min((0, 1)), path.max((0, 1))
            require(
                np.all(low > [1655, -695, 1005]) and np.all(high < [2515, 695, 1470]),
                ("Visor envelope", low, high),
            )
        around = {i: item(i) for i in records if i not in pad or not records[i].track}
        own = {i: item(i) for i, m in pad.items() if m.track == name}
        # Drop relative to the elbow is constant in phase two. The lid
        # moves relative to the complete visor only in the forward pose.
        relative = np.linalg.inv(swing) @ drop
        require(np.max(np.abs(relative[500:] - relative[500])) < 1e-8, "Elbow swing")
        results = dict(
            leaf=scan(main, drop, around, name + " cabin"),
            elbow=scan(elbow, swing[500:], around, name + " spindle"),
            stem=scan(main, relative[:501], {k("hinge-elbow"): elbow}, name + " elbow"),
            lid=scan(lid, flip, own, name + " knuckles"),
            vanity=scan(lid, lidpath, {**around, k("hinge-elbow"): elbow}, name + " lid in cabin"),
        )
        data["sides"][side] = dict(
            registered_error_mm=max(errors), sections=checks, controls=controls, motion=results
        )
    return data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    out = args.out or args.root / "reports" / "visor-check.json"
    result = inspect(args.root)
    out.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print("Both visors, hinge sections and negative controls passed")
