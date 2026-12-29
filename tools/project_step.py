#!/usr/bin/env python3
"""Build and reopen the five installed AP214 subsets in a fresh directory.

Use a factory20 native build, its seven CAD modules, the parked project model
and its solid export. See project_step.md. No input from a prior release.
"""
import argparse
import collections
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import zlib

import numpy as np

from assemblies import confirm, digest, encoded, inspect, key, regular, require, write_step
from project_solid_mesh import Scene, mm, stl_points, triangle_keys
from project_step_check import readback


# The three complete hardware modules also occur in their respective parents.
HARDWARE = {"bonnet-locks": 52, "hood-linkage": 56, "floor-pins": 12}
SKIN = "panels-hood"
CARPET = "cabin-trim-carpet"
HOOD = {
    "closure-structure-hood-inner-pressing": "closure-inners",
    "end-supports-front-upper-tie-bar": "end-rails",
    "end-supports-front-headlamp-bridge-r": "end-rails",
    "end-supports-front-headlamp-bridge-l": "end-rails",
    "front-compartment-bin-shoulder-cover-r": "compartments",
    "front-compartment-bin-shoulder-cover-l": "compartments",
    SKIN: None,  # Already in installed mm. Never import the native skin.
    "end-supports-front-fender-stay-r": "end-rails",
    "end-supports-front-fender-stay-l": "end-rails",
    "front-compartment-front-side-service-shroud-r": "compartments",
    "front-compartment-front-side-service-shroud-l": "compartments",
}


def catalogue(path):
    doc = json.loads(path.read_bytes())
    rows = {key(p["component_id"]): p for p in doc["components"]}
    require(doc["units"] == "mm" and doc["wheel"] == "factory20" and doc["fit_verified"] is False
            and len(rows) == len(doc["components"]) == doc["component_count"], "Invalid stock catalogue")
    return rows


def selection(cad, stock):
    """Match the generator's exact product labels. Read only seven native modules."""
    modules = {}
    for name in [*HARDWARE, "closure-inners", "end-rails", "compartments", "cabin-trim"]:
        path = regular(cad, name + ".step")
        data = path.read_bytes()
        labels = [s.replace(b"''", b"'").decode("ascii")
                  for s in re.findall(rb"=\s*PRODUCT\(\s*'((?:[^']|'')*)'", data)]
        require(b"AUTOMOTIVE_DESIGN" in data and len(labels) > 1 and
                len(labels) == len(set(labels)) == data.count(b"SI_UNIT(.MILLI.,.METRE.)")
                == data.count(b"NEXT_ASSEMBLY_USAGE_OCCURRENCE(") + 1, "Unexpected CAD module " + name)
        modules[name] = dict(file=path.name, assembly=labels[0], products=labels[1:], valid=True)
    by_name = {p["component"]: ident for ident, p in stock.items()}
    require(len(stock) == len(by_name), "Ambiguous stock label")
    groups = {}
    source = {**HOOD, CARPET: "cabin-trim"}
    for name, size in HARDWARE.items():
        ids = [by_name[p] for p in modules[name]["products"]]
        require(len(ids) == size, "Unexpected module size " + name)
        groups[name] = ids
        source.update(dict.fromkeys(ids, name))
    groups = {
        "hood-assembly-119": [*groups["bonnet-locks"], *HOOD, *groups["hood-linkage"]],
        "carpet-and-pins": [*groups["floor-pins"], CARPET],
        **groups,
    }
    require(len(source) == 132, "Overlapping or missing selections")
    for ident, name in source.items():
        if ident != SKIN:
            p = stock[ident]
            ref = dict(file="cad/" + modules[name]["file"], scope="component", product=p["component"])
            require(p["component"] in modules[name]["products"] and
                    all(p.get("native_step", ref)[k] == v for k, v in ref.items()), "Native mismatch " + ident)
    return groups, source, modules


def extract(work, cad, stock, source, modules, build):
    """Use p2_products' XDE source-to-single check on just the selected products."""
    records = []
    for ident, name in source.items():
        if name is not None:
            ref = dict(file="cad/" + modules[name]["file"], scope="component", product=stock[ident]["component"])
            records.append(dict(component_id=ident, native_step=ref))
    reports = work / "reports"
    reports.mkdir()
    (reports / "parts.json").write_bytes(encoded(dict(wheel="factory20", components=records)))
    (reports / "step.json").write_bytes(encoded(list(modules.values())))
    (work / "cad").mkdir()
    parts = {}
    for name, module in modules.items():
        filename = module["file"]
        path = work / "cad" / filename
        # A private copy also works across devices and without symlink privileges.
        shutil.copyfile(regular(cad, filename), path)
        out = work / name
        subprocess.run([build / "p2_products", work, out, filename], check=True)
        path.unlink()
        rows = json.loads((out / "index.json").read_bytes())["layers"]["factory20"]
        require(set(rows) == {i for i in source if source[i] == name}, "Changed selection " + name)
        for ident, row in rows.items():
            require(row["product"] == stock[ident]["component"] and row["source"] == "cad/" + filename
                    and row["path"] == "factory20/" + ident + ".step", "Unexpected single " + ident)
            parts[ident] = dict(id=ident, representation="native", product=row["product"],
                                step=str(regular(out, row["path"])), bounds_mm=row["bounds_mm"])
    return parts


def check_position(ident, before, installed, scene, placements):
    """Project GLB is (X, Z, -Y) in metres. Only native products need a delta."""
    record = scene.parts[ident]
    kind = scene.source(ident)
    require(before["assembly_id"] == installed["assembly_id"] == record["assembly_id"]
            and before["component"] == installed["component"] and installed["individual_stl"] is True
            and before["fit_verified"] is installed["fit_verified"] is False
            and installed["solid_source"] == kind, "Mismatched installed part " + ident)
    require((kind == "exterior" and record["geometry"] == "project") if ident == SKIN else
            (kind in ("unchanged", "translated") and record["geometry"] == "native"),
            "Unsupported STEP source " + ident)
    delta = mm(record["translation"]) if kind == "translated" else np.zeros(3)
    delta[delta == 0] = 0
    actual = installed.get("solid_detail", {}).get("translation_mm", [0, 0, 0])
    require(len(actual) == 3 and np.allclose(delta, actual, rtol=0, atol=1e-9), "Solid moved " + ident)
    if placements is not None:
        ref = placements[ident]
        require(ref["solid_source"] == kind and np.allclose(
            delta, ref.get("delta_mm", [0, 0, 0]), rtol=0, atol=1e-9), "Placement mismatch " + ident)
    if ident != SKIN:
        for bound in ("min_mm", "max_mm"):
            require(np.allclose(before["geometry"][bound] + delta, installed["geometry"][bound],
                                rtol=0, atol=0.0003), "Installed mesh bounds changed " + ident)
    return delta.tolist()


def verify_skin(scene, row, data):
    """Compare directed triangles at the actual binary STL precision."""
    surface, = scene.items(SKIN)
    x, f = scene.read(surface)
    tri = stl_points(data)
    require(zlib.crc32(data) == row["stl_crc32"] and len(tri) == row["geometry"]["triangles"]
            and row["geometry"]["shells"] == 1 and len(f) == surface["triangles"] > 0,
            "Wrong hood solid or triangle count")
    expected = triangle_keys(x, f)
    actual = triangle_keys(tri.reshape(-1, 3), np.arange(tri.size // 3).reshape(-1, 3))
    require(len(np.unique(expected)) == len(expected) and np.isin(expected, actual).all(),
            "Missing or reversed project hood triangles")
    return surface


def style_skin(file, linear):
    """Apply the paint base colour to the FACETED_BREP. STEP has no glTF shader."""
    rgb = [12.92 * v if v <= 0.0031308 else 1.055 * v ** (1 / 2.4) - 0.055 for v in linear]
    require(len(rgb) == 3 and all(0 <= v <= 1 for v in rgb), "Invalid paint")
    data = file.read_bytes()
    end = data.index(b"\nENDSEC;", data.index(b"\nDATA;"))
    base = int(data[data.rindex(b"\n#", 0, end) + 2:end].split(b"=", 1)[0]) + 1
    require(b"#17=FACETED_BREP(" in data and b"#11=(GEOMETRIC_REPRESENTATION_CONTEXT(" in data,
            "Unknown faceted writer format")
    style = [
        f"MECHANICAL_DESIGN_GEOMETRIC_PRESENTATION_REPRESENTATION('',(#{base+1}),#11)",
        f"STYLED_ITEM('color',(#{base+2}),#17)",
        f"PRESENTATION_STYLE_ASSIGNMENT((#{base+3}))",
        f"SURFACE_STYLE_USAGE(.BOTH.,#{base+4})",
        f"SURFACE_SIDE_STYLE('',(#{base+5}))",
        f"SURFACE_STYLE_FILL_AREA(#{base+6})",
        f"FILL_AREA_STYLE('',(#{base+7}))",
        f"FILL_AREA_STYLE_COLOUR('',#{base+8})",
        "COLOUR_RGB(''," + ",".join(f"{v:.16E}" for v in rgb) + ")",
    ]
    records = "".join(f"\n#{i}={s};" for i, s in enumerate(style, base)).encode("ascii")
    file.write_bytes(data[:end] + records + data[end:])


def skin_part(work, project, row, scene, build):
    path = regular(project, row["stl"])
    require(row["stl"] == "parts/stl/hood/panels-hood.stl", "Unexpected hood path")
    surface = verify_skin(scene, row, path.read_bytes())
    # A white texture multiplier is not the underlying paint. Use the same
    # named finish on the untextured retained parts in this vehicle.
    palette = scene.g["materials"]
    require(palette[surface["materialIndex"]]["name"] == row["finish"], "Hood finish mismatch")
    colours = {tuple(m["pbrMetallicRoughness"]["baseColorFactor"][:3]) for m in palette
               if m["name"] == row["finish"] and "baseColorTexture" not in m["pbrMetallicRoughness"]}
    require(len(colours) == 1, "Missing or ambiguous base paint")
    linear, = colours
    single = work / "hood.step"
    subprocess.run([build / "tools/faceted/p2_faceted_step", path, single, row["component"]], check=True)
    style_skin(single, linear)
    g = row["geometry"]
    return dict(id=SKIN, representation="faceted", product=row["component"], stl=str(path),
                step=str(single), bounds_mm=g["min_mm"] + g["max_mm"], base_color_linear=linear,
                project_triangles=surface["triangles"], stl_sha256=digest(path))


def install(raw, target, plan, title):
    """Replace only the parent label and occurrence origins in p2_collect's header.

    Keep product frames, B-reps, tolerances, style entities and all 2D curves
    untouched. The reader checks each resulting placement by ID, not by order.
    """
    data = raw.read_bytes()
    name = plan["name"]
    old = f"#7=PRODUCT('{name}','{name}',".encode()
    require(data.count(old) == 1 and re.fullmatch(r"[A-Za-z0-9 ,|-]+", title), "Unexpected root")
    # p2_collect ends with the last occurrence. Allocate new point IDs after it.
    last = re.search(rb"\n#(\d+)=NEXT_ASSEMBLY_USAGE_OCCURRENCE\([^\n]+\);\nENDSEC;\nEND-ISO-10303-21;\n$",
                     data[-1024:])
    require(last is not None, "Unexpected assembly trailer")
    next_id = int(last[1]) + 1
    offset = data.index(f"\n#{21 + len(plan['parts'])}=".encode())
    header = data[:offset].replace(old, f"#7=PRODUCT('{title}','{title}',".encode())
    points = {}
    for frame, part in enumerate(plan["parts"], 21):
        delta = tuple(part["translation_mm"])
        if not any(delta):
            continue
        point = points.setdefault(delta, next_id + len(points))
        pose = f"\n#{frame}=AXIS2_PLACEMENT_3D('',#12,#13,#14);".encode()
        require(header.count(pose) == 1, "Unexpected collector frame")
        header = header.replace(pose, pose.replace(b"#12,", f"#{point},".encode()))
    with target.open("xb") as out:
        out.write(header)
        for delta, point in points.items():
            values = ",".join(f"{v:.16E}" for v in delta)
            out.write(f"\n#{point}=CARTESIAN_POINT('',({values}));".encode())
        out.write(memoryview(data)[offset:])


def generate(args, work, stage):
    build = args.build.resolve(strict=True)
    native, project = args.native.resolve(strict=True), args.project.resolve(strict=True)
    cad = (args.cad or native / "cad").resolve(strict=True)
    map_file = (args.map or project / "project-map.json").resolve(strict=True)
    require(map_file.name == "project-map.json", "Expected project-map.json next to vehicle.glb")
    scene = Scene(map_file.parent)
    stock_file = regular(native, "reports/parts.json")
    installed_file = regular(project, "reports/parts.json")
    stock, installed = catalogue(stock_file), catalogue(installed_file)
    require(stock.keys() == installed.keys() == scene.parts.keys(), "Catalogue ID mismatch")
    placements = json.loads(args.placements.read_bytes()) if args.placements else None
    groups, source, modules = selection(cad, stock)
    shifts = {i: check_position(i, stock[i], installed[i], scene, placements) for i in source}
    skin = skin_part(work, project, installed[SKIN], scene, build)
    parts = extract(work, cad, stock, source, modules, build)
    parts[SKIN] = skin
    for ident, p in parts.items():
        p["translation_mm"] = shifts[ident]
    report = dict(units="mm", wheel="factory20", fit_verified=False,
                  axes="+X rearward, +Y vehicle right, +Z up",
                  limits="Digital references only. Estimated hood returns and thickness. "
                         "No clearance, motion, attachment, manufacturing or physical fit verification. "
                         "Hardware subsets repeat parent products. STEP colours omit glTF shading.",
                  unique_products=len(parts), inputs_sha256={
                      "project-map.json": digest(map_file), "vehicle.glb": digest(map_file.with_name("vehicle.glb")),
                      "native/reports/parts.json": digest(stock_file), "project/reports/parts.json": digest(installed_file),
                      installed[SKIN]["stl"]: skin["stl_sha256"],
                      **{"cad/" + m["file"]: digest(cad / m["file"]) for m in modules.values()}},
                  assemblies={})
    (stage / "cad").mkdir()
    (stage / "reports").mkdir()
    for name, members in groups.items():
        title = modules[name]["assembly"] if name in modules else name
        plan = dict(name=name, units="mm", fit_verified=False, parts=[parts[i] for i in members])
        raw = work / (name + ".step")
        path = stage / "cad" / raw.name
        write_step(plan, raw, build / "p2_collect")
        # Check every unplaced native vertex and every directed STL triangle
        # before changing the parent frames. Then reopen the final file separately.
        original = inspect(plan, raw, build / "p2_kit_check")
        confirm(plan, original)
        install(raw, path, plan, title)
        raw.unlink()
        checked = readback(path, title, plan["parts"], original)
        counts = collections.Counter(installed[i]["solid_source"] for i in members)
        report["assemblies"][name] = dict(file="cad/" + path.name, root=title, component_ids=members,
                                          bytes=path.stat().st_size, sha256=digest(path), counts=dict(counts),
                                          **checked)
        print(name, len(members), "checked solids", dict(counts), flush=True)
    with (stage / "reports/project-step.json").open("x", encoding="utf-8") as stream:
        json.dump(report, stream, ensure_ascii=True, allow_nan=False, indent=2)
        stream.write("\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("native", type=Path, help="Factory20 reference model with reports/parts.json")
    parser.add_argument("project", type=Path, help="Installed model with the solid report and hood STL")
    parser.add_argument("output", type=Path, help="New directory for cad/ and reports/")
    parser.add_argument("--build", type=Path, default=Path("build"))
    parser.add_argument("--cad", type=Path, help="Native CAD directory if separate from NATIVE")
    parser.add_argument("--map", type=Path, help="Separate project-map.json beside vehicle.glb")
    parser.add_argument("--placements", type=Path, help="Optional second check against a CAD placement map")
    args = parser.parse_args()
    out = args.output.absolute()
    require(not out.exists() and not out.is_symlink(), "Choose a new output directory")
    with tempfile.TemporaryDirectory(prefix=".project-step-", dir=out.parent) as tmp:
        work = Path(tmp).resolve()
        stage = work / "result"
        stage.mkdir()
        generate(args, work, stage)
        # Reserve the destination exclusively. No existing directory is replaced.
        out.mkdir()
        for name in ("cad", "reports"):
            os.rename(stage / name, out / name)


if __name__ == "__main__":
    try:
        main()
    except (OSError, KeyError, ValueError, RuntimeError, subprocess.CalledProcessError) as exc:
        sys.exit(f"project_step: {exc}")
