"""Independent checks for both registered phone gauges, paths and 1:1 CAD sections.

These two blocks are convex. The convex hull of either endpoint pair
therefore bounds exactly one straight move, up to STL rounding. This
independent construction is inappropriate for a general slotted part.
"""

import argparse
import json
from pathlib import Path
import zlib

from p2_sections import sections
import manifold3d as man
import numpy as np
from scipy.spatial import cKDTree
import trimesh as tr
from p2_geometry import require, solid, sha256
from validate import open_3mf


def read(p):
    return json.loads(p.read_bytes())


def check(root):
    directory = root / "references" / "phone"
    rows = read(root / "reports" / "parts.json")["components"]
    models = {}

    def component(r):
        key = r["component_id"]
        if key not in models:
            file = root / r["stl"]
            require(zlib.crc32(file.read_bytes()) == r["stl_crc32"], "Installed STL changed")
            m = tr.load_mesh(file)
            models[key] = solid(m.vertices, m.faces)
        return models[key]

    report = {
        "units": "mm",
        "fit_verified": False,
        "scope": "Two model gauges only. No vehicle survey or coil model.",
        "parts": len(rows),
        "inputs_sha256": {},
        "moves": [],
    }
    for large in [False, True]:
        folder = directory / "large" if large else directory
        spec = read(folder / "path.json")
        expected = [163.0, 82.0, 9.6] if large else [148.0, 72.0, 9.6]
        require(spec["fit_verified"] is False and spec["complete_in_model"] == (not large), "Trial outcome")
        require(spec["size_mm"] == expected and spec["units"] == "mm", "Gauge size")
        block = open_3mf(folder / "block.3mf")
        require(
            block.is_volume
            and block.body_count == 1
            and np.allclose(block.extents, expected, rtol=0, atol=0.0001),
            "Scale error",
        )
        for f in ["block.3mf", "path.json", "approach.stl", "landed.stl", "installed.stl"]:
            file = folder / f
            report["inputs_sha256"][str(file.relative_to(root))] = sha256(file)
        path = np.array(spec["path_mm"])
        axes = np.array([spec[k] for k in ("forward", "left", "normal")])
        require(np.allclose(np.cross(*axes[:2]), axes[2]) and np.all(np.diff(path[:, 2]) < 0), "Placement")
        require(
            len(spec["moves"]) == 2 and np.isclose(np.linalg.norm(path[2] - path[1]), 16.0), "Unexpected path"
        )
        for k, filename in enumerate(["approach.stl", "landed.stl", "installed.stl"]):
            pts = tr.load_mesh(folder / filename).vertices
            original = block.vertices @ axes + path[k]
            residual = max(cKDTree(a).query(b)[0].max() for a, b in [(original, pts), (pts, original)])
            require(residual < 0.0002, "Registered STL drift")
        for j, leg in enumerate(spec["moves"]):
            r = read(folder / leg["report"])
            pair = leg["critical_pair"]
            require(
                r["continuous_sweep"] and r["fit_verified"] is False and r["critical_pair"] == pair,
                "Wrong report",
            )
            require(r["component_count"] == r["broad_phase_pairs"] == len(rows), "Incomplete broad phase")
            require(leg["checked_components"] == len(rows) and leg["reached"], "Unreachable test")
            delta = path[j + 1] - path[j]
            require(np.allclose(delta, r["travel_mm"], atol=1e-8, rtol=0), "Drift in translation")
            m = tr.load_mesh(folder / leg["stl"])
            origin = solid(m.vertices, m.faces)
            envelope = man.Manifold.batch_hull([origin, origin.translate(delta)])
            a, b = np.array(envelope.bounding_box()).reshape((2, 3))
            contact = {}
            gaps = {}
            for item in rows:
                bounds = item["geometry"]
                if np.any(np.array(bounds["max_mm"]) < a - 2.01) or np.any(
                    np.array(bounds["min_mm"]) > b + 2.01
                ):
                    continue
                obj = component(item)
                common = envelope ^ obj
                require(common.status() == man.Error.NoError, "Intersection error")
                key = item["component_id"]
                if not common.is_empty() and common.volume() > 1.0e-7:
                    contact[key] = common.volume()
                gaps[key] = envelope.min_gap(obj, 3.0)
            hit = large and j == 1
            require(
                set(contact) == ({"centre-console-charging-mat"} if hit else set()), "Blocked path changed"
            )
            require(bool(r["encountered_components"]) == hit, "Disagreement on contact")
            require(pair["component_id"] in gaps, "Missing nearest surface")
            gap = gaps[pair["component_id"]]
            require(
                abs(gap - min(gaps.values())) < 0.0003
                and abs(gap - pair["minimum_material_gap_mm"]) < 0.0003,
                "Gap changed",
            )
            for row in r["by_component"]:
                require(
                    abs(gaps[row["component_id"]] - row["minimum_material_gap_mm"]) < 0.0003,
                    "Other gap changed",
                )
            if hit:
                require(
                    0 < pair["fraction"] < 1 and 2.0 < pair["distance_along_path_mm"] < 2.1,
                    "First-contact position",
                )
                require(
                    spec["first_stop"] == dict(move=j, fraction=pair["fraction"]),
                    "Viewer stops at wrong place",
                )
                mat = models[pair["component_id"]]
                t = pair["fraction"]
                for side in [-1, 1]:
                    stop = origin.translate(delta * (t + side * 0.002))
                    vol = (stop ^ mat).volume()
                    require(vol < 1.0e-8 if side < 0 else vol > 1.0e-8, "Could not bracket contact")
            else:
                require(gap > 0 and pair["state"] == "separate", "Unexpected contact")
            report["moves"].append(
                dict(
                    block_mm=expected,
                    stl=leg["stl"],
                    tested=len(gaps),
                    minimum_gap_mm=gap,
                    encounters_mm3=contact,
                    closest=pair["component_id"],
                    dxf=sections(folder, leg["section"], pair),
                )
            )
    return report


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("root", type=Path)
    args = ap.parse_args()
    result = check(args.root)
    (args.root / "reports/travel-check.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print(
        result["parts"],
        "components. Independent rounded-block clearances (mm)",
        [round(s["minimum_gap_mm"], 5) for s in result["moves"]],
    )
