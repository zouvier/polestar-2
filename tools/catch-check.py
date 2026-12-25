"""Verify the illustrated open throat, stationary loop, and liftback transforms.

All distances refer to the exported mesh in its estimated pose. The lock is
drawn released. This does not model engagement, force, travel under load or
the electrical sequence of a production lock.
"""

from collections import Counter
from functools import lru_cache
import json
from pathlib import Path
import sys

import numpy as np
from scipy.spatial.transform import Rotation
from p2_geometry import common, glb, require, sha256

PIVOT = np.array([3488.0, 0.0, 1387.0])
WIRE = "Sill catch"
FORK = "Liftback lock fork"
COVER = "Liftback lock cover"
CUP = "Sill catch recess"


def transform(angle):
    r = Rotation.from_euler("y", -angle, degrees=True).as_matrix()
    return np.column_stack([r, PIVOT - r @ PIVOT])


def sampled(doc):
    """Resolve each moving endpoint independently of the viewer."""
    poses = doc["checks"]["gate_passage"]
    expected = {key for key in doc["tracks"] if key.split("/")[0] == "liftback"}
    require(set(poses) == expected and len(expected) == 6, "Missing short-travel tracks")
    matrices = {}
    for name, rows in poses.items():
        require(len(rows) == 351, name)
        q = np.array([r["q"] for r in rows])
        t = np.array([r["mm"] for r in rows])
        require(np.allclose(np.linalg.norm(q, axis=1), 1, rtol=0, atol=1e-9), name)
        require(rows[::100] == doc["tracks"][name][:4], name + " coarse keys changed")
        matrices[name] = np.concatenate([Rotation.from_quat(q).as_matrix(), t[:, :, None]], axis=2)
    path = np.stack([transform(k / 100) for k in range(351)])
    require(np.allclose(matrices["liftback"], path, atol=1e-8, rtol=0), "Hinge or rotation sign")
    errors = {}
    for key, j in doc["checks"]["joints"].items():
        if j["a"] not in expected:
            continue

        def endpoint(name):
            p = np.array(j["point_mm"])
            return matrices[name] @ np.append(p, 1) if name else p

        err = np.linalg.norm(endpoint(j["a"]) - endpoint(j["b"]), axis=1)
        require(np.all(np.isfinite(err)) and max(err) < 1e-7, "Detached joint " + key)
        errors[key] = float(max(err))
    require(len(errors) == 6, "Gate joint count")
    return errors


def sweep(solids, moving, fixed):
    # The farthest vertex radius bounds the distance moved by every point
    # on that part over a given rotation. Subdivide when neither the box
    # nor the measured midpoint separation settles the complete interval.
    best = {"gap_mm": 50.0}
    count = Counter()
    epsilon = 0.01
    guard = 0.001
    lower = best["gap_mm"]
    for name in moving:
        part = solids[name]
        pts = np.asarray(part.to_mesh64().vert_properties)[:, :3]
        radius = np.max(np.linalg.norm((pts - PIVOT)[:, ::2], axis=1))

        @lru_cache(None)
        def pose(t):
            item = part.transform(transform(t))
            return item, np.array(item.bounding_box()).reshape(2, 3)

        for other in fixed:
            count["pairs"] += 1
            target = solids[other]
            a, b = np.array(target.bounding_box()).reshape(2, 3)

            def segment(lo, hi):
                mid = (lo + hi) / 2
                posed, (x, y) = pose(mid)
                debit = radius * np.deg2rad((hi - lo) / 2) + guard
                bound = np.linalg.norm(np.maximum(np.maximum(a - y, x - b), 0)) - debit
                if bound >= best["gap_mm"] - epsilon:
                    count["boxes"] += 1
                    return bound
                if debit < 5:
                    count["distances"] += 1
                    d = posed.min_gap(target, best["gap_mm"] + debit + 0.2)
                    require(d > 0 and np.isfinite(d), f"{name} touches {other} at {mid}")
                    if d < best["gap_mm"]:
                        best.update(gap_mm=d, angle_deg=mid, moving=name, stationary=other)
                    if d - debit >= best["gap_mm"] - epsilon:
                        return d - debit
                require(hi - lo > 1e-6, "Unresolved short travel interval")
                return min(segment(lo, mid), segment(mid, hi))

            lower = min(lower, segment(0.0, 60.0))
    require(count["pairs"] == 208 and 1.10 < lower <= best["gap_mm"] < 1.15, "Passage changed")
    require(
        best["gap_mm"] - lower <= epsilon + 1e-8 and best["moving"] == COVER and best["stationary"] == CUP,
        "Incorrect controlling pair",
    )
    return dict(lower_mm=lower, upper=best, allowance_mm=guard, **count)


def audit(root):
    path = root / "vehicle.glb"
    keys = root / "reports/motion.json"
    doc = json.loads(keys.read_bytes())
    require(doc["channels"]["liftback"]["max"] == 60, "Liftback end")
    errors = sampled(doc)
    solids = {}
    moving = []
    fixed = []
    for part in glb(path):
        n = part.meta["component"]
        if n.startswith("Liftback lock ") and n != "Liftback lock switch":
            moving.append(n)
        elif n.startswith("Sill catch"):
            fixed.append(n)
        elif n not in ("Liftback inner pressing", "Tailgate latch ledge"):
            continue
        require(n not in solids, "Duplicate " + n)
        require(part.track == ("liftback" if n.startswith("Liftback ") else ""), n + " parent")
        solids[n] = part.solid()
    require((len(moving), len(fixed)) == (13, 16), "Incomplete sill receiver")
    wire = solids[WIRE]
    samples = []
    for deg in (0.0, 0.25, 0.5, 0.75, 1.0, 1.5, 2.0, 3.5):
        t = transform(deg)
        gap = solids[FORK].transform(t).min_gap(wire, 150.0)
        p = t[:, :3].T @ (np.array([4416.0, 0, 764.5]) - t[:, 3])
        samples.append(dict(angle_deg=deg, wire_in_lock_frame_mm=p.tolist(), fork_gap_mm=gap))
    require(1.20 < samples[0]["fork_gap_mm"] < 1.23 and samples[-1]["fork_gap_mm"] > 40.0, "Fork path")
    require(
        np.allclose(samples[4]["wire_in_lock_frame_mm"], [4404.99, 0, 748.4], atol=0.02, rtol=0),
        "Withdrawal direction",
    )
    negatives = []
    for a, b, angle, y in (
        (FORK, WIRE, -0.1, 0.0),
        (FORK, WIRE, 0.0, 1.68),
        ("Liftback lock screw R", "Liftback inner pressing", 0.0, 1.17),
        ("Sill catch screw L", "Tailgate latch ledge", 0.0, 1.17),
    ):
        trial = solids[a].transform(transform(angle)).translate((0.0, y, 0.0))
        v = common(trial, solids[b])
        require(v and v["volume_mm3"] > 1.0, a + " interference control did not fail")
        negatives.append(dict(a=a, b=b, deg=angle, shift_y_mm=y, intersection_mm3=v["volume_mm3"]))
    result = dict(
        fit_verified=False,
        scope="Released profile only, rigid estimated motion",
        vehicle_sha256=sha256(path),
        motion_sha256=sha256(keys),
        joint_max_errors_mm=errors,
        angles_per_track=351,
        passage=sweep(solids, sorted(moving), sorted(fixed)),
        withdrawal=samples,
        negative_controls=negatives,
    )
    (root / "reports/catch-check.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print("Liftback loop, 6 tracks, 4 failed controls", result["passage"])


if __name__ == "__main__":
    audit(Path(sys.argv[1]))
