"""Integration readback. Pass build/p2, the completed project and a fresh folder.
Add --full for a whole-car 3MF and GLB, then run viewer/project-cli-check.mjs.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
from zlib import crc32

import numpy as np
from scipy.spatial.transform import Rotation

from p2_geometry import require
from project_solid_mesh import mm, stl_points
from project_solid_check import objects

POSE = "front-door-l=45,front-window-l=100,front-seat-l=30,thigh-r=33,hood=20,liftback=40"


def read(file):
    return json.loads(file.read_bytes())


def glb(file):
    with file.open("rb") as stream:
        tag, version, size, length, kind = struct.unpack("<4sIII4s", stream.read(20))
        require((tag, version, size, kind) == (b"glTF", 2, file.stat().st_size, b"JSON"), "GLB header")
        return json.loads(stream.read(length)), hashlib.file_digest(stream, "sha256").digest()


def check_meshes(root, file, rows, expected, pose=None, scale=1.):
    total, peak = 0, 0.
    for kind, fields, data in objects(file):
        if kind != "mesh":
            continue
        key = fields["partnumber"]
        expected.remove(key)
        src = stl_points((root / rows[key]["stl"]).read_bytes()).astype("d").reshape(-1, 3)
        if pose:
            base, moved = pose[key]
            x, y, z, w = moved.get("rotation", [0, 0, 0, 1])
            rotation = Rotation.from_quat([x, -z, y, w])
            src = rotation.apply(src - mm(base)) + mm(moved.get("translation", [0, 0, 0]))
        v, f = data
        total += len(f)
        peak = max(peak, float(np.max(abs(src * scale - v[f].reshape(-1, 3)))))
    require(not expected and peak < 1e-8, "3MF differs from the registered STL triangles")
    print(file.name, total, "triangles, maximum coordinate difference", peak, "mm")


def check(app, root, out, full):
    rows = {r["component_id"]: r for r in read(root / "reports/parts.json")["components"]}
    owners = {k for k, r in rows.items() if r["individual_stl"]}
    require(len(rows) == 5634 and len(owners) == 5396, "Expected installed catalogue")
    out.mkdir(parents=True)
    bundle = ("--bundle", root)

    def run(*cmd, error=None):
        result = subprocess.run([app, *cmd], cwd=out, capture_output=True, text=True)
        if error:
            require(result.returncode == 1 and error in result.stderr, (cmd, result.stderr))
        else:
            require(result.returncode == 0, (cmd, result.stderr))
        return result.stdout

    require("--technical-input" in run("--help"), "Missing internal builder mode")
    for command in ("extract", "section", "pose", "clearance", "gauge", "compare", "reach"):
        run(command, error="--bundle")
    run("generate", "--out", "old", error="generate-set.sh")
    run("wheels", "--check", error="--technical-input")
    run("pose", *bundle, "--open", "backrest-l=1", "--out", "bad.glb", error="Move front-seat-l")
    alias = next(row for row in rows.values() if not row["individual_stl"])
    run("extract", *bundle, "--part", alias["component_id"], "--out", "bad.stl", error=alias["shared_owner"])
    run("extract", *bundle, "--assembly", "front-door-l", "--out", "bad.stl", error="multiple pieces")
    run("extract", *bundle, "--part", "panels-hood", "--wheel", "factory20", error="without overrides")
    require(not any(out.iterdir()), "Unexpected output on failure")

    hood = ("--part", "panels-hood")
    run("extract", *bundle, *hood, "--out", "hood.stl")
    require((out / "hood.stl").read_bytes() == (root / rows["panels-hood"]["stl"]).read_bytes(), "Changed STL")
    run("extract", *bundle, *hood, "--out", "hood.stl", error="new output")
    run("extract", *bundle, *hood, "--out", "hood-24.stl", "--scale", "24")
    full_size = stl_points((out / "hood.stl").read_bytes()).reshape(-1, 3)
    scaled = stl_points((out / "hood-24.stl").read_bytes()).reshape(-1, 3)
    require(np.max(abs(np.sort(full_size.astype("d") / 24, axis=0) -
                       np.sort(scaled, axis=0))) < .000003, "Scaled STL")
    test_name = "scaled $(touch unintended).3mf"
    run("extract", *bundle, *hood, "--out", test_name, "--scale", "24")
    require(not (out / "unintended").exists(), "Shell expansion")
    check_meshes(root, out / test_name, rows, {"panels-hood"}, scale=1 / 24)
    run("extract", *bundle, "--assembly", "front-door-l", "--out", "door.glb")
    door = {k for k in owners if rows[k]["assembly_id"] == "front-door-l"}
    actual = glb(out / "door.glb")[0]
    require(door == {n["extras"]["component_id"] for n in actual["nodes"] if "mesh" in n}, "Door GLB")
    run("extract", *bundle, "--assembly", "front-door-l", "--out", "door.3mf")
    check_meshes(root, out / "door.3mf", rows, door)
    run("section", *bundle, *hood, "--axis", "x", "--at", "860", "--out", "section.dxf")
    require(b"panels-hood" in (out / "section.dxf").read_bytes(), "Hood layer missing")
    (out / "test.csv").write_text("id,view,x_mm,y_mm,z_mm\nprobe,top,860,400,900\n")
    run("compare", *bundle, *hood, "--points", "test.csv", "--out", "probe.json")
    report = read(out / "probe.json")
    require(report["hits"] == 1 and report["components"]["panels-hood"]["stl_crc32"] ==
            rows["panels-hood"]["stl_crc32"], "Probe did not use the installed hood")
    run("reach", *bundle, "--out", "openings")
    for path in (root / "references/openings").glob("*"):
        require((out / "openings" / path.name).read_bytes() == path.read_bytes(), path.name)

    reduced = out / "reduced"
    (reduced / "reports").mkdir(parents=True)
    for name in ("motion", "wheels"):
        shutil.copyfile(root / f"reports/{name}.json", reduced / f"reports/{name}.json")
    row = rows["panels-hood"]
    local = reduced / row["stl"]
    local.parent.mkdir(parents=True)
    shutil.copyfile(root / row["stl"], local)
    doc = dict(components=[row], component_count=1, units="mm", wheel="factory20",
               axes="+X rearward, +Y vehicle right, +Z up", origin="Front plane, car center plane, nominal ground")
    (reduced / "reports/parts.json").write_text(json.dumps(doc))
    cmd = ("section", "--bundle", reduced, *hood, "--axis", "x", "--at", "860", "--out", "reduced.dxf")
    run(*cmd, error="--technical-input")
    run(*cmd, "--technical-input")
    require((out / "section.dxf").read_bytes() == (out / "reduced.dxf").read_bytes(), "Different hood sections")
    with local.open("r+b") as stl:
        stl.write(b"!")
    run(*cmd, "--technical-input", error="STL differs")

    run("clearance", *bundle, "--file", root / "references/door-sweep.stl", "--out", "sweep",
        "--sweep", "front-door-l", "--intervals", "1", "--guard", "0", "--within", "3")
    info = glb(out / "sweep/inspection.glb")[0]["extras"]["p2_inspection"]
    checksum = crc32("".join(f"{k}={r['stl_crc32']}\n" for k, r in rows.items() if k in owners).encode())
    require(info["component_count"] == len(owners) and info["catalogue_crc32"] == checksum, "Inventory CRC")
    require(info["critical"]["component_id"] == "panels-front-door-l" and
            info["guard"]["status"] == "within_margin", "Missed guarded contact")
    for name in ("start", "review", "end"):
        for track in ("front-seat-l", "front-seat-r", "thigh-l", "thigh-r"):
            require(abs(info[name]["transforms"][track]["mm"][0] - 118.8) < 1e-9, "Seat frame " + track)
    run("clearance", *bundle, "--file", root / "references/door-sweep.stl", "--out", "seat",
        "--attach", "front-seats-inner-runner-l", "--sweep", "front-seat-l", "--intervals", "2")
    seats = read(out / "seat/clearance.json")["samples"]
    shifts = [s["candidate_transform"]["mm"][0] for s in seats]
    require(np.allclose(shifts, [-118.8, -10.8, 97.2], atol=1e-9, rtol=0), "Parked seat displacement")
    if full:
        for ext in ("glb", "3mf"):
            run("pose", *bundle, "--open", POSE, "--out", "pose." + ext)
        before, old = glb(root / "vehicle.glb")
        after, new = glb(out / "pose.glb")
        require(old == new and len(after["meshes"]) == len(owners), "Changed GLB payload")
        for key in ("scenes", "meshes", "materials", "textures", "images", "samplers", "accessors",
                    "bufferViews", "extensionsUsed"):
            require(before[key] == after[key], key)
        mapping = read(root / "project-map.json")["parts"]
        frames = {k: (r["translation"], after["nodes"][r["node"]]) for k, r in mapping.items()}
        check_meshes(root, out / "pose.3mf", rows, owners, frames)
    print("Installed project CLI checks passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("app", "bundle", "out"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--full", action="store_true")
    args = parser.parse_args()
    check(args.app.resolve(), args.bundle.resolve(), args.out.resolve(), args.full)
