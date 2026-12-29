"""Build the full-size project checks from a parked GLB and its installed panel solids.

Run with the STEP-enabled p2 and tools/requirements-qa.txt. The solid and
project roots may be the same as the output root. Existing products are refused.
"""

import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

import numpy as np
import trimesh

from p2_geometry import require, sha256
from project_profile_gap import door_gap
from project_profile_model import AXES, ORIGIN, Project, facets, keys, read, write
from project_profile_paper import paper

CONFIG = Path(__file__).resolve().parents[1] / "config"
PRODUCTS = ("gauges", "coupons", "surface-examples", "parts/door-gap-proof")
# The previous crease ends crossed the waist returns at Z990.38 and
# Z1022.18. Keep both 180 mm bands and their original X stations.
GAUGES = {
    "door-right": ("panels-front-door-r", "right", 1900, 465, 0.50, 0.06),
    "front-crease": ("panels-front-door-r", "right", 2060, 805, 0.25, 0.08),
    "rear-crease": ("panels-rear-door-r", "right", 2990, 840, 0.25, 0.08),
    "hood-right": ("panels-hood", "top", 860, 400, 0.50, 0.06),
}


def selector(project, folder, run):
    # p2's selection contract expects each row to own a file. Avoid passing
    # shared aliases or resolving any undocumented filenames from the main set.
    reports = folder / "reports"
    reports.mkdir(parents=True)
    rows = list(project.panels())
    for row in rows:
        target = folder / row["stl"]
        target.parent.mkdir(parents=True)
        shutil.copyfile(project.bundle / row["stl"], target)
        require(sha256(target) == project.inputs[row["stl"]], "Panel changed during copy")
    write(reports / "parts.json", dict(units="mm", axes=AXES, origin=ORIGIN, wheel="factory20",
                                      components=rows, component_count=len(rows), fit_verified=False))
    run("motions", "--out", reports / "motion.json")
    run("wheels", "--config", CONFIG / "wheels.json", "--out", reports / "wheels.json")


def step_record(folder, name, data, no_step, solids):
    # With OCCT enabled p2 always writes the small example STEPs. In preview
    # omit the freshly staged file and its CAD record together.
    if no_step:
        (folder / name).unlink(missing_ok=True)
        data.pop("cad", None)
        return
    cad = data.get("cad", {})
    require(cad.get("valid") and cad["solids"] == solids and cad["file"] == name and (folder / name).is_file(),
            "Use a STEP-enabled p2 or select --no-step for preview")


def gauge(project, bundle, root, run, name, no_step):
    component, view, station, start, pitch, stand_off = GAUGES[name]
    folder = root / "gauges" / name
    run("gauge", "--bundle", bundle, "--part", component, "--view", view, "--station", station,
        "--start", start, "--end", start + 180, "--spacing", pitch, "--stand-off", stand_off,
        "--thickness", 4, "--out", folder)
    path = folder / "profile.json"
    data = read(path)
    step_record(folder, "gauge-in-place.step", data, no_step, 1)
    require(data["fit_verified"] is False, "Unexpected fit claim")
    require(data["edge"]["verification"]["min_edge_minus_outermost_mm"] >= stand_off, "Insufficient stand-off")
    write(path, dict(data, inputs_sha256=project.inputs))
    print(f"{name}: X {station}, {start} to {start + 180} mm, {len(data['samples'])} profile vertices")
    return data


def exposed_door(project, spec, installed, path):
    # Group 324 contains the painted pressing and its reverse skin. Only
    # original +Y-facing triangles in the XZ rectangle belong to the survey.
    # Check the stored winding and binary32 coordinates against the solid.
    tri = project.triangles("panels-front-door-r", group=324).astype("<f4")
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    hit = np.all(tri.min(1) <= spec["maximum_mm"], axis=1) & np.all(tri.max(1) >= spec["minimum_mm"], axis=1)
    outer = tri[hit & (n[:, 1] > 0)]
    require(len(outer) and keys(outer) <= keys(facets(installed)), "Door survey is not on installed triangles")
    mesh = trimesh.Trimesh(outer.reshape(-1, 3), np.arange(outer.size // 3).reshape(-1, 3), process=False)
    mesh.export(path)
    return len(outer), int(np.count_nonzero(hit & (n[:, 1] < 0)))


def samples(project, bundle, root, run, name, profile, no_step):
    component, view = GAUGES[name][:2]
    spec = read(CONFIG / "regions" / (name + ".json"))
    # 5 mm spacing on the new hood exceeds the existing 0.1 mm limit.
    spec["spacing_mm"] = 2
    region = bundle / (name + ".json")
    write(region, spec)
    patch = root / "surface-examples" / name
    coupon = root / "coupons" / name
    if name == "door-right":
        # A second outward-facing shell lies behind the painted face. Use
        # p2's visible-envelope mode on the complete registered part. It
        # checks coverage and obstructions against every layer. The CAD grid
        # needs a single oriented sheet, so pass the retained face subset.
        installed = bundle / profile["contact_surface"]["stl"]
        window = bundle / "exposed.stl"
        count, opposite = exposed_door(project, spec, installed, window)
        run("scan-patch", "--scan", window, "--region", region, "--out", patch)
        run("coupon", "--scan", installed, "--view", view, "--region", region, "--out", coupon)
        panel = dict(member=profile["contact_surface"], selection=profile["selection"], view=view)
        method = ("Visible +Y face of the installed project door. The grid uses original outward "
                  "triangles from group 324. The coupon follows the outer envelope of the full part. "
                  "Registered digital geometry only. Physical fit unverified.")
        deviation = read(patch / "deviation.json")
        record = read(coupon / "coupon.json")
        source = record["source"]
        require(count == deviation["selected_triangles"] == source["surface_polygons"], "Door sheet mismatch")
        source.update(kind="part", sheet=panel["member"], extraction="p2 coupon --scan on the complete installed STL")
        write(coupon / "coupon.json", record)
        deviation.update(limits=method, opposite_faces_omitted=opposite, input_triangles=source["input_triangles"],
                         survey_subset_triangles=count, survey_subset_sha256=sha256(window))
        for filename, doc in (("deviation.json", deviation), ("survey-patch.json", read(patch / "survey-patch.json"))):
            doc.update(panel=panel, source_file=installed.name, description=method)
            write(patch / filename, doc)
    else:
        for command, destination in (("panel-patch", patch), ("coupon", coupon)):
            run(command, "--part", component, "--bundle", bundle, "--region", region,
                "--view", view, "--out", destination)
    for path in (patch / "deviation.json", patch / "survey-patch.json", coupon / "coupon.json"):
        data = read(path)
        if path.name == "survey-patch.json":
            step_record(patch, "survey-patch.step", data, no_step, 0)
        elif path.name == "deviation.json" and no_step:
            data["comparison"] = "Bilinear grid minus triangle depth along the indicated axis."
        require(data["fit_verified"] is False, "Unexpected fit claim")
        write(path, dict(data, inputs_sha256=project.inputs))
    error = read(patch / "deviation.json")["max_absolute_depth_error_mm"]
    height = read(coupon / "coupon.json")["mated_height_mm"]
    print(f"{name}: grid peak {error:.6f} mm, mated height {height:.6f} mm")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("app", "bundle", "project", "out"):
        parser.add_argument("--" + key, type=Path, required=True)
    parser.add_argument("--no-step", action="store_true", help="Preview without STEP files or CAD records")
    args = parser.parse_args()
    out = args.out
    require(not (out / "parts").is_symlink(), "Refusing a linked parts directory")
    for name in PRODUCTS:
        require(not os.path.lexists(out / name), "Use a new destination for " + name)
    app = args.app.resolve()
    help_text = subprocess.check_output([app, "--help"], stderr=subprocess.STDOUT, text=True)
    # Newer p2 distinguishes a full vehicle from a reduced selector. Only
    # the latter is used here, with the five checked project STLs or the
    # two left crops. Never switch to procedural source geometry on failure.
    reduced = ["--technical-input"] if "--technical-input" in help_text else []

    def run(command, *cmd):
        options = reduced if "--bundle" in cmd else []
        subprocess.run([app, command, *options, *map(str, cmd)], check=True, stdout=subprocess.DEVNULL)

    project = Project(args.project, args.bundle)
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        staging = Path(tmp)
        bundle = staging / "selector"
        selector(project, bundle, run)
        profiles = {name: gauge(project, bundle, staging, run, name, args.no_step) for name in GAUGES}
        for name in ("door-right", "hood-right"):
            samples(project, bundle, staging, run, name, profiles[name], args.no_step)
        door_gap(project, bundle, staging, run)
        paper(project, staging)
        (out / "parts").mkdir(exist_ok=True)
        for name in PRODUCTS:
            require(not os.path.lexists(out / name), "Destination changed during generation")
            (staging / name).rename(out / name)


if __name__ == "__main__":
    main()
