"""Compare the six sampled opening drawings to the exported vehicle and integer motion frames."""

import argparse
import json
from collections import defaultdict
from pathlib import Path

import ezdxf
import numpy as np
from scipy.spatial import ConvexHull
from scipy.spatial.transform import Rotation
from shapely.geometry import Polygon

from p2_geometry import glb, require, sha256


def read(path):
    return json.loads(path.read_bytes())


def load_curves(path, guides):
    drawing = ezdxf.readfile(path)
    audit = drawing.audit()
    require(drawing.units == 4 and not audit.errors and not audit.fixes, f"Malformed DXF {path}")
    curves = {}
    for entity in drawing.modelspace():
        key = entity.dxf.layer
        require(
            key not in curves and entity.dxftype() == "LWPOLYLINE" and entity.closed,
            "Duplicate or open contour",
        )
        raw = np.array(entity.get_points(format="xy"))
        expected = np.array(guides[key])
        require(raw.shape == expected.shape and np.allclose(raw, expected, atol=1.0e-7, rtol=0), key)
        poly = Polygon(raw)
        require(
            poly.is_valid and poly.area > 0 and poly.convex_hull.area - poly.area < 0.0001,
            "Non-convex projection",
        )
        curves[key] = poly
    require(curves.keys() == guides.keys(), "Missing DXF layers")
    return curves


def owner(key, motion):
    key = key.split("/")[0]
    while key and motion["channels"][key].get("parent"):
        key = motion["channels"][key]["parent"]
    return key


def pose(cloud, key, angle, motion):
    # Default child setting, followed by its parent's motion.
    chan = key.split("/")[0]
    parent = motion["channels"][chan].get("parent")
    frame = motion["tracks"][key][0 if parent else angle]
    points = Rotation.from_quat(frame["q"]).apply(cloud) + frame["mm"]
    return pose(points, parent, angle, motion) if parent else points


def evaluate(study, key, motion, part_list, packed, folder, sampling):
    plan = "door" in key
    dims = [0, 1] if plan else [0, 2]
    require(study["plane"] == ("XY" if plan else "XZ") and study["file"] == key + ".dxf", "Projection")
    require(
        sorted(study["components"]) == sorted(part_list) and sorted(study["tracks"]) == sorted(packed),
        "Opening coverage " + key,
    )
    limit = int(motion["channels"][key]["max"])
    require(limit == study["limit_deg"], "Mismatched angle limit")
    table = np.array(study["samples"])
    require(
        table.shape == (round(limit / sampling) + 1, 7)
        and np.all(np.isfinite(table))
        and np.allclose(table[:, 0], np.arange(len(table)) * sampling, rtol=0, atol=1e-10)
        and np.all(table[:, 1:4] < table[:, 4:7]),
        "Invalid trajectory",
    )
    angles = {row["degrees"]: row["layer"] for row in study["guides"]}
    require(set(angles) == set(range(0, limit, 10)) | {limit}, "Guide angles")
    curves = load_curves(
        folder / study["file"],
        {r["layer"]: r["outline"] for r in study["guides"]} | {"SAMPLED_HULL": study["envelope"]},
    )
    values = {"highest": (6, 1), "foremost": (1, -1), "rearward": (4, 1)}
    if plan:
        values["outboard"] = (2, -1) if key.endswith("-l") else (5, 1)
    for peak, (column, direction) in values.items():
        assignment = study[peak]
        row = round(assignment["degrees"] / sampling)
        extremum = table[(table[:, column] * direction).argmax(), column]
        expected = -extremum if peak == "outboard" and direction == -1 else extremum
        require(
            abs(extremum - table[row, column]) < 1.0e-6 and abs(assignment["mm"] - expected) < 1.0e-6, peak
        )
        require(abs(assignment["point_mm"][(column - 1) % 3] - extremum) < 1.0e-6, "Witness extremum")
    supports = {}
    for name, items in packed.items():
        pts = np.concatenate(items)
        supports[name] = pts[ConvexHull(pts).vertices]
        for peak in values:
            event = study[peak]
            if event["track"] == name:
                require(
                    np.min(np.linalg.norm(pts - event["source_mm"], axis=1)) < 0.001, "Missing peak vertex"
                )
    box_err = curve_err = 0.0
    for a in range(limit + 1):
        all_points = np.vstack([pose(v, t, a, motion) for t, v in supports.items()])
        box = np.concatenate([all_points.min(0), all_points.max(0)])
        box_err = max(box_err, float(np.max(abs(box - table[round(a / sampling), 1:]))))
        projected = all_points[:, dims]
        ring = Polygon(projected[ConvexHull(projected).vertices])
        require(curves["SAMPLED_HULL"].buffer(0.001).covers(ring), "Guide outside sampled hull")
        if a in angles:
            curve_err = max(curve_err, ring.hausdorff_distance(curves[angles[a]]))
    require(box_err < 0.001 and curve_err < 0.001, (key, box_err, curve_err))
    return {
        "parts": len(part_list),
        "max_extent_error_mm": box_err,
        "max_guide_error_mm": curve_err,
        "integer_positions": limit + 1,
        "layers": len(curves),
        "sha256": sha256(folder / study["file"]),
    }


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("bundle", type=Path)
    parser.add_argument("--drawings", type=Path)
    args = parser.parse_args()
    root = args.bundle
    folder = args.drawings or root / "references" / "openings"
    report = read(folder / "index.json")
    motion = read(root / "reports" / "motion.json")
    checks = report["openings"]
    require(
        report["units"] == "mm" and report["fit_verified"] is False and report["sample_interval_deg"] == 0.1,
        "Units, coverage and status",
    )
    require(
        set(checks) == {"hood", "liftback", "front-door-l", "front-door-r", "rear-door-l", "rear-door-r"},
        "Six openings",
    )
    ids = defaultdict(list)
    clouds = defaultdict(lambda: defaultdict(list))
    for p in glb(root / "vehicle.glb"):
        if not p.track:
            continue
        key = owner(p.track, motion)
        if key in checks:
            ids[key].append(p.id)
            clouds[key][p.track].append(p.vertices)
    output = {
        "vehicle": sha256(root / "vehicle.glb"),
        "motion": sha256(root / "reports" / "motion.json"),
        "projections": sha256(folder / "index.json"),
        "fit_verified": False,
        "openings": {},
    }
    for key, entry in checks.items():
        result = evaluate(entry, key, motion, ids[key], clouds[key], folder, report["sample_interval_deg"])
        output["openings"][key] = result
        print(
            key,
            result["integer_positions"],
            result["parts"],
            result["max_extent_error_mm"],
            result["max_guide_error_mm"],
        )
    # A single end pose cannot stand in for a complete sweep.
    gate = checks["liftback"]
    require(
        gate["rearward"]["degrees"] < gate["limit_deg"]
        and gate["rearward"]["mm"] > gate["samples"][-1][4] + 15.0,
        "Liftback peak must occur before full opening",
    )
    target = root / "reports" / "tests" / "reach-check.json"
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(output, indent=2) + "\n")


if __name__ == "__main__":
    main()
