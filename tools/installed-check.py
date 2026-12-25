"""Independent DXF-to-installed-part checks, in mm.

Project the binary STL triangles in the cutting slab. The forward test
uses actual 3D point-to-triangle distance, including coplanar boundaries.
In reverse, each unambiguous STL crossing must land on the right DXF
layer. Edge tangencies within float rounding are stated separately.
"""

import json
import runpy
import sys
import zlib
from pathlib import Path
import numpy as np
import shapely as shp
from trimesh.triangles import closest_point

read_dxf = runpy.run_path(str(Path(__file__).with_name("section-check.py")))["contours"]
stations = {
    "X": (250, 500, 860, 875, 1160, 1600, 1810, 2000, 2450, 2800, 2860, 3200, 3595, 4100, 4400),
    "Y": (0, 425, 700),
    "Z": (300, 500, 725, 740, 930, 1150, 1350),
}
# Up to half a float32 step in each coordinate, over |xyz| < 8192.
SLAB = 0.00026
DISTANCE = 0.0005
STL = np.dtype([("normal", "<3f"), ("vertices", "<f4", (3, 3)), ("attribute", "<u2")])


def triangles(root, item):
    raw = (root / item["stl"]).read_bytes()
    n = int.from_bytes(raw[80:84], "little")
    if n != item["geometry"]["triangles"] or len(raw) != 84 + n * 50 or zlib.crc32(raw) != item["stl_crc32"]:
        raise ValueError(item["component_id"] + " inconsistent STL")
    return np.frombuffer(raw, dtype=STL, offset=84)["vertices"]


def check_layer(label, raw, k, station, rings):
    # Preserve in-plane order YZ, XZ, XY, with the depth added last.
    indices = [j for j in range(3) if j != k] + [k]
    v = raw[..., k].astype(float)
    near = (v.min(axis=1) <= station + SLAB) & (v.max(axis=1) >= station - SLAB)
    tri = raw[near][:, :, indices].astype(float)
    tri[:, :, 2] -= station
    result = {"loops": len(rings), "faces_in_slab": len(tri)}
    if not len(tri):
        if rings:
            raise ValueError(f"{label} cuts empty space")
        return None
    # Each strictly straddling edge crosses in the same place on both
    # incident triangles. Take one directed edge to count the hit once.
    a = tri.reshape(-1, 3)
    b = np.roll(tri, -1, axis=1).reshape(-1, 3)
    chosen = (a[:, 2] < -SLAB) & (b[:, 2] > SLAB)
    hits = int(chosen.sum())
    if not rings:
        if hits:
            raise ValueError(f"{label} missing layer, {hits} crossings")
        return None
    source = shp.multilinestrings([shp.LineString(r.coords) for r in rings])
    result["clear_crossings"] = hits
    if hits:
        a = a[chosen]
        direction = b[chosen] - a
        slope = direction[:, :2] / direction[:, 2:]
        xy = a[:, :2] - slope * a[:, 2:]
        # A depth rounding error grows by the edge's horizontal slope.
        allowed = DISTANCE + SLAB * np.linalg.norm(slope, axis=1)
        miss = shp.distance(shp.points(xy), source)
        result["max_crossing_error_mm"] = float(miss.max())
        if not np.isfinite(miss).all() or np.any(miss > allowed):
            i = (miss - allowed).argmax()
            raise ValueError(f"{label} crossing {xy[i]} missed by {miss[i]} > {allowed[i]} mm")
    # Check every DXF vertex and the midpoint of every chord, and add
    # intermediate samples so the maximum interval is 1 mm.
    samples = []
    for ring in rings:
        q = shp.get_coordinates(shp.segmentize(ring, max_segment_length=2.0))
        samples.extend((q[:-1], (q[:-1] + q[1:]) / 2))
    points = np.vstack(samples)
    tree = shp.STRtree(
        shp.box(
            tri[:, :, 0].min(1) - DISTANCE,
            tri[:, :, 1].min(1) - DISTANCE,
            tri[:, :, 0].max(1) + DISTANCE,
            tri[:, :, 1].max(1) + DISTANCE,
        )
    )
    idx, face = tree.query(shp.points(points))
    three = np.c_[points, np.zeros(len(points))]
    nearest = np.full(len(points), np.inf)
    for start in range(0, len(idx), 40000):
        j = idx[start : start + 40000]
        hit = closest_point(tri[face[start : start + 40000]], three[j])
        np.minimum.at(nearest, j, np.linalg.norm(hit - three[j], axis=1))
    if not np.isfinite(nearest).all() or nearest.max() > DISTANCE:
        i = nearest.argmax()
        raise ValueError(f"{label} sampled DXF point {points[i]} off surface by {nearest[i]} mm")
    result["samples"] = len(nearest)
    result["max_3d_mm"] = float(nearest.max())
    return result


def inspect(root, folder):
    catalogue = json.loads((root / "reports/parts.json").read_text())
    items = {row["component_id"]: row for row in catalogue["components"]}
    if len(items) != catalogue["component_count"]:
        raise ValueError("Duplicate or missing part IDs")
    expected = {letter + str(at) for letter, positions in stations.items() for at in positions}
    if {p.stem for p in folder.glob("*.dxf")} != expected:
        raise ValueError("Unexpected section set")
    report = {
        "units": "mm",
        "fit_verified": False,
        "max_3d_allowed_mm": DISTANCE,
        "stl_half_step_bound_mm": SLAB,
        "max_sample_pitch_mm": 1.0,
        "scope": "DXF samples against STL surfaces and unambiguous edge crossings in reverse. Coincident or tangent edges excluded from reverse check. Digital consistency only.",
        "stations": {},
    }
    total = loops = hits = count = 0
    worst = 0.0
    for name in sorted(expected):
        k = "XYZ".index(name[0])
        station = float(name[1:])
        rings = read_dxf(folder / (name + ".dxf"))
        if not rings or not rings.keys() <= items.keys():
            raise ValueError(f"Unexpected layer on {name}")
        layers = {}
        for label, item in items.items():
            geom = item["geometry"]
            if geom["min_mm"][k] > station + SLAB or geom["max_mm"][k] < station - SLAB:
                if label in rings:
                    raise ValueError(f"{name}/{label} lies outside the part bounds")
                continue
            data = check_layer(name + "/" + label, triangles(root, item), k, station, rings.get(label, []))
            if data:
                layers[label] = data
                worst = max(worst, data["max_3d_mm"])
                total += data["samples"]
                hits += data["clear_crossings"]
                count += 1
                loops += data["loops"]
        if layers.keys() != rings.keys():
            raise ValueError("Layer coverage changed on " + name)
        report["stations"][name] = layers
        print(name, len(layers), "layers, cumulative maximum", round(worst, 8), "mm", flush=True)
    report.update(samples=total, loops=loops, clear_crossings=hits, layers=count, max_sampled_3d_mm=worst)
    return report


if __name__ == "__main__":
    root = Path(sys.argv[1])
    result = inspect(root, root / "sections" / "assembly")
    (root / "reports" / "installed-check.json").write_text(json.dumps(result, indent=2) + "\n")
    print(
        result["samples"], "samples,", result["clear_crossings"], "clear crossings,", result["loops"], "loops"
    )
