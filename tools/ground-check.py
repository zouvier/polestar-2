"""Measure the tyre tangent, shield heights and lowest non-wheel parts in the stock GLB."""

import argparse
import json
from pathlib import Path

import numpy as np
from p2_geometry import glb, require, sha256


def section(items, row, axis, direction, degrees):
    """Rotate a ground normal until its minimum dot products on tyre and body agree."""
    tyres, surfaces, groups = [], [], []
    for part in items:
        v = part.vertices
        if part.id.startswith(row + "-wheels-" + row + "-tyre-"):
            tyres.append(v)
        elif part.meta["class"] not in ("Front wheels", "Rear wheels"):
            # A surface is linear on every facet. Only vertices can be
            # strictly lower than every other point of the triangulation.
            # Keep a superset of all possible contacts between 0° and 29°.
            dist = direction * (v[:, 0] - axis)
            ok = v[:, 2] <= 65.0 + 0.56 * np.maximum(dist, 0.0)
            if ok.any():
                surfaces.append(v[ok])
                groups.append((len(surfaces[-1]), part.id))
    require(len(tyres) == 2 and len(groups) > 0, row)
    sizes = np.cumsum([n for n, _ in groups])

    def projected(points):
        v = np.concatenate(points)
        return v, direction * (v[:, 0] - axis), v[:, 2]

    a, b = projected(tyres), projected(surfaces)

    def test(angle):
        s, c = np.sin(np.radians(angle)), np.cos(np.radians(angle))

        def contact(t):
            points, x, z = t
            h = c * z - s * x
            i = h.argmin()
            return float(h[i] / c), points[i].tolist(), int(i)

        offset, p, _ = contact(a)
        height, q, j = contact(b)
        return {
            "degrees": angle,
            "tyre_at_axle_mm": offset,
            "tyre_point_mm": p,
            "vertical_margin_mm": height - offset,
            "point_mm": q,
            "part": groups[sizes.searchsorted(j, side="right")][1],
        }

    lo, hi = 0.0, 29.0
    require(test(lo)["vertical_margin_mm"] > 0.0 > test(hi)["vertical_margin_mm"], row)
    for _ in range(28):
        mid = (lo + hi) * 0.5
        if test(mid)["vertical_margin_mm"] > 0.0:
            lo = mid
        else:
            hi = mid
    at = test(degrees)
    first = test(hi)
    return {"drawing": at, "contact": first}


def inspect(root, trial=False):
    file = root / "vehicle.glb"
    items = list(glb(file))
    plates = {
        "front": ("Front service shield", 860.0, 146.0),
        "rear": ("Rear axle shield", 3595.0, 161.0),
    }
    low = {}
    for part in items:
        k = part.meta["class"]
        if k in ("Front wheels", "Rear wheels"):
            continue
        alt = float(part.vertices[:, 2].min())
        if k not in low or alt < low[k]["z_mm"]:
            low[k] = {"part": part.id, "z_mm": alt}
    cases = {}
    for row, hand, degrees in [("front", -1, 14.7), ("rear", 1, 21.7)]:
        name, axis, goal = plates[row]
        (plate,) = (p for p in items if p.meta["component"] == name)
        contacts = plate.solid().ray_cast([axis, 0.0, 0.0], [axis, 0.0, 500.0])
        require(len(contacts) >= 2, name)
        level = 500.0 * contacts[0].distance
        require(abs(level - goal) < 0.001, (name, level))
        result = section(items, row, axis, hand, degrees)
        result["shield_centreline_height_mm"] = level
        cases[row] = result
    if not trial:
        doc = json.loads((root / "reports/dimensions.json").read_text())[
            "road_reference"
        ]
        require(
            doc["setup"] == "factory20" and doc["fit_verified"] is False,
            "stock assembly required",
        )
        require(
            {entry["class"] for entry in doc["nonwheel_minima"]} == set(low),
            "group coverage",
        )
        for entry in doc["nonwheel_minima"]:
            require(abs(entry["z_mm"] - low[entry["class"]]["z_mm"]) < 0.001, entry)
        for k, v in cases.items():
            a = doc[k]
            require(abs(v["contact"]["degrees"] - a["tangent_contact_deg"]) < 0.001, k)
            require(
                abs(v["drawing"]["vertical_margin_mm"] - a["vertical_difference_mm"])
                < 0.001,
                k,
            )
            require(v["contact"]["degrees"] >= v["drawing"]["degrees"] - 0.05, (k, v))
            require(
                abs(v["shield_centreline_height_mm"] - doc["shield_samples_mm"][k])
                < 0.001,
                k,
            )
    return {
        "vehicle_sha256": sha256(file),
        "fit_verified": False,
        "compared_to_cpp": not trial,
        "basis": "MY24 EU Performance elevation. Static, full width, fixed hubs. No compliance or operational clearance claim.",
        "nonwheel_minima": low,
        **cases,
    }


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("root", type=Path)
    ap.add_argument(
        "--standalone",
        action="store_true",
        help="GLB measurements only. Skip C++ report comparison and drawing threshold.",
    )
    args = ap.parse_args()
    data = inspect(args.root, args.standalone)
    for key in ("front", "rear"):
        t = data[key]
        print(
            key,
            t["contact"]["part"],
            round(t["contact"]["degrees"], 5),
            "deg",
            round(t["drawing"]["vertical_margin_mm"], 4),
            "mm vertical",
        )
    out = (
        args.root
        / "reports"
        / ("ground-measurement.json" if args.standalone else "ground-check.json")
    )
    out.write_text(json.dumps(data, indent=2) + "\n")
