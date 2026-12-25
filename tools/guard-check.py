"""Recreate a small obstacle straddling the moving door sheet.

An explicit installed example for p2 clearance. Compare the stored rigid
transforms with independent axis rotations. Recompute the intersection
against the actual exported STL at exactly the saved review angle.
"""

import argparse
import json
from pathlib import Path
import struct
import subprocess
import zlib

import numpy as np
from scipy.spatial.transform import Rotation
import trimesh as tr
from p2_geometry import require, sha256, solid
from p2_sections import sections

TRACK = "front-door-l"
PANEL = "panels-front-door-l"
PIVOT = np.array((1424.0, -842.0, 650.0))
AXIS = np.array((62.0, -14.0, 1000.0))
ANGLE = 67.0 * 7 / 16


def turn(angle):
    return Rotation.from_rotvec(-AXIS / np.linalg.norm(AXIS) * np.radians(angle))


def swung(points, angle):
    return PIVOT + turn(angle).apply(points - PIVOT)


def load(file):
    shape = tr.load_mesh(file)
    require(shape.is_volume, file)
    return shape


def read(file):
    return json.loads(file.read_bytes())


def inspect(file):
    data = file.read_bytes()
    magic, version, size, span, tag = struct.unpack_from("<4sIII4s", data)
    require(magic == b"glTF" and version == 2 and size == len(data) and tag == b"JSON", file)
    doc = json.loads(data[20 : 20 + span])
    require(len(doc["meshes"]) == 1 and len(doc["buffers"]) == 1, file)
    idx = doc["meshes"][0]["primitives"][0]["attributes"]["POSITION"]
    a = doc["accessors"][idx]
    buf = doc["bufferViews"][a["bufferView"]]
    points = np.frombuffer(data, "<f4", 3 * a["count"], 28 + span + buf["byteOffset"]).reshape(-1, 3)
    mm = points[:, [0, 2, 1]].astype(float) * [1000, -1000, 1000]
    return doc["extras"]["p2_inspection"], mm


def verify(base, directory, clear, centre, panel, inventory, tracks):
    proof = directory / "inspection.glb"
    g, points = inspect(proof)
    report = read(directory / "clearance.json")
    part = load(base / report["candidate"]["file"])
    require(
        np.max(abs(part.bounds.mean(0) - centre)) < 0.00015 and abs(part.volume - 1.0) < 2e-6, "Bad obstacle"
    )
    require(
        len(np.unique(points, axis=0)) == 8
        and np.max(abs(np.stack([points.min(0), points.max(0)]) - part.bounds)) < 0.0003,
        proof,
    )
    require(g["version"] == 1 and not g["fit_verified"] and g["samples"] == 2 and g["sweep"] == TRACK, proof)
    require(
        g["catalogue_crc32"] == inventory
        and g["wheel"] == report["wheel"]
        and g["component_count"] == report["component_count"],
        "Stale catalogue",
    )
    guard = report["guard"]
    require(g["guard"] == guard and not guard["fit_verified"] and guard["requested_gap_mm"] == 0.0, proof)
    require(
        report["overlap_pairs"] == report["contact_pairs"] == 0 and not report["continuous_sweep"],
        "Uniform samples must miss",
    )
    require(
        report["sample_count"] == len(report["samples"]) == 2
        and report["broad_phase_pairs"] == 2 * g["component_count"],
        "Incomplete sample",
    )
    require(report["critical_pair"]["material_gap_mm"] > 100 and guard["unresolved_intervals"] == 0, guard)
    require(guard["extra_detailed_tests"] > 0 and guard["intervals_examined"] > 0, guard)
    max_error = 0.0
    angles = [0.0, g["review"]["settings"][TRACK] if clear else ANGLE, 67.0]
    for name, a in zip(("start", "review", "end"), angles):
        frame = g[name]
        require(frame["settings"][TRACK] == a and set(frame["transforms"]) == tracks, name)
        require(frame["candidate"] == {"q": [0, 0, 0, 1], "mm": [0, 0, 0]}, name)
        rigid = frame["transforms"][TRACK]
        moved = Rotation.from_quat(rigid["q"]).apply(panel.vertices) + rigid["mm"]
        expected = swung(panel.vertices, a)
        error = np.linalg.norm(moved - expected, axis=1).max()
        max_error = max(max_error, float(error))
        require(error < 1e-7, (name, error))
    result = {
        "example": directory.name,
        "max_transform_error_mm": max_error,
        "sampled_min_mm": report["critical_pair"]["material_gap_mm"],
        "inspection_sha256": sha256(proof),
        "status": guard["status"],
        "guard_tests": guard["extra_detailed_tests"],
    }
    require(g["section"] == report["inspection_section"], "DXF and viewer checks differ")
    result["section"] = sections(directory, g["section"], g["critical"])
    require((result["section"]["overlap_mm2"] > 0.0) == (not clear), "Unexpected section result")
    if clear:
        floor = guard["minimum_gap_lower_bound_mm"]
        require(
            guard["status"] == "above_margin"
            and 0.0 < floor <= result["sampled_min_mm"]
            and g["critical"] == report["critical_pair"],
            guard,
        )
        result["lower_bound_mm"] = floor
    else:
        hit = guard["witness"]
        require(
            guard["status"] == "within_margin"
            and hit["state"] == "overlap"
            and hit["origin"] == "between samples"
            and hit["sample"] is None,
            guard,
        )
        require(
            hit["settings"] == {TRACK: ANGLE}
            and hit["component_id"] == PANEL
            and hit["motion_track"] == TRACK,
            hit,
        )
        for k in ("component_id", "state", "common_volume_mm3", "on_candidate_mm", "on_component_mm"):
            require(g["critical"][k] == hit[k], k)
        require((directory / guard["review"]).stat().st_size > 2000, guard)
        peak = load(directory / guard["overlap"])
        moved = solid(swung(panel.vertices, ANGLE), panel.faces)
        obstacle = solid(part.vertices, part.faces)
        intersection = (moved ^ obstacle).volume()
        require(
            0.5 < intersection <= 1.00001
            and abs(intersection - hit["common_volume_mm3"]) < 1e-5
            and abs(peak.volume - intersection) < 0.00035,
            (peak.volume, intersection, hit["common_volume_mm3"]),
        )
        result.update(
            review_deg=ANGLE, reconstructed_overlap_mm3=intersection, peak_stl_mm3=float(peak.volume)
        )
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--generate", action="store_true")
    parser.add_argument("--app", type=Path, default=Path("build/p2"))
    args = parser.parse_args()
    root = args.root
    if (root / "SHA256SUMS").exists():
        parser.error("Use a staged output")
    base = root / "references"
    index = read(root / "reports/parts.json")["components"]
    inventory = zlib.crc32("".join(f"{p['component_id']}={p['stl_crc32']}\n" for p in index).encode())
    motion = read(root / "reports/motion.json")
    panel_file = root / next(p["stl"] for p in index if p["component_id"] == PANEL)
    panel = load(panel_file)
    hits = panel.ray.intersects_location([[2310, -1100, 785]], [[0, 1, 0]])[0]
    require(
        len(hits) == 2 and 0.6 < np.linalg.norm(hits[1] - hits[0]) < 2.2, "Select a ray through one sheet"
    )
    pos = swung(hits.mean(0), ANGLE)
    result = {
        "fit_verified": False,
        "component": PANEL,
        "panel_sha256": sha256(panel_file),
        "parts": len(index),
        "tracks": len(motion["tracks"]),
        "checks": [],
    }
    for clear, name in enumerate(("door-sweep", "door-clear")):
        directory = base / name
        path = base / (name + ".stl")
        centre = pos + [0, -760.0 * clear, 0]
        if args.generate:
            require(not directory.exists() and not path.exists(), "Use a fresh output")
            base.mkdir(parents=True, exist_ok=True)
            tr.creation.box(extents=np.ones(3)).apply_translation(centre).export(path)
            subprocess.run(
                [
                    args.app.resolve(),
                    "clearance",
                    "--file",
                    path,
                    "--bundle",
                    root,
                    "--out",
                    directory,
                    "--sweep",
                    TRACK,
                    "--guard",
                    "0",
                    "--intervals",
                    "1",
                    "--within",
                    "3",
                ],
                check=True,
                stdout=subprocess.DEVNULL,
            )
        result["checks"].append(
            verify(base, directory, clear, centre, panel, inventory, set(motion["tracks"]))
        )
    out = root / "reports/tests/door-sweep.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result["checks"]))


if __name__ == "__main__":
    main()
