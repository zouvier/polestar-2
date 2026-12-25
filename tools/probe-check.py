"""Independent, synthetic, axis-aligned probes against the exported assembly.

Reconstruct contact depths by projecting individual GLB triangles into the
plane perpendicular to each ray. The reference offsets are test inputs,
never measurements of a physical vehicle.
"""

import argparse
import csv
import json
from pathlib import Path
import subprocess
import tempfile

import numpy as np

from p2_geometry import glb, require, sha256

# direction, component, observation coordinates in the two remaining axes,
# deliberately applied signed offset in mm
CASES = (
    ("left", "panels-front-door-l", 1810.0, 725.0, 0.75),
    ("right", "panels-rear-door-r", 2860.0, 725.0, -0.21),
    ("top", "panels-hood", 860.0, 475.0, 0.46),
    ("bottom", "panels-hood", 860.0, 475.0, -0.72),
    ("front", "panels-front-bumper-cover", 330.0, 533.0, 0.65),
    # A single vertical line crosses two independent outer parts.
    ("rear", "cladding-lower-rear-valance", 220.0, 625.0, -0.54),
    ("rear", "panels-rear-bumper-cover", 220.0, 650.0, 0.38),
    ("rear", "panels-rear-bumper-cover", 400.0, 625.0, -0.54),
    ("left", "panels-front-door-l", 2266.0, 932.0, -0.18),
)
NORMALS = {
    "left": (1, -1),
    "right": (1, 1),
    "front": (0, -1),
    "rear": (0, 1),
    "top": (2, 1),
    "bottom": (2, -1),
}


def hit(part, view, p, q):
    axis, sign = NORMALS[view]
    a, b = [k for k in range(3) if k != axis]
    tri = part.vertices[part.faces]
    x, y = tri[:, :, a], tri[:, :, b]
    region = (x.min(1) <= p) & (p <= x.max(1)) & (y.min(1) <= q) & (q <= y.max(1))
    s, t, r = np.swapaxes(tri[region], 0, 1)
    e, f = t - s, r - s
    det = e[:, a] * f[:, b] - e[:, b] * f[:, a]
    ok = np.abs(det) > 1.0e-10
    e, f, s, det = e[ok], f[ok], s[ok], det[ok]
    u = ((p - s[:, a]) * f[:, b] - (q - s[:, b]) * f[:, a]) / det
    v = ((q - s[:, b]) * e[:, a] - (p - s[:, a]) * e[:, b]) / det
    inside = (u >= -1.0e-8) & (v >= -1.0e-8) & (u + v <= 1.00000001)
    depths = (s[:, axis] + e[:, axis] * u + f[:, axis] * v)[inside]
    require(len(depths), f"Missing {part.id} at {p}, {q}")
    xyz = np.zeros(3)
    xyz[[a, b, axis]] = p, q, sign * (sign * depths).max()
    return xyz


def run(args):
    glb_path = args.root / "vehicle.glb"
    targets = {c[1] for c in CASES}
    shapes = {o.id: o for o in glb(glb_path) if o.id in targets}
    require(shapes.keys() == targets, "Missing probe target")
    out = args.out or args.root / "reports/tests/synthetic-probes"
    out.mkdir(parents=True, exist_ok=True)
    points = out / "synthetic.csv"
    rows = []
    with points.open("w", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(["id", "view", "x_mm", "y_mm", "z_mm", "component_id"])
        for i, (view, component, p, q, delta) in enumerate(CASES, 1):
            xyz = hit(shapes[component], view, p, q)
            axis, sign = NORMALS[view]
            obs = xyz.copy()
            obs[axis] += sign * delta
            key = f"synthetic-{i}"
            writer.writerow([key, view, *[f"{v:.9f}" for v in obs], component])
            rows.append(
                dict(
                    id=key,
                    component_id=component,
                    view=view,
                    glb_hit_mm=xyz.tolist(),
                    synthetic_offset_mm=delta,
                )
            )

    def compare(data, output, expected):
        if not args.app:
            return
        with tempfile.TemporaryDirectory(dir=out) as scratch:
            path = Path(scratch) / output.name
            command = [
                str(args.app.resolve()),
                "compare",
                "--assembly",
                "all",
                "--bundle",
                str(args.root),
                "--points",
                str(data),
                "--out",
                str(path),
            ]
            completed = subprocess.run(command, capture_output=True, text=True)
            require(completed.returncode == expected, completed.stderr or completed.stdout)
            path.replace(output)

    result = out / "comparison.json"
    compare(points, result, 0)
    # A probe aimed at a real gap in the selected skin must not silently
    # fall through to the separate lower valance.
    miss = out / "mislabelled.csv"
    target = out / "expected-miss.json"
    miss.write_text(
        "id,view,x_mm,y_mm,z_mm,component_id\nmislabel,rear,4600,220,625,panels-rear-bumper-cover\n"
    )
    compare(miss, target, 2)
    negative = json.loads(target.read_text())
    require(
        negative["misses"] == 1 and negative["hits"] == 0 and negative["samples"][0]["status"] == "miss",
        "Labelled probe fell through to a neighbouring component",
    )
    answer = json.loads(result.read_text())
    require(
        answer["hits"] == len(rows) and answer["misses"] == 0 and not answer["fit_verified"],
        "Probe reporting error",
    )
    for row, sample in zip(rows, answer["samples"], strict=True):
        require(all(sample[k] == row[k] for k in ("id", "component_id", "view")), "ID or view mismatch")
        err = sample["delta_mm"] - row["synthetic_offset_mm"]
        require(abs(err) < 0.001, f"Unexpected synthetic offset error {row['id']} {err}")
        row["offset_error_mm"] = err
    require(
        any(
            "pull" in other["component_id"]
            for other in answer["samples"][-1]["in_front_or_coincident_in_selection"]
        ),
        "Expected the handle to obstruct the last synthetic probe",
    )
    report = dict(
        source="Synthetic readings derived from the GLB. No physical samples.",
        fit_verified=False,
        glb_sha256=sha256(glb_path),
        csv_sha256=sha256(points),
        result_sha256=sha256(result),
        miss_sha256=sha256(target),
        checks=rows,
        passed=True,
    )
    (out / "verification.json").write_text(json.dumps(report, indent=2, allow_nan=False) + "\n")
    print(
        len(rows), "synthetic probes. Maximum difference in mm", max(abs(r["offset_error_mm"]) for r in rows)
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--app", type=Path, help="Run compare. Omit to verify a saved report.")
    parser.add_argument("--out", type=Path)
    run(parser.parse_args())
