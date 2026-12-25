"""Recheck the four cards in vehicle mm on the delivered meshes and pane tracks."""

import json
import itertools
import sys
from pathlib import Path
import numpy as np
from scipy.spatial.transform import Rotation
from p2_geometry import glb, require, sha256, solid, common


def group(parts):
    # Concatenate the independently validated, disjoint shells. This avoids
    # merging their interfaces or rebuilding the tree at each pose.
    points, indices, count = [], [], 0
    for p in parts:
        points.append(p.vertices)
        indices.append(count + p.faces.astype(np.int64))
        count += len(p.vertices)
    return solid(np.vstack(points), np.vstack(indices))


def sweep(glass, targets, keys, fine):
    """Enclose every playback position by its motion from a nearby anchor.

    Rigid displacement between two poses is affine over a box. The norm
    at each enclosed vertex is bounded by the worst of the eight corners.
    A small measured gap causes direct subdivision of that index range.
    """
    require(len(keys) == 101 and len(fine) == 1001, "Incomplete window tracks")
    path = np.asarray(fine)
    require(np.array_equal(path[::10], [r["q"] + r["mm"] for r in keys]), "Key mismatch")
    require(np.all(np.abs(np.linalg.norm(path[:, :4], axis=1) - 1.0) < 1e-10), "Rigid track")
    turns = Rotation.from_quat(path[:, :4]).as_matrix()
    corners = np.array(list(itertools.product(*zip(glass.vertices.min(0), glass.vertices.max(0)))))
    poses = corners @ turns.transpose(0, 2, 1) + path[:, None, 4:]
    solid = glass.solid()
    count = 0
    rows = []

    def span(a, b):
        nonlocal count
        i = (a + b) // 2
        debit = np.linalg.norm(poses[a : b + 1] - poses[i], axis=2).max()
        m = np.column_stack((turns[i], path[i, 4:]))
        obj = solid.transform(m)
        gap, label = min((obj.min_gap(target, debit + 6.0), name) for name, target in targets.items())
        count += 1
        require(gap > 0.005, f"Pane overlap at {i / 10} on {label}")
        if gap > debit + 1.25 or a == b:
            rows.append([a, b, i, float(gap), float(debit), label])
        else:
            span(a, i)
            span(i + 1, b)

    for a in range(0, 1001, 10):
        span(a, min(a + 9, 1000))
    require([idx for a, b, *_ in rows for idx in range(a, b + 1)] == list(range(1001)), "Coverage")
    low = min(gap - debit for a, b, i, gap, debit, label in rows)
    return dict(
        playback_poses=1001, anchors=count, checks=count * len(targets), lower_bound_mm=low, leaves=rows
    )


def midpoint_at(part, z):
    tri = part.vertices[part.faces]
    points = []
    for n in range(3):
        a, b = tri[:, n], tri[:, (n + 1) % 3]
        idx = (a[:, 2] < z) != (b[:, 2] < z)
        a, b = a[idx], b[idx]
        points.extend(a[:, 0] + (b[:, 0] - a[:, 0]) * (z - a[:, 2]) / (b[:, 2] - a[:, 2]))
    require(len(points) >= 4, "Release section missing")
    return (min(points) + max(points)) * 0.5


def check(root):
    path = root / "vehicle.glb"
    report = root / "reports"
    coarse = report / "motion.json"
    detail = report / "playback.json"
    motion = json.loads(coarse.read_text())
    fine = json.loads(detail.read_text())
    require(not fine["fit_verified"] and fine["steps_per_unit"] == 10, "Playback basis changed")
    parts = {p.id: p for p in glb(path) if p.id.startswith(("door-trim-", "side-glass-", "window-lifts-"))}
    out = dict(
        fit_verified=False,
        glb_sha256=sha256(path),
        motion_sha256=sha256(coarse),
        playback_sha256=sha256(detail),
        scope="Illustrated US LHD cards. Discrete installed transforms, no seals under load or physical clearance prediction.",
        leaf_fields=[
            "first_index",
            "last_index",
            "tested_index",
            "gap_capped_mm",
            "maximum_motion_mm",
            "target",
        ],
        doors={},
    )
    for end, side in itertools.product(("front", "rear"), ("l", "r")):
        front = end == "front"
        driver = front and side == "l"
        door = f"{end}-door-{side}"
        prefix = f"door-trim-{end}-door-"
        glass = parts[f"side-glass-{end}-door-glass-{side}"]
        require(
            glass.track == f"{end}-window-{side}" and motion["channels"][glass.track]["parent"] == door,
            "Detached pane",
        )
        card = {
            p.id[len(prefix) : -2]: p
            for p in parts.values()
            if p.id.startswith(prefix) and p.id.endswith("-" + side)
        }
        require(len(card) > 32 and all(p.track == door for p in card.values()), f"{door} has detached pieces")
        for k in ("upper-pad", "elbow-cushion", "armrest-pad"):
            require(card[k].meta["finish_role"] == "bolster", door + " lost upholstery " + k)
        require(
            card["textile-insert"].meta["finish_role"] == ""
            and card["textile-insert"].finish == "Charcoal textile",
            door + " textile colour",
        )
        require(card["inlay-web"].meta["finish_role"] == "", door + " structural web got decorative trim")
        memory = {k for k in card if k.startswith("memory-")}
        require(len(memory) == (8 if driver else 0), door + " memory keys")
        n = sum(k.startswith("window-switch-") and k[14:].isdigit() for k in card)
        require(n == (4 if driver else 1), door + " switch count")
        refs = {
            "release-lever": (1860, 950) if front else (2800, 950),
            "grab-button": (1825, 837) if front else (2768, 835),
        }
        if driver:
            refs.update(
                {"window-switch-1": (1976, 806), "window-switch-3": (2016, 806), "memory-insert": (1910, 590)}
            )
        if not front:
            refs.update({"upper-speaker-grille": (2680, 945), "window-switch-1": (2910, 813)})
        coords = {}
        for key, v in refs.items():
            p = card[key].vertices
            x, _, z = (p.min(0) + p.max(0)) / 2
            require(np.allclose([x, z], v, rtol=0, atol=1.75), f"{door} {key} moved to {x:.2f}, {z:.2f}")
            coords[key] = [x, z]
        elbow = card["elbow-cushion"].vertices[:, 2].max()
        require(abs(elbow - (819 if front else 826)) < 0.3, door + " elbow")
        pull = card["release-bezel"]
        lean = midpoint_at(pull, 964.033) - midpoint_at(pull, 936.033)
        require(lean < -4.0, door + " release opening reversed")
        targets = {name: card[name].solid() for name in ("window-ledge", "waist-return")}
        targets["rest"] = group([p for name, p in card.items() if name not in targets])
        result = sweep(glass, targets, motion["tracks"][glass.track], fine["tracks"][glass.track])
        # At the closed pose a deliberate outward translation of the return
        # must hit the pane. This also guards against a mismatch of units.
        mock = targets["waist-return"].translate([0, 6.0 if side == "r" else -6.0, 0])
        bad = common(glass.solid(), mock)
        require(bad and bad["volume_mm3"] > 1.0, door + " insensitive pane test")
        drive = parts[f"window-lifts-{end}-door-lift-reduction-case-{side}"]
        require(drive.track == door, door + " motor moved")
        gap = drive.solid().min_gap(card["pocket-liner"].solid(), 150.0)
        require(gap > 0.25, door + " pocket intrusion")
        out["doors"][door] = dict(
            pieces=len(card),
            xz_mm=coords,
            elbow_top_mm=elbow,
            bezel_lean_mm=lean,
            rocker_count=n,
            window=result,
            case_to_liner_mm=gap,
            displaced_return_negative=bad,
        )
        print(
            door,
            len(card),
            "parts",
            n,
            "switches",
            f"{lean:.3f} mm lean, motor to liner {gap:.3f} mm, pane bound {result['lower_bound_mm']:.3f} mm",
            flush=True,
        )
    require(sum(d["pieces"] for d in out["doors"].values()) == 203, "Incomplete cards")
    (report / "door-card-check.json").write_text(json.dumps(out, indent=2) + "\n")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
