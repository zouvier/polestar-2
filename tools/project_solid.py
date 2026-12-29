"""Build separate project STLs and one-piece display prints from the parked scene.

Run with the native parts directory's parent, the project GLB directory and
a new output directory. The included OBJ-derived surfaces are render meshes.
Thickness and closure geometry are estimates for digital evaluation only.
"""
import argparse
import csv
import io
import json
from pathlib import Path
from zlib import crc32

import numpy as np

from p2_geometry import require, sha256
from project_solid_mesh import (Scene, combine, compact, joined, mm, save_json, single,
                                stats, stl_bytes, stl_points, triangle_keys, write_file)
from project_solid_shell import backed, repair_fitted, contacts, relax, crossing_strips


def exterior(scene, key):
    parts = scene.items(key)
    sources = [scene.read(s) for s in parts]
    pieces, details = [], []
    # The projector insert shares an exact 48-edge rim with the housing.
    # Close the joined sheet once. Two coincident returns would self-touch.
    joint = [i for i, s in enumerate(parts) if s.get("group") in {155, 166, 242, 253}]
    if not key.startswith("headlights-reflector-shoe-"):
        joint = []
    for i, (s, (x, f)) in enumerate(zip(parts, sources)):
        if i in joint:
            if i != joint[0]:
                continue
            require(len(joint) == 2, "Unpaired projector rim")
            x, f = joined([sources[j] for j in joint])
        v, t, info = backed(x, f, s.get("skin"), .86 if key.startswith("panels-front-door-") else None, key)
        if i in joint:
            info["shared_rim_groups"] = [parts[j]["group"] for j in joint]
        pieces.append((v, t))
        details.append(dict(info, group=s.get("group"), material=s["material"]))
    x, f, union = combine(pieces, fine=key.startswith(("panels-front-door-", "panels-rear-door-")))
    if key.startswith(("front-bumper-fog-bezel-", "tail-lamps-side-light-blade-")):
        strips = [p for v, t in sources for p in crossing_strips(v, t)]
        require(len(strips) == 2, "Missing optical overlay")
        x, f, union = combine([(x, f)] + strips)
        details[0]["original_strip_backing_mm"] = .22
    src = np.concatenate([triangle_keys(v, t) for v, t in sources])
    out = triangle_keys(x, f)
    return x, f, dict(surfaces=details, joined_overlaps=union, source_triangles=len(src),
                      retained_triangles=int(np.isin(src, out).sum()))


def project_part(row, scene, out):
    key = row["component_id"]
    x, f, note = exterior(scene, key)
    geometry = stats(x, f)
    data = stl_bytes(x, f)
    row.update(geometry=geometry, stl_crc32=crc32(data), solid_source="exterior",
               finish=scene.items(key)[0]["material"], solid_detail=note,
               evidence="Project exterior in parked position. Estimated inner returns and repairs. "
                        "No verified thickness, attachment or physical fit.")
    write_file(out / row["stl"], data)
    return row

def installed_part(row, scene, native, out):
    key = row["component_id"]
    source = scene.source(key)
    row["solid_source"] = source
    owner = scene.parts[key]["owners"][0]
    if source == "alias":
        row.update(individual_stl=False, shared_owner=owner,
                   evidence="Shown within " + owner + ". No independently modelled solid or verified fit.")
        for name in ("geometry", "stl", "stl_crc32"):
            row.pop(name, None)
        return row
    require(key == owner and row["stl"] == f"parts/stl/{row['assembly_id']}/{key}.stl", "Invalid STL path")
    if source == "exterior":
        return project_part(row, scene, out)
    data = (native / row["stl"]).read_bytes()
    require(crc32(data) == row["stl_crc32"], "Mismatched native part " + key)
    prior = stl_points(data)
    surface, = scene.items(key)
    world, indices = scene.read(surface)
    shift = mm(surface["translation"])
    note = dict(translation_mm=shift.tolist())
    if source in {"unchanged", "translated"}:
        require(prior.shape == indices.shape + (3,) and
                np.max(np.abs(prior - (world[indices] - shift))) < .00055, "Native triangle mismatch " + key)
        if source == "translated":
            p = single(prior + shift)
            # Preserve the native triangulation, including its low-bit
            # corrections, before applying the single parked translation.
            x, f = compact(p.reshape(-1, 3), np.arange(p.size // 3).reshape(-1, 3))
            data = stl_bytes(x, f)
            row["geometry"] = stats(x, f, check=False)
    else:
        require(source == "fitted", key)
        if key == "front-bumper-front-tow-eye-cap-r":
            # The installed dark reveal adds two open bands to the cap.
            # Back it separately then fuse it into the cap at their overlap.
            require(len(indices) == len(prior) + 256, "Unexpected reveal")
            x, f = compact(world, indices[:len(prior)])
            hit = contacts(x, f)
            corrected = relax(x, f, hit, 6)
            require(not len(contacts(corrected, f)), "Cap contact")
            note["max_repair_mm"] = float(np.linalg.norm(corrected - x, axis=1).max())
            lip, tri, note["reveal"] = backed(world, indices[len(prior):], "paint", .4, key)
            x, f, note["joined_overlaps"] = combine([(corrected, f), (lip, tri)])
        else:
            require(len(prior) == len(indices), "Unexpected changed topology " + key)
            skin, f = compact(world, indices)
            x = repair_fitted(skin, f, prior)
            note["max_repair_mm"] = float(np.linalg.norm(x - skin, axis=1).max())
        note.update(source_triangles=len(indices), retained_triangles=int(
            np.isin(triangle_keys(world, indices), triangle_keys(x, f)).sum()))
        row["geometry"] = stats(x, f)
        data = stl_bytes(x, f)
    row.update(finish=surface["material"], stl_crc32=crc32(data))
    if source != "unchanged":
        row["solid_detail"] = note
    write_file(out / row["stl"], data)
    return row

def csv_file(native, out, rows):
    records = {r["component_id"]: r for r in rows}
    with (native / "parts/parts.csv").open(newline="", encoding="utf-8") as stream:
        reader = csv.DictReader(stream)
        source = list(reader)
        names = reader.fieldnames + ["solid_source", "shared_owner", "individual_stl"]
    require(len(source) == len(records) and {p["component_id"] for p in source} == set(records), "CSV owners")
    dest = io.StringIO(newline="")
    writer = csv.DictWriter(dest, fieldnames=names, lineterminator="\n")
    writer.writeheader()
    for row in source:
        rec = records[row["component_id"]]
        row.update(finish=rec["finish"], stl=rec.get("stl", ""), evidence=rec["evidence"],
                   solid_source=rec["solid_source"], shared_owner=rec.get("shared_owner", ""),
                   individual_stl=str(rec["individual_stl"]).lower())
        geom = rec.get("geometry", {})
        for attr in ("triangles", "shells", "volume_mm3"):
            row[attr] = geom.get(attr, "")
        row["area_mm2"] = geom.get("surface_mm2", "")
        for end in ("min", "max"):
            for i, axis in enumerate("xyz"):
                row[f"{end}_{axis}_mm"] = geom[end+"_mm"][i] if geom else ""
        writer.writerow(row)
    write_file(out / "parts/parts.csv", dest.getvalue().encode())


def parts(native, scene, out):
    from project_solid_archive import assembly
    doc = json.loads((native / "reports/parts.json").read_bytes())
    rows = doc["components"]
    require(doc["units"] == "mm" and doc["fit_verified"] is False and
            len(rows) == doc["component_count"] == len(scene.parts) and
            {r["component_id"] for r in rows} == set(scene.parts), "Catalogue mismatch")
    for row in rows:
        key = row["component_id"]
        require(row["assembly_id"] == scene.parts[key]["assembly_id"] and
                row["fit_verified"] is False, "Metadata mismatch " + key)
        installed_part(row, scene, native, out)
    doc.update(installed_solid_count=sum(r["individual_stl"] for r in rows),
               origin="Nominal front plane, car centre plane and stock tyre ground. Body overhangs X=0.",
               solid_scope="Parked educational model. Closed individual meshes may overlap other parts. "
                           "Return thickness, contact corrections and joints are estimates. "
                           "Minimum wall and physical printability are unverified. "
                           "Aliases belong to their shared owner. No separate solid exists for an alias.",
               vehicle_sha256=sha256(scene.root / "vehicle.glb"),
               project_map_sha256=sha256(scene.root / "project-map.json"))
    save_json(out / "reports/parts.json", doc)
    csv_file(native, out, rows)
    for name, mapping in doc["alternate_wheel_stl"].items():
        require(name in {"square20", "study19", "study21"}, name)
        for key, rec in mapping.items():
            require(rec["stl"] == f"parts/wheels/{name}/{key}.stl", "Invalid wheel reference")
            data = (native / rec["stl"]).read_bytes()
            require(crc32(data) == rec["stl_crc32"], key)
            write_file(out / rec["stl"], data)
        rel = f"parts/wheels/{name}.3mf"
        write_file(out / rel, (native / rel).read_bytes())
    write_file(out / "reports/wheels.json", (native / "reports/wheels.json").read_bytes())
    print(doc["installed_solid_count"], "solids. Building 3MF.", flush=True)
    assembly(native, scene, out, rows)
    print("Assembly complete.", flush=True)


def build(native, project, out):
    from project_solid_print import prints
    native = native.resolve(strict=True)
    project = project.resolve(strict=True)
    out = out.resolve()
    require(out != native and not out.is_relative_to(native), "Use a separate project directory")
    for rel in ("parts/stl", "parts/wheels", "parts/parts.csv", "parts/P2-assembled-mm.3mf",
                "reports/parts.json", "reports/wheels.json", "reports/prints.json",
                "layers/base-envelope-mm.stl", "print"):
        path = out / rel
        require(path.resolve() == path and not path.exists() and not path.is_symlink(),
                "Existing or linked solid output " + rel)
    scene = Scene(project)
    parts(native, scene, out)
    prints(native, scene, out)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("native", type=Path, help="Stock technical input, including its installed STLs")
    parser.add_argument("project", type=Path, help="Parked project with vehicle.glb and project-map.json")
    parser.add_argument("output", type=Path, help="New solid outputs, optionally inside the project")
    args = parser.parse_args()
    build(args.native, args.project, args.output)
