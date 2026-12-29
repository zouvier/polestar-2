"""Read the project delivery, independent of any external staging directory."""

import base64
from collections import Counter
import csv
import gzip
from hashlib import sha256
import json
import mmap
from pathlib import Path
import re
import zlib


EXTERIOR = "ed0dcc19a1f744ca861e2bdba9dde4b3ca105d9c9a34c7603241ba87d582042b"
STOCK = "factory20"
WHEELS = (STOCK, "square20", "study19", "study21")
CAD = {"hood-assembly-119": 119, "bonnet-locks": 52, "hood-linkage": 56, "carpet-and-pins": 13, "floor-pins": 12}
MODULES = ("bonnet-locks", "hood-linkage", "floor-pins", "closure-inners", "end-rails", "compartments", "cabin-trim")
RECEIPT = "reports/project-set.json"
STAGES = ("shape", "solids", "profiles", "step", "draw", "references")
SHAPE = {"vehicle.glb", "project-map.json", *(f"layers/{k}.glb" for k in ("cabin", "exterior", *WHEELS))}
MOTION = {"reports/motion.json", "reports/playback.json"}
TRIM = {f"layers/trim/{k}.png" for k in ("cushion", "headrest", "perforated", "yoke")}
FINAL = {"Open model.html", "viewer-inputs.json", "reports/glb-check.json", *MOTION, *TRIM}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def match(found, expected, where):
    missing, extra = set(expected) - set(found), set(found) - set(expected)
    require(not missing and not extra, f"{where}: missing {sorted(missing)[:4]}, extra {sorted(extra)[:4]}")


def read(path):
    return json.loads(path.read_bytes())


def stage_names(kind, full, parts=None):
    """Closed output lists. Do not admit an extra report, old shell or sidecar."""
    if kind == "shape":
        return SHAPE
    if kind == "solids":
        names = {"parts/parts.csv", "parts/P2-assembled-mm.3mf", "reports/parts.json",
                 "reports/prints.json", "reports/wheels.json", "layers/base-envelope-mm.stl",
                 "print/factory20-1to24.stl", "print/factory20-full-mm.3mf", "print/factory20-full-mm.stl"}
        names.update(f"print/{k}-1to24.3mf" for k in WHEELS)
        names.update(p["stl"] for p in parts["components"] if p["individual_stl"])
        match(parts["alternate_wheel_stl"], WHEELS[1:], "Wheel studies")
        for key, records in parts["alternate_wheel_stl"].items():
            require(len(records) == 244, "Wheel component count")
            names.add(f"parts/wheels/{key}.3mf")
            for component, row in records.items():
                path = f"parts/wheels/{key}/{component}.stl"
                require(re.fullmatch("[a-z0-9_-]+", component) and row["stl"] == path, "Wheel path")
                names.add(path)
        return names
    if kind == "step":
        return {"reports/project-step.json", *(f"cad/{key}.step" for key in CAD)} if full else set()
    if kind == "profiles":
        names = {"gauges/door-creases.pdf", "gauges/print-at-100-percent.pdf"}
        names.update("parts/door-gap-proof/" + part for part in
                     ("both-edges-mm.3mf", "front-door-l.stl", "rear-door-l.stl", "origin.json", "mid-height.dxf"))
        for key in ("door-right", "hood-right", "front-crease", "rear-crease"):
            names.update(f"gauges/{key}/{part}" for part in ("profile.json", "gauge.stl", "gauge.dxf", "gauge.3mf",
                                                            "gauge-in-place-mm.stl", "gauge-in-place.step"))
        for key in ("door-right", "hood-right"):
            names.update(f"surface-examples/{key}/{p}" for p in
                         ("deviation.json", "sampled-grid.csv", "survey-grid.dxf", "survey-patch.json", "survey-patch.step"))
            names.add(f"coupons/{key}/coupon.json")
            names.update(f"coupons/{key}/{side}{ext}" for side in ("positive", "negative")
                         for ext in (".3mf", ".stl", "-in-place-mm.stl"))
        return {k for k in names if full or not k.endswith(".step")}
    if kind == "draw":
        names = {"dimensions.svg", "dimensions.pdf", "reports/dimensions.json", "reports/cargo-check.json",
                 "sections/closures.svg", "sections/wheels/factory20-front-r.dxf", "sections/wheels/factory20-rear-r.dxf"}
        for group, items in (("openings", ("front-door-l", "front-door-r", "hood", "liftback", "rear-door-l", "rear-door-r")),
                             ("cargo", ("floor", "folded", "divider", "stowed"))):
            names.add(f"references/{group}/index.json")
            names.update(f"references/{group}/{name}.dxf" for name in items)
        stations = {"X": (250, 500, 860, 875, 1160, 1600, 1810, 2000, 2450, 2800, 2860, 3200, 3595, 4100, 4400),
                    "Y": (0, 425, 700), "Z": (300, 500, 725, 740, 930, 1150, 1350)}
        for axis, levels in stations.items():
            for level in levels:
                names.add(f"sections/assembly/{axis}{level}.dxf")
                if level not in {875, 1810, 2860, 725}:
                    names.add(f"sections/envelope/{axis}{level}.dxf")
        return names
    require(kind == "references", "Unknown stage")
    names = {"reports/tests/door-sweep.json", "reports/project-references.json", "references/roof-carrier-study.json",
             "references/door-sweep/guard/peak-overlap.stl", "references/door-sweep/guard/review.glb"}
    names.update("references/uk-towbar/" + k for k in ("local-side.dxf", "local-width.dxf", "towbar.json"))
    for name in ("door-sweep", "door-clear"):
        names.add(f"references/{name}.stl")
        names.update(f"references/{name}/{k}" for k in
                     ("clearance.json", "inspection.dxf", "inspection.glb", "pairs.csv", "review.glb"))
    for folder in ("phone", "phone/large"):
        names.update(f"references/{folder}/{k}" for k in
                     ("approach.stl", "block.3mf", "block.stl", "installed.stl", "landed.stl", "path.json",
                      "lowering.dxf", "lowering.json", "lowering.stl", "slide.dxf", "slide.json", "slide.stl"))
    return names


def catalogue(root, parts, model, hashes):
    rows = {p["component_id"]: p for p in parts["components"]}
    require(parts["wheel"] == model["wheel"] == STOCK and model["units"] == "m" and parts["units"] == "mm"
            and parts["fit_verified"] is False and parts["installed_solid_count"] == 5396
            and len(rows) == len(parts["components"]) == parts["component_count"] == 5634
            and len({r["assembly_id"] for r in rows.values()}) == 129 and rows.keys() == model["parts"].keys()
            and parts["vehicle_sha256"] == hashes["vehicle.glb"] and parts["project_map_sha256"] == hashes["project-map.json"]
            and model["descriptor_sha256"] == EXTERIOR and not any(parts["alternate_wheel_step"].values())
            and {k: v for k, v in model["parked"].items() if v} == {"front-seat-l": 55, "front-seat-r": 55},
            "Expected the parked project and its matching solid catalogue")
    check = Counter(r["solid_source"] for r in rows.values())
    require(check == dict(alias=238, unchanged=3553, translated=1510, fitted=102, exterior=231), "Solid classes")
    with (root / "parts/parts.csv").open(newline="", encoding="utf-8") as stream:
        table = list(csv.DictReader(stream))
    crc = 0
    for row, record in zip(rows.values(), table, strict=True):
        key, assembly = row["component_id"], row["assembly_id"]
        item = model["parts"][key]
        alias = item["geometry"] == "shared"
        require(row["fit_verified"] is False and "native_step" not in row and item["assembly_id"] == assembly
                and row["individual_stl"] is (not alias) and alias == (row["solid_source"] == "alias")
                and record["individual_stl"] == str(not alias).lower() and not record["step_file"]
                and all(record[k] == row.get(k, "") for k in ("component_id", "assembly_id", "solid_source", "shared_owner", "stl")),
                "Mismatched catalogue row " + key)
        if alias:
            owner = rows[row["shared_owner"]]
            require(not row.keys() & {"stl", "stl_crc32", "geometry"} and owner["individual_stl"]
                    and item["owners"] == [owner["component_id"]] and owner["motion_track"] == row["motion_track"]
                    and owner["assembly_id"] == assembly, "Invalid shared owner " + key)
        else:
            require(item["owners"] == [key] and "shared_owner" not in row
                    and row["stl"] == f"parts/stl/{assembly}/{key}.stl"
                    and re.fullmatch(r"parts/stl/[a-z0-9_-]+/[a-z0-9_-]+\.stl", row["stl"]), "Invalid solid path")
            crc = zlib.crc32(f"{key}={row['stl_crc32']}\n".encode(), crc)
    return rows, crc


def steps(report, hashes, native):
    inputs = {"project/reports/parts.json": hashes["reports/parts.json"],
              **{k: hashes[k] for k in ("vehicle.glb", "project-map.json", "parts/stl/hood/panels-hood.stl")},
              "native/reports/parts.json": native["reports/parts.json"],
              **{f"cad/{m}.step": native[f"cad/{m}.step"] for m in MODULES}}
    require(report["inputs_sha256"] == inputs and report["fit_verified"] is False and report["units"] == "mm"
            and report["wheel"] == STOCK and report["unique_products"] == 132, "Mismatched STEP inputs")
    match(report["assemblies"], CAD, "STEP assemblies")
    ids = set()
    for name, count in CAD.items():
        entry = report["assemblies"][name]
        path = f"cad/{name}.step"
        require(entry["file"] == path and entry["sha256"] == hashes[path]
                and len(entry["component_ids"]) == len(set(entry["component_ids"])) == count, "Stale STEP " + path)
        ids.update(entry["component_ids"])
    require(len(ids) == 132 and "panels-hood" in ids, "Unexpected STEP product set")


def descriptor(directory):
    body = (directory / "exterior.json").read_bytes()
    require(sha256(body).hexdigest() == EXTERIOR, "Unexpected project exterior")
    data = json.loads(body)
    blocks = {*data["geometry"], data["base"], data["mask"]}
    require(len(blocks) == 4, "Exterior block count")
    for key in blocks:
        require(sha256((directory / "blocks" / (key + ".bin")).read_bytes()).hexdigest() == key,
                "Unexpected packed block " + key)
    return body, blocks


def offline(path):
    # Map only the ranges read. Never expand a whole HTML document into text.
    body, blocks = descriptor(Path("viewer/project-exterior"))
    with path.open("rb") as stream, mmap.mmap(stream.fileno(), 0, access=mmap.ACCESS_READ) as page:
        require(page.find(b'<script type="application/json" id="exterior">' + body + b"</script>") >= 0,
                "Missing project exterior in offline viewer")

        def payload(key):
            prefix = b'<template id="' + key + b'"><!--'
            start = page.find(prefix)
            end = page.find(b"--></template>", start)
            require(0 < start < end, "Missing viewer block")
            return base64.b64decode(page[start + len(prefix):end], validate=True)

        for key in blocks:
            require(sha256(payload(b"asset-" + key.encode())).hexdigest() == key, "Bad offline exterior block")
        marker = page.rfind(b'data-source="')
        found = re.match(rb'data-source="(b\d+)"', page[marker:marker + 64])
        require(found, "Missing offline viewer index")
        return json.loads(gzip.decompress(payload(found[1])))


def viewer_files(full):
    names = {"reports/parts.json", "reports/dimensions.json", "dimensions.svg", "reports/project-references.json",
             "references/door-sweep/inspection.glb", "references/door-sweep/inspection.dxf"}
    names.update(stage_names("step", full))
    names.update(k for k in stage_names("draw", full) if k.startswith("references/"))
    for folder in ("phone", "phone/large"):
        names.update(f"references/{folder}/{k}" for k in
                     ("path.json", "lowering.json", "slide.json", "approach.stl", "landed.stl", "lowering.dxf",
                      "slide.dxf", "installed.stl", "block.3mf"))
    for key in ("door-right", "hood-right"):
        names.update({f"gauges/{key}/profile.json", f"gauges/{key}/gauge.stl", f"coupons/{key}/coupon.json"})
        names.update(f"coupons/{key}/{side}.{ext}" for side in ("positive", "negative") for ext in ("stl", "3mf"))
    return names


def viewer(root, hashes, rows, crc, full, native):
    index = read(root / "viewer-inputs.json")
    data = offline(root / "Open model.html")
    expected = {key: {"file": row["stl"], "sha256": hashes[row["stl"]]}
                for key, row in rows.items() if row["individual_stl"]}
    require(data["exterior"] == index["exterior_sha256"] == EXTERIOR and data["selected"] == index["wheel"] == STOCK
            and data["step"] is full and data["inventory"] == crc and index["parts"] == expected, "Stale viewer solids or exterior")
    match(index["files"], viewer_files(full), "Project viewer references")
    require(index["version"] == 1 and data["projectFiles"] == index["files"]
            and all(hashes[key] == value for key, value in index["files"].items()), "Stale project studies in viewer")
    require(not any(k.startswith("references/") for k in data["files"])
            and all(native[key] == value for key, value in data["files"].items()), "Mismatched technical viewer inputs")
    installed = [row for k in ("exterior", "cabin", STOCK) for row in data["layers"][k]]
    require(len(installed) == len(rows) and {p["component_id"] for p in installed} == rows.keys(), "Viewer inventory")
    for record in installed:
        row = rows[record["component_id"]]
        require(not record.keys() & {"native_step", "individual_step", "assembly_step"}, "Unexpected native CAD")
        if record.get("step_sets"):
            require(full and row["individual_stl"], "Wrong STEP ownership")
        require(all(record.get(k) == row.get(k) for k in
                    ("assembly_id", "motion_track", "stl", "stl_crc32", "shared_owner", "individual_stl")),
                "Mismatched offline record " + row["component_id"])


def studies(root, hashes, full, native, crc):
    for key in ("reports/dimensions.json", "reports/cargo-check.json"):
        report = read(root / key)
        require(report["vehicle_sha256"] == hashes["vehicle.glb"] and report["descriptor_sha256"] == EXTERIOR
                and report["project_map_sha256"] == hashes["project-map.json"] and report["fit_verified"] is False,
                "Stale drawing " + key)
    refs = read(root / "reports/project-references.json")
    inputs = refs["inputs"]
    require(inputs["catalogue_crc32"] == crc and refs["fit_verified"] is False
            and inputs["vehicle_sha256"] == hashes["vehicle.glb"] and inputs["project_map_sha256"] == hashes["project-map.json"]
            and inputs["motion_sha256"] == hashes["reports/motion.json"]
            and inputs["playback_sha256"] == hashes["reports/playback.json"]
            and refs["sha256"] == {k: hashes[k] for k in stage_names("references", full) - {"reports/project-references.json"}},
            "Stale references")
    for k, value in refs["inherited_inputs_sha256"].items():
        require(native["references/" + k] == value, "Stale inherited input " + k)
    for key in stage_names("profiles", full):
        if key.endswith(".json"):
            inputs = read(root / key)["inputs_sha256"]
            require(inputs["project_exterior"] == EXTERIOR and all(inputs[k] == hashes[k] for k in
                    ("vehicle.glb", "project-map.json", "reports/parts.json"))
                    and all(k == "project_exterior" or hashes[k] == v for k, v in inputs.items()), "Stale profile " + key)
    prints = read(root / "reports/prints.json")
    dims = read(root / "reports/dimensions.json")["exterior_including_wheels"]
    match(prints, WHEELS, "Display prints")
    for report in prints.values():
        require(report["scale_denominator"] == 24 and report["fit_verified"] is False, "Print scale or scope")
    scale = prints[STOCK]["scaled_spans_mm"]
    require(all(abs(x - y) < 0.001 for k in ("min_mm", "max_mm") for x, y in
                zip(dims[k], prints[STOCK][k], strict=True))
            and all(abs(x - y * 24) < 0.001 for x, y in zip(dims["spans_mm"], scale, strict=True)),
            "Display print must follow the parked spans and nominal origin")
    if full:
        steps(read(root / "reports/project-step.json"), hashes, native)


def check(root, hashes, full, native):
    parts = read(root / "reports/parts.json")
    expected = FINAL.union(*(stage_names(s, full, parts) for s in STAGES))
    match(hashes, expected, "Combined project")
    for key in MOTION | TRIM | {"reports/wheels.json", *(f"layers/{k}.glb" for k in WHEELS)}:
        require(hashes[key] == native[key], "Mismatched technical input " + key)
    rows, crc = catalogue(root, parts, read(root / "project-map.json"), hashes)
    viewer(root, hashes, rows, crc, full, native)
    studies(root, hashes, full, native, crc)
    glb = read(root / "reports/glb-check.json")
    match(glb, SHAPE - {"project-map.json"}, "glTF checks")
    require(all(not item["numErrors"] and not item["numWarnings"] for item in glb.values()), "glTF issues")
    print("Checked", len(rows), "catalogue links, 5396 owners and", len(hashes), "project files")
