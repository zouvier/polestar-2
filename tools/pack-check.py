"""Reopen the pack in vehicle position. Verify digital seats and exploded states.

The mock modules contain no cell, electrical or service information. This
does not assert dimensions, packaging, safety or disassembly of a real pack.
"""

from pathlib import Path
from itertools import combinations
from collections import Counter
import argparse
import json
import numpy as np

from p2_geometry import glb, require, sha256


def inspect(root):
    src = root / "vehicle.glb"
    parts = {p.id: p for p in glb(src) if p.meta["class"].startswith("Battery")}
    count = Counter(p.meta["class"] for p in parts.values())
    require(
        count == {"Battery": 81, "Battery thermal": 10, "Battery modules": 119, "Battery disconnect": 40},
        str(count),
    )
    solid = {k: m.solid() for k, m in parts.items()}
    plates = {k: v for k, v in solid.items() if parts[k].meta["class"] == "Battery thermal"}
    blocks = {
        k: v for k, v in parts.items() if v.meta["class"] == "Battery modules" and v.meta["role"] != "support"
    }
    require(
        all(p.track == "" and p.meta["explode_mm"] == [0, 0, -252] for p in parts.values()),
        "Pack drop is not rigid",
    )
    spans = {k: np.array(p.meta["stack_mm"]) for k, p in parts.items()}
    box = {k: np.array([p.vertices.min(0), p.vertices.max(0)]) for k, p in parts.items()}
    # The small heads follow the lid rim in the display.
    prefix = "battery-forward-rim-head-"
    heads = set()
    for side, sign in (("r", 1), ("l", -1)):
        parent = solid["battery-forward-cover-" + side]
        for i in range(11):
            key = f"{prefix}{i + 1:02}-{side}"
            heads.add(key)
            target = [1554 + 74 * i, sign * 670.5, 253.15]
            require(
                parts[key].meta["role"] == "hardware"
                and np.array_equal(spans[key], [0, 0, 416])
                and np.allclose(box[key].mean(axis=0), target, atol=0.0004, rtol=0)
                and abs(parent.min_gap(solid[key], 1.0) - 0.5) < 0.0004,
                f"Invalid lid detail {key}",
            )
    require(heads == {k for k in parts if k.startswith(prefix)}, "Forward lid count")
    ordered = equal = detail = trials = 0
    samples = np.unique(np.r_[0:1.01:0.05, 0.251, 0.252, 0.325, 0.35])
    worst = np.inf
    for a, b in combinations(parts, 2):
        rel = spans[b] - spans[a]
        if not np.any(rel):
            equal += 1
            continue
        u, v = box[a], box[b]
        g = np.maximum(u[0] - v[1] - np.maximum(0, rel), v[0] - u[1] + np.minimum(0, rel))
        if np.max(g) > 0.01:
            ordered += 1
            continue
        detail += 1
        for t in samples:
            lo, hi = v + t * rel
            if np.any(np.maximum(u[0] - hi, lo - u[1]) > 0.01):
                continue
            trials += 1
            moved = solid[b].translate(tuple(t * rel))
            distance = solid[a].min_gap(moved, 20.0)
            require(
                distance > 0.02 and (solid[a] ^ moved).is_empty(), f"Exploded view collision {a} {b} {t:.4f}"
            )
            worst = min(worst, distance)
    # Deliberately revive the lateral motion which cuts through a lid
    # despite both end poses clearing. A sampled end-pose test misses it.
    a = solid["battery-forward-cover-r"]
    b = solid["battery-modules-forward-right-lid-10"]
    for t in (0.0, 0.30, 1.0):
        common = a.translate((0, 166 * t, 0)) ^ b.translate((0, 0, 80 * t))
        require(common.is_empty() == (t != 0.30), f"Missed invalid display control at {t}")
    report = []
    for i in range(1, 28):
        group = {k: p for k, p in blocks.items() if k.endswith(f"-{i:02}")}
        require(len(group) == 4, str(group.keys()))
        (body,) = [k for k, p in group.items() if p.meta["role"] == "module"]
        pts = np.concatenate([p.vertices for p in group.values()])
        lo, hi = pts.min(0), pts.max(0)
        dims = hi - lo
        require(
            np.allclose(sorted(dims), [80, 142, 354], atol=0.0004, rtol=0),
            f"Unexpected envelope {body} {dims}",
        )
        if 5 <= i <= 8:
            require(
                "reduced" not in group[body].meta["component"] and "reduced" in body,
                f"Legacy ID or corrected title missing {body}",
            )
        center = (lo + hi) / 2
        seats = set()
        heights = []
        for dx, dy in [(0, 0), (-0.35, 0.35), (0.35, 0.35), (0.35, -0.35), (-0.35, -0.35)]:
            x = center[0] + dims[0] * dx
            y = center[1] + dims[1] * dy
            p = np.array([x, y, lo[2] - 0.125])
            z = np.array([0, 0, 1.0])
            (bottom,) = solid[body].ray_cast(p, p + z)
            ((name, plate),) = [(k, h) for k, m in plates.items() for h in m.ray_cast(p, p - z)]
            gap = bottom.position[2] - plate.position[2]
            require(abs(gap - 0.25) < 0.00025, f"Unexpected digital joint {body} on {name}: {gap}")
            seats.add(name)
            heights.append(float(gap))
        require(len(seats) == 1, body)
        report.append(
            dict(
                bay=i,
                component_id=body,
                center_mm=center.tolist(),
                size_mm=dims.tolist(),
                plate=seats.pop(),
                model_seam_mm=heights,
            )
        )
    doc = json.loads((root / "reports/pack-display.json").read_text())
    require(
        doc["parts"] == len(parts) == 250
        and doc["pairs"] == equal + ordered + detail == len(parts) * (len(parts) - 1) // 2
        and doc["shared_motion"] == equal
        and not doc["hits"]
        and not doc["fit_verified"],
        "Missing continuous spread proof",
    )
    return dict(
        glb_sha256=sha256(src),
        units="mm",
        fit_verified=False,
        scope="Digital display motion only. Verify installed bodies in parts-check.",
        positions=report,
        visual_lid_heads=len(heads),
        shared_motion_pairs=equal,
        box_exclusions=ordered,
        potential_pairs=detail,
        volume_tests=trials,
        negative_control_fraction=0.3,
        sampled_min_mm=float(worst) if trials else None,
        cxx_continuous_surface=doc,
    )


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("root", type=Path)
    ap.add_argument("--out", type=Path)
    args = ap.parse_args()
    report = inspect(args.root)
    (args.out or args.root / "reports/pack-check.json").write_text(json.dumps(report, indent=2) + "\n")
    print(
        "27 module envelopes, 135 seat probes,",
        report["volume_tests"],
        "solid tests passed. Deliberately invalid spread rejected.",
    )
