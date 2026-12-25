"""Check the door mirror fixtures using the installed meshes. All dimensions in mm."""

import argparse
import json
from pathlib import Path

import manifold3d as man
import numpy as np
from scipy.spatial.transform import Rotation

from p2_geometry import glb, sha256, require


def cylinder(origin, d, radius, lo, hi):
    x = np.array([1.0, 0.0, 0.0])
    z = np.cross(x, d)
    return man.Manifold.cylinder(hi - lo, radius, radius, 88).transform(
        np.column_stack([x, -z, d, origin + lo * d])
    )


def inspect(root):
    keys = json.loads((root / "reports/motion.json").read_text())
    objs = {
        p.id: p
        for p in glb(root / "vehicle.glb")
        if p.id.startswith(
            (
                "mirrors-",
                "door-structure-front-door-inner-pressing-",
                "panels-front-door-",
                "side-glass-front-door-glass-",
            )
        )
    }
    solids = {k: p.solid() for k, p in objs.items()}
    screws = []
    joint = []
    travel = []
    folds = []
    eyes = []
    for hand, sign in [("r", 1.0), ("l", -1.0)]:
        other = lambda k: solids[k + "-" + hand]
        mirror = lambda k: other("mirrors-mirror-" + k)
        plate = mirror("mounting-plate")
        core = mirror("cast-carrier")
        sheet = other("panels-front-door")
        pressing = other("door-structure-front-door-inner-pressing")
        attached = {
            k: p for k, p in solids.items() if k.startswith("mirrors-") and k.endswith("-" + hand)
        }
        fold_id = "mirror-" + hand
        door_id = "front-door-" + hand
        require(keys["channels"][fold_id]["parent"] == door_id, fold_id)
        require(all(objs[k].track in (door_id, fold_id) for k in attached), "mirror on wrong door")
        moving = [k for k in attached if objs[k].track == fold_id]
        for part in [
            "housing",
            "reflector",
            "lower-shroud",
            "indicator",
            "mirror-rotor-sleeve",
            "glass-backing",
        ]:
            require("mirrors-" + part + "-" + hand in moving, (hand, part))
        for part in [
            "underside-optic",
            "pedestal",
            "mirror-journal",
            "mirror-swivel",
            "mirror-door-loom",
        ]:
            require(objs["mirrors-" + part + "-" + hand].track == door_id, (hand, part))
        # The sampled rotations in the closed door's frame should match
        # the machined spindle axis. The opening door carries this frame.
        journal = mirror("journal")
        bb = np.array(journal.bounding_box())
        pivot = (bb[:3] + bb[3:]) * 0.5
        require(np.max(np.abs(pivot[:2] - [1632.0, sign * 889.0])) < 0.001, "mirror spindle")
        pts = np.vstack([objs[k].vertices for k in moving])
        profile = []
        for angle, row in enumerate(keys["tracks"][fold_id]):
            r = Rotation.from_quat(row["q"])
            off = np.array(row["mm"])
            require(
                np.linalg.norm(r.apply(pivot) + off - pivot) < 0.001
                and np.linalg.norm(r.as_rotvec() - [0.0, 0.0, -sign * np.deg2rad(angle)]) < 1.0e-9,
                (hand, angle),
            )
            y = (r.apply(pts)[:, 1] + off[1]) * sign
            profile.append(dict(deg=angle, max_abs_y_mm=float(y.max()), min_abs_y_mm=float(y.min())))
        require(
            abs(profile[0]["max_abs_y_mm"] - 992.5) < 0.001
            and profile[-1]["max_abs_y_mm"] < 929.5
            and len(profile) == 49,
            profile[-1],
        )
        folds.append(dict(side=hand, sampled_moving_head=profile))
        # Check the two lower retainers through both pierced walls.
        n = np.array([-0.013, 0.646 * sign, 0.763])
        n /= np.linalg.norm(n)
        a = np.array([1.0, 0.0, 0.013 / 0.763])
        a /= np.linalg.norm(a)
        b = sign * np.cross(a, n)
        for key, u in [("front", -12.4), ("rear", 12.4)]:
            rivet = mirror(key + "-retainer")
            o = np.array([1667.0, sign * 859.0, 947.0]) + u * a - 23.88 * b
            for t in (0.19 + np.arange(24)) * np.pi / 12.0:
                d0 = np.cos(t) * a + np.sin(t) * b

                def stations(target, r):
                    s = o + d0 * r
                    return sorted(
                        float((h.position - s) @ n) for h in target.ray_cast(s - n * 5.3, s + n * 2.65)
                    )

                for body in (sheet, plate):
                    require(not stations(body, 2.05), (key, hand, "unpierced"))
                rear = stations(plate, 2.57)
                upper = stations(sheet, 2.57)
                end = stations(rivet, 2.57)
                require(
                    len(end) == 4
                    and len(rear) == 2
                    and len(upper) == 2
                    and end[1] < rear[0] < rear[1] < upper[0] < upper[1] < end[2],
                    (key, hand, end, rear, upper),
                )
            eyes.append(dict(side=hand, id=key, sections=24))
        loose = [k for k in attached if "access-plug" in k]
        require(len(loose) == 2, loose)
        # The service tool starts on the cabin side of the exposed pressing.
        # The glass, regulator and covers are outside this particular check.
        d = np.array([0.0, sign, 0.27])
        d /= np.linalg.norm(d)
        z = sign * np.cross([1.0, 0.0, 0.0], d)
        x = np.array([1.0, 0.0, 0.0])
        origin = np.array([1667.0, sign * 859.0, 947.0])
        for name, u, v in [
            ("front-upper", -27.0, 7.62),
            ("front-lower", -27.0, -7.62),
            ("rear", 27.0, 7.62),
        ]:
            bolt = mirror(name + "-screw")
            p = origin + u * x + v * z

            def hits(shape, delta, lo=-38.0, hi=-11.0):
                point = p + delta
                return np.array(
                    sorted(
                        float((h.position - point) @ d)
                        for h in shape.ray_cast(point + lo * d, point + hi * d)
                    )
                )

            for a in np.arange(24) * np.pi / 12.0 + 0.074:
                radial = np.cos(a) * x + np.sin(a) * z
                require(not len(hits(plate, radial * 3.45)), name)
                require(np.allclose(hits(plate, radial * 3.72), [-27, -24], atol=0.007), name)
                require(not len(hits(core, radial * 3.01, -26.0, -12.1)), name)
                require(np.allclose(hits(core, radial * 3.18, -26.0, -12.1), [-23.72], atol=0.007), name)
                require(np.allclose(hits(bolt, radial * 2.84, -22.0, -11.0), [-14.07], atol=0.08), name)
            head = cylinder(p, d, 6.67, -139.0, -27.11)
            obstacles = {
                k: t
                for k, t in attached.items()
                if k not in loose and not k.endswith(name + "-screw-" + hand)
            }
            obstacles.update(outer=sheet, inner=pressing)
            gap, near = min((head.min_gap(t, 12.0), k) for k, t in obstacles.items())
            require(gap > 0.03, (hand, name, "head path", gap, near))
            clear, obstacle = min(
                (head.min_gap(t, 12.0), k) for k, t in obstacles.items() if t is not plate
            )
            require(clear > 0.15, (hand, name, clear, obstacle))
            gap2 = min(bolt.min_gap(t, 2.0) for t in (core, plate))
            require(0.08 < gap2 < 0.39, (name, gap2))
            screws.append(
                dict(
                    side=hand,
                    seat=name,
                    extraction_proxy_radius_mm=6.67,
                    gap_to_proxy_mm=gap,
                    nearest=near,
                    gap_beyond_seat_capped_at_12_mm=clear,
                    nearest_beyond_seat=obstacle,
                    thread_proxy_gap_mm=gap2,
                )
            )
        for a, b in [
            ("mounting-plate", "cast-carrier"),
            ("spring-catch", "mounting-plate"),
            ("spring-catch", "cast-carrier"),
            ("loom-grommet", "door-loom"),
            ("swivel", "journal"),
            ("journal", "rotor-sleeve"),
            ("front-retainer", "mounting-plate"),
            ("rear-retainer", "mounting-plate"),
        ]:
            gap = mirror(a).min_gap(mirror(b), 5.0)
            require(0.055 < gap < 1.25, (hand, a, b, gap))
            joint.append(dict(side=hand, parts=[a, b], mm=gap))
        for name, body, part in [
            ("paired-access-plug", pressing, "inner"),
            ("round-access-plug", pressing, "inner"),
            ("loom-grommet", pressing, "inner"),
            ("pad", sheet, "outer"),
            ("mounting-plate", sheet, "outer"),
            ("cast-carrier", sheet, "outer"),
        ]:
            gap = body.min_gap(mirror(name), 4.0)
            require(0.055 < gap < 1.75, (hand, name, part, gap))
            joint.append(dict(side=hand, parts=[name, part], mm=gap))
        # Check the sliding window again with all service covers installed.
        glass = other("side-glass-front-door-glass")
        poses = keys["tracks"]["front-window-" + hand]
        samples = []
        require(len(poses) == 101, "window path changed")
        for i, row in enumerate(poses):
            pose = np.column_stack([Rotation.from_quat(row["q"]).as_matrix(), row["mm"]])
            pane = glass.transform(pose)
            bb = np.asarray(pane.bounding_box())
            gap, near = 20.0, None
            for k, t in attached.items():
                a = np.asarray(t.bounding_box())
                if max(np.max(a[:3] - bb[3:]), np.max(bb[:3] - a[3:])) >= gap:
                    continue
                val = pane.min_gap(t, gap)
                if val < gap:
                    gap, near = val, k
            require(gap > 0.055, (hand, i, near, gap))
            samples.append(dict(percent=i, nearest=near, capped_at_20_mm=gap))
        travel.append(
            dict(
                side=hand, observations=samples, minimum=min(samples, key=lambda k: k["capped_at_20_mm"])
            )
        )
    return dict(
        vehicle_sha256=sha256(root / "vehicle.glb"),
        fit_verified=False,
        limits="Model only. Rigid samples. Tool corridors exclude the glass, regulator, access covers, interior trim and other systems. No installation, thread or load prediction.",
        screws=screws,
        joints=joint,
        retainers=eyes,
        fold_study=folds,
        window_travel=travel,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    report = inspect(root)
    (root / "reports" / "mirror-check.json").write_text(json.dumps(report, indent=2) + "\n")
    print(
        len(report["screws"]),
        "screw paths",
        len(report["joints"]),
        "interfaces",
        [q["minimum"] for q in report["window_travel"]],
    )
