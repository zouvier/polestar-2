"""Verify the delivered flat-backed contact samples independently of the generator.

Intersect the projected triangles in 2-D. The gap between two planar faces
is affine, so vertices of their overlap suffice for the maximum difference.
This checks the digital surfaces only. It cannot resolve scan errors or warp.
"""

import argparse
import json
import subprocess
import tempfile
from pathlib import Path

import numpy as np
import shapely as sh
import trimesh as tr
from p2_geometry import require, sha256
from validate import validate_print, open_3mf


def read(path):
    return json.loads(path.read_bytes())


def faces(tri):
    normal = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    require(np.all(abs(normal[:, 2]) > 1.0e-12), "Projection singular")
    return sh.polygons(tri[:, :, :2]), np.column_stack(
        (-normal[:, :2], (normal * tri[:, 0]).sum(1))
    ) / normal[:, 2, None]


def compare(one, two, box):
    a, ca = one
    b, cb = two
    left, right = sh.STRtree(b).query(a, predicate="intersects")
    pieces = sh.intersection(a[left], b[right])
    points, part = sh.get_coordinates(pieces, return_index=True)
    require(len(points) > 0, "No projected contact")
    covered = sh.area(pieces).sum()
    require(abs(covered - box.area) < 0.002, ("Incomplete or layered contact", covered, box.area))
    coeff = ca[left[part]] - cb[right[part]]
    delta = (points * coeff[:, :2]).sum(1) + coeff[:, 2]
    worst = np.argmax(abs(delta))
    require(
        np.isfinite(delta).all() and abs(delta[worst]) < 0.001,
        ("Contact mismatch", delta[worst], points[worst]),
    )
    return dict(
        intersections=len(pieces),
        points=len(points),
        coverage_mm2=covered,
        min_mm=delta.min(),
        max_mm=delta.max(),
        max_absolute_mm=abs(delta[worst]),
        uv_mm=points[worst].tolist(),
    )


def test(root, folder, records, scan=None):
    group = scan or root / "coupons" / folder
    j = read(group / "coupon.json")
    require(j["source"]["kind"] == ("scan" if scan else "part"), "Source kind")
    panel = (
        ("panels-front-door-r" if folder == "door-right" else "panels-hood")
        if scan
        else j["source"]["sheet"]["component_id"]
    )
    view = "right" if folder == "door-right" else "top"
    require(j["view"] == view and j["scale"] == 1 and not j["fit_verified"] and j["units"] == "mm", "Scope")
    require(panel == ("panels-front-door-r" if view == "right" else "panels-hood"), "Source panel")
    path = root / records[panel]["stl"]
    selection = tr.load_mesh(path, process=False)
    r = j["region"]
    u, v, d = (0, 2, 1) if view == "right" else (0, 1, 2)
    lo, hi = np.array([r["minimum_mm"], r["maximum_mm"]])[:, [u, v, d]]
    size = hi - lo
    box = sh.box(*lo[:2], *hi[:2])
    require(size[0] == size[1] == 180 and j["min_backing_mm"] == 3.2, "Reference crop")
    tri = selection.triangles[:, :, [u, v, d]]
    subset = (
        np.all(tri.min(1) <= hi, axis=1)
        & np.all(tri.max(1) >= lo, axis=1)
        & (selection.face_normals[:, d] > 0.001)
    )
    source = faces(tri[subset])
    identity = {"coupon.json": sha256(group / "coupon.json"), records[panel]["stl"]: sha256(path)}
    result = {"inputs": identity, "component": panel}
    maps = {}
    for hand, sign in (("positive", 1), ("negative", -1)):
        spec = j[hand]
        matrix = spec["bed_to_vehicle"]
        axes = np.asarray([matrix[k] for k in "xyz"])
        origin = np.asarray(matrix["origin_mm"])
        require(
            np.array_equal(axes @ axes.T, np.eye(3)) and np.linalg.det(axes) == 1 and axes[2, d] == sign,
            "Bed axes",
        )
        require(spec["index_pips"] == (1 if sign == 1 else 2), "Identification marks")
        expected = spec["spans_mm"]
        item = {}
        for ext in ("3mf", "stl"):
            f = group / (hand + "." + ext)
            identity[f.name] = sha256(f)
            item[ext] = validate_print(f, expected, spec)
            require(abs(item[ext]["volume_mm3"] - spec["volume_mm3"]) < 0.12, "Volume")
        mesh = open_3mf(group / (hand + ".3mf"))
        require(abs(mesh.bounds[0]).max() < 1e-6, "Print face registration")
        local = tr.load_mesh(group / (hand + ".stl"), process=False)
        f = group / (hand + "-in-place-mm.stl")
        identity[f.name] = sha256(f)
        installed = tr.load_mesh(f, process=False)
        require(np.array_equal(mesh.triangles, local.triangles), "3MF and STL surface disagreement")
        require(
            abs(local.triangles @ axes + origin - installed.triangles).max() < 0.0003,
            "Installed mapping lost",
        )
        top = mesh.triangles[mesh.face_normals[:, 2] > 0.001]
        require(top[:, :, 2].min() >= j["min_backing_mm"] - 1e-5, "Underside pip crossed surface")
        bed = (top @ axes + origin)[:, :, [u, v, d]]
        maps[hand] = faces(bed)
        cover = sh.union_all(maps[hand][0])
        require(cover.is_valid and sh.symmetric_difference(cover, box).area < 0.001, "Crop extent")
        item["contact"] = compare(maps[hand], source, box)
        item["mated_height_mm"] = j["mated_height_mm"]
        result[hand] = item
    result["dry_pair"] = compare(maps["negative"], maps["positive"], box)
    print(panel, result["dry_pair"], flush=True)
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--app", type=Path, help="Reimport both reference panel STLs as registered scans")
    args = parser.parse_args()
    parts = {p["component_id"]: p for p in read(args.root / "reports/parts.json")["components"]}
    result = {folder: test(args.root, folder, parts) for folder in ["door-right", "hood-right"]}
    if args.app:
        with tempfile.TemporaryDirectory() as tmp:
            for folder, checks in result.items():
                data = read(args.root / "coupons" / folder / "coupon.json")
                out = Path(tmp) / folder
                source = args.root / parts[checks["component"]]["stl"]
                subprocess.run(
                    [
                        args.app,
                        "coupon",
                        "--scan",
                        source,
                        "--view",
                        data["view"],
                        "--region",
                        Path("config/regions") / (folder + ".json"),
                        "--out",
                        out,
                    ],
                    check=True,
                )
                scan = test(args.root, folder, parts, out)
                reopened = read(out / "coupon.json")
                require(
                    abs(data["mated_height_mm"] - reopened["mated_height_mm"]) < 1e-4,
                    "Different mated height",
                )
                checks["digital_scan_reimport"] = {
                    "dry_pair": scan["dry_pair"],
                    "contact": {k: scan[k]["contact"] for k in ("positive", "negative")},
                }
    (args.root / "reports/coupon-check.json").write_text(
        json.dumps(dict(fit_verified=False, checks=result), indent=2, allow_nan=False) + "\n"
    )
