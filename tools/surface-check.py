"""Independently read the browser's mm DXFs and intersect the delivered STL."""

import argparse
import json
import math
from pathlib import Path

import ezdxf
import numpy as np
from p2_geometry import require, sha256


def section(file, axis, station):
    # Vectorized plane intersection from raw binary STL. A triangle wholly
    # on one side contributes nothing. Deduplicate coincident section edges.
    data = np.fromfile(file, dtype=[("facets", "<f4", (4, 3)), ("tag", "<u2")], offset=84)
    tri = data["facets"][:, 1:].astype(float)
    inside = tri[..., axis] > station
    cross = inside.any(1) & ~inside.all(1)
    tri = tri[cross]
    a, b = tri, np.roll(tri, 1, axis=1)
    meet = (a[..., axis] > station) != (b[..., axis] > station)
    a, b = a[meet], b[meet]
    u = ((station - a[:, axis]) / (b[:, axis] - a[:, axis]))[:, None]
    pts = (a * (1 - u) + b * u)[:, [1 - axis, 2]].reshape(-1, 2, 2)
    return pts[np.linalg.norm(pts[:, 0] - pts[:, 1], axis=1) >= 1.0e-9]


def key(line):
    return tuple(sorted(tuple(v) for v in np.round(line, 6)))


def check(path, stl, row):
    doc = ezdxf.readfile(path)
    require(doc.units == 4 and not doc.audit().has_errors, f"Bad units or DXF structure {path}")
    lines, points, deltas = [], {}, []
    for entity in doc.modelspace():
        layer = entity.dxf.layer
        if layer in ("MODEL", "INPUT"):
            require(entity.dxftype() == "POINT" and layer not in points, layer)
            points[layer] = np.array(entity.dxf.location)
        else:
            require(layer in ("DELTA", "PROFILE") and entity.dxftype() == "LINE", layer)
            seg = np.array([entity.dxf.start, entity.dxf.end])
            require(np.all(seg[:, 2] == 0.0), "Non-planar section")
            (lines if layer == "PROFILE" else deltas).append(seg[:, :2])
    require(set(points) == {"MODEL", "INPUT"} and len(deltas) == 1, path)
    require(all(p[2] == 0 for p in points.values()), path)
    pos, obs = points["MODEL"][:2], points["INPUT"][:2]
    require(np.allclose(deltas[0], [pos, obs], atol=1.0e-8, rtol=0.0), "Mismatched endpoint")
    if row:
        k = 0 if row["view"] in ("left", "right") else 1
        station = row["observed_mm"][k]
        for v, field in [(obs, "observed_mm"), (pos, "model_mm")]:
            target = np.array(row[field])[[1 - k, 2]]
            require(np.linalg.norm(target - v) < 1.0e-6, f"Different from C++ {path}")
        offset = abs(row["delta_mm"])
    else:
        # Browser starts on the largest synthetic gap. Previous goes to
        # example 11 in the demo grid of 5 x 3, on the right front door.
        k, station = 0, 1820.0
        offset = round(0.67 * math.sin(0.83 * 10 - 1.2) + 0.11, 3)
        require(abs(pos[1] - 605.0) < 1.0e-6 and abs(obs[0] - pos[0] - offset) < 1.0e-6, path)
    require(abs(np.linalg.norm(pos - obs) - abs(offset)) < 1.0e-6, path)
    expected = section(stl, k, station)
    require(
        {key(s) for s in lines} == {key(s) for s in expected} and len({key(s) for s in lines}) == len(lines),
        f"Lost or repeated triangle intersections {path}",
    )
    a, b = expected.transpose(1, 0, 2)
    v = b - a
    t = np.clip(np.sum(v * (pos - a), axis=1) / np.sum(v * v, axis=1), 0, 1)
    err = np.linalg.norm(a + t[:, None] * v - pos, axis=1).min()
    require(err < 1.0e-6, f"Model marker off profile {path}")
    return dict(
        file=path.name,
        sha256=sha256(path),
        stl=stl.name,
        axis="XY"[k],
        station_mm=station,
        profile_lines=len(lines),
        distance_mm=float(np.linalg.norm(pos - obs)),
        marker_error_mm=float(err),
    )


def main(root):
    reports = root / "reports"
    folder = reports / "tests" / "surface"
    parts = {
        p["component_id"]: root / p["stl"]
        for p in json.loads((reports / "parts.json").read_text())["components"]
    }
    samples = json.loads((reports / "tests/synthetic-probes/comparison.json").read_text())["samples"]
    require(len(samples) == 9 and len({r["view"] for r in samples}) == 6, "Incomplete directions")
    result = [check(folder / (r["id"] + ".dxf"), parts[r["component_id"]], r) for r in samples]
    result.extend(
        check(folder / (device + "-sample.dxf"), parts["panels-front-door-r"], None)
        for device in ["desktop", "phone"]
    )
    require(result[-2]["sha256"] == result[-1]["sha256"], "Desktop and mobile disagree")
    (reports / "surface-dxf.json").write_text(
        json.dumps(dict(fit_verified=False, synthetic=True, records=result), indent=2) + "\n"
    )
    print("Surface DXFs", len(result), "files,", sum(r["profile_lines"] for r in result), "STL line segments")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    main(parser.parse_args().root)
