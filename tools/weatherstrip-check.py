"""Radial sections through the closed doors in an exported study.

The CAD provides ray locations only. The distances, tape/foot order,
bulb cavity and shut faces below are recovered from the GLB floats.
This is a topology and assembly regression. It cannot measure seal crush.
"""
from pathlib import Path
import argparse
import json
import numpy as np
from p2_geometry import glb, require, sha256


def trace(origin, direction, length, candidates, width):
    end = origin + direction * length
    lower, upper = np.minimum(origin, end), np.maximum(origin, end)
    d = np.full((len(origin), width), np.inf)
    label = np.full(len(origin), "", dtype="<U100")
    for item in candidates:
        lo, hi = item.vertices.min(0), item.vertices.max(0)
        rows = np.flatnonzero(((upper >= lo) & (lower <= hi)).all(axis=1))
        if not len(rows):
            continue
        body = item.solid()
        for i in rows:
            hits = body.ray_cast(origin[i], end[i])
            if not hits or hits[0].distance * length >= d[i, 0]:
                continue
            label[i] = item.meta["component"]
            d[i] = np.inf
            for k, hit in enumerate(hits[:width]):
                d[i, k] = hit.distance * length
    return d, label


def stats(rows):
    return dict(zip(("min", "median", "p95", "max"), np.percentile(rows, (0, 50, 95, 100))))


def measure(scene, rays, door, side):
    group = f"{door}-door-{side}"
    name = f"{door.capitalize()} door"
    items = [p for p in scene if p.meta["component"].endswith(" " + side.upper())]
    fixed = [p for p in items if "shut face" in p.meta["component"] and
             p.meta["component"].startswith(door.capitalize())]
    require(len(fixed) == (6 if door == "front" else 8), "Incomplete jamb return set on " + group)
    require(all(not p.track and p.solid().genus() == 0 for p in fixed), "Shut face topology or parent")
    if door == "rear":
        fixed += [p for p in items if p.meta["component"].startswith("C jamb facing ")]
    moving = [p for p in items if p.track == group and p.meta["component"].startswith(name)]
    seal, = [p for p in moving if p.id.endswith("-weatherstrip-" + side)]
    tape, = [p for p in moving if "-weatherstrip-tape-" in p.id]
    base = [p for p in moving if "weatherstrip" not in p.id]
    a, b = seal.solid(), tape.solid()
    require(a.genus() == b.genus() == 1 and len(a.decompose()) == len(b.decompose()) == 1,
            "Expected two closed, independent loops on " + group)
    require((a ^ b).is_empty() and .035 < a.min_gap(b, 2.) < .22, "Backing interferes or detached")
    rays = np.asarray(rays)
    require(rays.shape == ((1088 if door == "front" else 1024), 6), "Unexpected station count")
    require(np.isfinite(rays).all() and np.allclose(np.linalg.norm(rays[:, 3:], axis=1), 1.), "Section axes")
    hand = np.array([1., -1. if side == "l" else 1., 1.])
    p, n = rays[:, :3]*hand, rays[:, 3:]*hand
    rubber = trace(p-n, n, 24., [seal], 5)[0] - 1.
    adhesive = trace(p+n, -n, 4., [tape], 3)[0] - 1.
    bed, bed_labels = trace(p, -n, 18., base, 1)
    strike, labels = trace(p, n, 35., fixed, 1)
    require(np.isfinite(rubber[:, :4]).all() and np.isinf(rubber[:, 4]).all(), "Bulb section " + group)
    require(np.isfinite(adhesive[:, :2]).all() and np.isinf(adhesive[:, 2]).all(), "Tape section " + group)
    require(np.isfinite(bed).all(), "Door inner missing at section " + group)
    wall1, void, wall2 = np.diff(rubber[:, :4], axis=1).T
    tape_wall = adhesive[:, 1] - adhesive[:, 0]
    tape_gap = adhesive[:, 0] + rubber[:, 0]
    back_gap = bed[:, 0] - adhesive[:, 1]
    require(wall1.min() > .6 and wall2.min() > .25 and void.min() > 1.74, "Bulb wall or cavity")
    require(.12 < tape_wall.min() and tape_wall.max() < .34 and .07 < tape_gap.min()
            and tape_gap.max() < .21 and back_gap.min() > .10, "Layer order in " + group)
    gap = strike[:, 0] - rubber[:, 3]
    valid = np.isfinite(gap)
    require(valid.mean() > .96 and gap[valid].min() > 0. and np.median(gap[valid]) < 1.5,
            "Check body-side opposite face on " + group)
    return dict(track=group, sections=len(p), cavity_mm=stats(void), foot_mm=stats(wall1),
                crown_mm=stats(wall2), adhesive_mm=stats(tape_wall), foot_to_tape_mm=stats(tape_gap),
                tape_to_door_mm=stats(back_gap), bed_labels=np.unique(bed_labels).tolist(),
                crown_to_body_mm=stats(gap[valid]), opposite_hits=int(valid.sum()),
                misses=np.flatnonzero(~valid).tolist(),
                large_backing_gaps=np.flatnonzero(back_gap > 2.).tolist(),
                large_opposite_gaps=np.flatnonzero(valid & (gap > 3.)).tolist(),
                labels=np.unique(labels[valid]).tolist())


def check(root):
    path = root/"vehicle.glb"
    layout = root/"reports/door-seals.json"
    spec = json.loads(layout.read_text())
    require(spec["fit_verified"] is False and spec["units"] == "mm", "Door section units")
    scene = [p for p in glb(path) if "shut face" in p.meta["component"] or
             p.meta["component"].startswith(("Front door ", "Rear door ", "C jamb facing "))]
    data = [measure(scene, spec["rays"][door], door, side)
            for door in ("front", "rear") for side in ("l", "r")]
    return dict(fit_verified=False, scope="Undeformed GLB samples. Gaps in the model only. No sealing test.",
                vehicle_sha256=sha256(path), rays_sha256=sha256(layout), loops=data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("root", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    result = check(args.root)
    out = args.out or args.root/"reports/tests/weatherstrip-check.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2, allow_nan=False)+"\n")
    for row in result["loops"]:
        print(row["track"], row["sections"], "body seats", row["opposite_hits"],
              "median gap mm", round(row["crown_to_body_mm"]["median"], 3))
