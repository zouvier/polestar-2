"""Read back paired panel edges, elastomer gripping lips and a vented bulb from the installed GLB.

The free-state sections describe only the reconstructed model. No compression,
bond, retention, weather performance or fit is established on any real car.
"""
import argparse
import json
from pathlib import Path

import numpy as np
from p2_geometry import glb, require, sha256

HOSTS = {
    "hinge": ("Hinge post", "Hinge post inner", "B pillar", "B pillar inner"),
    "top hinge": ("B pillar", "B pillar inner"),
    "rake": ("A pillar", "A pillar inner"),
    "header": ("Roof side channel", "Inner roof rail"),
    "top lock": ("B pillar inner", "B pillar"),
    "lock": ("B pillar", "B pillar inner"),
    "quarter": ("C pillar inner", "C pillar"),
    "arch": ("C pillar", "C pillar inner"),
    "step": ("entry ledge", "sill facing"),
}


def inspect(scene, traces, door, side):
    label = f"{door} opening {side}"
    prefix = door + " aperture "
    parts = {p.meta["component"][len(prefix):-2]: p for p in scene if p.meta["assembly"] == label}
    require(len(parts) == 14 and all(not p.track for p in parts.values()), f"{label} membership")
    bodies = {k: p.solid() for k, p in parts.items()}
    for k, m in bodies.items():
        require(len(m.decompose()) == 1 and m.genus() == int(k in ("seal", "lip")),
                f"Part must be one solid, and only the two rubber parts close on themselves. {label} {k}")
    sections = np.asarray(traces[door.lower()], float)
    require(sections.shape == (324 if door == "Front" else 312, 5), "Sampling path changed")
    # Mid-span sections avoid the rubber mesh rows and cuts between pressings.
    # Vehicle +Y points to the right. Convert both the start and ray on the left.
    s = .5 * (sections + np.roll(sections, -1, axis=0))
    base = s[:, :3].copy()
    base[:, 0] += 11.3 * s[:, 3]
    base[:, 2] += 11.3 * s[:, 4]
    sign = 1. if side == "R" else -1.
    base[:, 1] *= sign
    out = np.array([0., sign, 0.])
    lines, names = [], []
    for i, p in enumerate(base):
        hits = {}
        for key, shape in bodies.items():
            distances = sorted(36. * v.distance for v in shape.ray_cast(p, p + 36. * out))
            if distances:
                hits[key] = distances
        metal = sorted(set(hits) - {"lip", "seal"})
        require(len(metal) == 2 and metal[0].endswith(" flange") and
                metal[1] == metal[0][:-7] + " return", f"{label} mismatched sheet edges in {i}, {metal}")
        names.append(metal[0][:-7])
        leg, bead = hits["lip"], hits["seal"]
        inner, outer = hits[metal[1]], hits[metal[0]]
        require(list(map(len, (leg, inner, outer, bead))) == [4, 2, 2, 4],
                f"{label} section {i} {hits}")
        lines.append([*leg[:2], *inner, *outer, *leg[2:], *bead])
    require(sum(a != b for a, b in zip(names, names[1:] + names[:1])) == 6, "Unexpected section cuts")
    a = np.array(lines)
    gaps = np.diff(a, axis=1)
    require(gaps.min() > .08 and gaps[:, 9].min() > 12., f"{label} cavity or grip intrusion {gaps.min()}")
    require(np.max(np.abs(gaps[:, [2, 4]] - 1.)) < .26, f"{label} flange wall error")
    require(np.max(np.abs(gaps[:, 3] - .32)) < .2, f"{label} pinchweld separation")
    # A closest approach shows the intended neighbouring panel. It is
    # not a claim of continuous attachment along a seam or a weld check.
    host_gaps = {}
    for station in sorted(set(names)):
        choices = HOSTS[station]
        if station == "step":
            choices = [door + " " + text for text in choices]
        elif station == "hinge":
            choices = choices[:2] if door == "Front" else choices[2:]
        for ending in (" flange", " return"):
            component = station + ending
            shape = bodies[component]
            distance, host = min((shape.min_gap(p.solid(), 3.), p.id) for p in scene
                                 if p.meta["component"][:-2] in choices and p.meta["component"].endswith(" " + side))
            require(.04 < distance < 1., f"{label} {component} to {host}, {distance} mm")
            host_gaps[component] = dict(nearest=host, gap_mm=distance)
    return dict(assembly=label, sections=len(a), reach_mm=36., across_mm=11.3,
                edges_low_mm=a.min(axis=0).tolist(), edges_high_mm=a.max(axis=0).tolist(),
                minimum_grip_space_mm=gaps[:, [1, 5]].min(), minimum_cavity_mm=gaps[:, 9].min(),
                sheets=host_gaps)


def check(root):
    vehicle, route = root/"vehicle.glb", root/"reports/aperture.json"
    traces = json.loads(route.read_text())
    hosts = {n for values in HOSTS.values() for n in values}
    hosts.update(prefix + " " + n for prefix in ["Front", "Rear"] for n in HOSTS["step"])
    scene = [part for part in glb(vehicle) if " aperture " in part.meta["component"]
             or part.meta["component"][:-2] in hosts]
    results = [inspect(scene, traces, door, side) for door in ("Front", "Rear") for side in "LR"]
    return dict(scope=__doc__, fit_verified=False, sha256=sha256(vehicle), sections_sha256=sha256(route),
                sections=sum(r["sections"] for r in results), results=results)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    result = check(args.root)
    out = args.out or args.root/"reports/aperture-check.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print(result["sections"], "grip and cavity sections and 48 separate backing pieces passed")
