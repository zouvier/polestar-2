"""Build the project's two door examples, phone trials and accessory references.

Use after installing the parked solids and motion tables. For example:
python tools/project_reference.py --app build/p2 --native INPUT --shape CAR --solids CAR --out CAR
For a split build, --bundle points at the matching C++ input tree.
"""

import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

import ezdxf
import numpy as np
import trimesh as tr

from p2_geometry import require, sha256
from p2_sections import sections
from project_reference_geometry import DOOR_CHECK, EXAMPLES, FILES, Model, REPORT, SEATS, TRACK, read
from project_reference_check import check_doors, file_hashes
from project_solid_mesh import mm, save_json, stl_bytes, stl_points, write_file


def roof(model, source):
    data = read(source)
    require(data["fit_verified"] is False and data["measured_mounts"] == []
            and len(data["study_only"]) == 4, "Unexpected roof study")
    ids = set()
    for group in data["study_only"]:
        end, _, _, side = group["group"].lower().split()
        web = "aperture-supports-roof-rail-facing-" + side
        backing = f"aperture-supports-{end}-roof-carrier-doubler-{side}"
        for point in group["illustrative"]:
            insert = f"roof-hardware-{end}-roof-carrier-{point['label']}-insert-{side}"
            ids.add(insert)
            base = point["model_web_point_mm"]
            # The model seats the insert and the two pierced panels separately.
            # Check the centres against the actual minimum-radius rings.
            refs = {}
            for key, expected in ((web, 3.98), (backing, 4.05), (insert, 2.54)):
                row = model.owners[key]
                require(row["solid_source"] == "translated", "Re-establish construction axes " + key)
                p = base + mm(model.scene.parts[key]["translation"])
                xyz = stl_points((model.solids / row["stl"]).read_bytes()).reshape(-1, 3)
                radial = xyz[:, [0, 2]] - p[[0, 2]]
                distance = np.linalg.norm(radial, axis=1)
                ring = radial[distance < expected + .01]
                require(abs(distance.min() - expected) < .01 and
                        np.all(ring.min(0) < -expected + .01) and np.all(ring.max(0) > expected - .01),
                        "Piercing does not match axis " + key)
                refs[key] = p
            require(np.array_equal(refs[web], refs[backing]), "Separate roof sheet axes")
            shift = refs[insert] - refs[web]
            point.update(model_web_point_mm=refs[web].tolist(), model_insert_point_mm=refs[insert].tolist(),
                         web_id=web, doubler_id=backing, insert_id=insert,
                         insert_minus_web_mm=shift.tolist(),
                         axis_separation_mm=float(np.linalg.norm(shift[[0, 2]])))
    require(len(ids) == 8, "Expected eight receiver inserts")
    data.update(alignment_verified=False, units="mm",
                scope="Illustrative construction points in the parked project. The insert axes and web "
                      "holes are offset. No verified alignment, drill pattern, load rating or accessory fit.")
    data["unresolved"].append("Insert alignment with the two pierced sheets")
    return data


def towbar(model, src, dest):
    doc = read(src / "towbar.json")
    require(doc["registered_to_vehicle"] is False and doc["fit_verified"] is False
            and doc["market"] == "UK", "Expected a local UK reference")
    # UK sketches have separate local origins. Check those datums before reuse.
    side, width = [ezdxf.readfile(src / name) for name in ("local-side.dxf", "local-width.dxf")]
    for drawing in (side, width):
        audit = drawing.audit()
        require(drawing.units == 4 and not audit.errors and not audit.fixes, "Invalid towbar sketch")
    pts = {e.dxf.layer: list(e.dxf.location)[:2] for e in side.modelspace().query("POINT")}
    lines = sorted(e.dxf.start.x for e in width.modelspace().query("LINE")
                   if e.dxf.layer in ("REFERENCE_LINE", "CENTRELINE"))
    require(pts == {"FORWARD_WITNESS": doc["local_side"]["forward_xz"],
                    "AFT_WITNESS": doc["local_side"]["aft_xz"]}
            and lines == doc["local_transverse"]["reference_lines"], "Wrong UK projections")
    for name in ("local-side.dxf", "local-width.dxf"):
        write_file(dest / name, (src / name).read_bytes())

    # Recompute the hypothetical bumper anchor using the parked surface.
    # Do not equate overall length with a coordinate measured from X=0.
    rear, key = max((float(model.scene.read(s)[0][:, 0].max()), s["id"]) for s in model.scene.surfaces)
    require(key == "panels-rear-bumper-cover" and
            abs(rear - model.owners[key]["geometry"]["max_mm"][0]) < .001, "Check aft datum")
    check = doc["longitudinal_check"]
    trial = rear + doc["published"]["B"]
    delta = trial - check["from_nominal_rear_axle"]
    check.update(parked_rear_x_mm=rear, component_id=key,
                 if_bumper_witness_at_rearmost_extremum=trial, mismatch_mm=abs(delta),
                 bumper_minus_axle_mm=delta,
                 conclusion="Hypothetical comparison only. X=0 is the nominal nose datum. The project "
                            "rear extremum and nominal axle give different results. Neither locates a mount.")
    save_json(dest / "towbar.json", doc)
    return check


def phone(model, src, dest, run, temp):
    results = []
    for variant in ("", "large"):
        base, out = src / variant, dest / variant
        spec = read(base / "path.json")
        require(spec["fit_verified"] is False and len(spec["moves"]) == 2 and spec["units"] == "mm",
                "Wrong block specification")
        for name in ("block.stl", "block.3mf", "approach.stl", "landed.stl", "installed.stl",
                     "lowering.stl", "slide.stl"):
            write_file(out / name, (base / name).read_bytes())
        stop = None
        for i, move in enumerate(spec["moves"]):
            name, block = (("lowering", "approach.stl"), ("slide", "landed.stl"))[i]
            travel = np.diff(np.array(spec["path_mm"]), axis=0)[i]
            require(move["stl"] == block and move["report"] == name + ".json"
                    and np.allclose(travel, move["travel_mm"], atol=1e-8, rtol=0), name)
            target = temp / "translation" / variant / name
            run(out / block, target, "--travel", ",".join(map(str, move["travel_mm"])), "--within", "2")
            report = read(target / "clearance.json")
            report.pop("files")  # only the reusable local section ships for each phone leg
            pair = report["critical_pair"]
            require(report["continuous_sweep"] and report["settings"] == SEATS
                    and report["component_count"] == len(model.owners)
                    and report["broad_phase_pairs"] == len(model.owners) and report["fit_verified"] is False
                    and report["candidate"]["file"] == block and pair == move["critical_pair"]
                    and model.owners[pair["component_id"]]["solid_source"] == "unchanged"
                    and move["section"]["file"] == name + ".dxf", "Re-cut the phone section " + name)
            # phoneTrial uses the catalogue link count. Preserve the actual
            # number of distinct broad-phase tests and identify both counts.
            report.update(component_count=len(model.rows), installed_solid_count=len(model.owners),
                          shared_references=len(model.rows) - len(model.owners),
                          catalogue_crc32=model.identity["catalogue_crc32"],
                          count_basis="Component count includes shared references. One test per solid owner.")
            move.update(checked_components=len(model.owners), reached=stop is None,
                        encountered_components=report["encountered_components"], critical_pair=pair)
            if stop is None and move["encountered_components"]:
                stop = dict(move=i, fraction=pair["fraction"])
            write_file(out / (name + ".dxf"), (base / (name + ".dxf")).read_bytes())
            cut = sections(out, move["section"], pair)
            save_json(out / move["report"], report)
            results.append(dict(size_mm=spec["size_mm"], move=name, section=cut,
                                component_id=pair["component_id"], encounters=move["encountered_components"],
                                fraction=pair["fraction"], gap_mm=pair["minimum_material_gap_mm"]))
        require(stop == spec.get("first_stop") and spec["complete_in_model"] == (stop is None)
                and (stop is None) == (not variant), "Changed phone outcome")
        spec.update(catalogue_links=len(model.rows), installed_solid_count=len(model.owners),
                    shared_references=len(model.rows) - len(model.owners))
        save_json(out / "path.json", spec)
    return results


def build(args):
    out = args.out.resolve()
    targets = ["references/" + name for name in FILES] + [DOOR_CHECK, REPORT]
    require(not (out / "SHA256SUMS").exists(), "Choose an unsealed output")
    out.mkdir(parents=True, exist_ok=True)
    for target in targets:
        path = out / target
        require(not path.exists() and not path.is_symlink() and path.resolve() == path,
                "Use fresh project reference paths " + target)
    app = args.app.resolve()
    bundle = (args.bundle or args.solids).resolve()
    model = Model(args.shape, args.solids, args.native)
    for rel, root in (("reports/parts.json", args.solids), ("reports/motion.json", args.native)):
        if (bundle / rel).resolve() != (root / rel).resolve():
            require(sha256(bundle / rel) == sha256(root / rel), "Wrong engine input " + rel)

    def run(block, target, *options):
        subprocess.run([app, "clearance", "--file", block, "--bundle", bundle,
                        "--out", target, *options], check=True, stdout=subprocess.DEVNULL)

    with tempfile.TemporaryDirectory(dir=out) as folder:
        stage = Path(folder)
        src = args.native / "references"
        refs = stage / "references"
        centre, _ = model.site()
        for i, name in enumerate(EXAMPLES):
            block = refs / (name + ".stl")
            box = tr.creation.box().apply_translation(centre + [0, -760 * i, 0])
            write_file(block, stl_bytes(box.vertices, box.faces))
            run(block, refs / name, "--sweep", TRACK, "--intervals", "1", "--guard", "0", "--within", "3")
        checks = check_doors(model, refs)
        save_json(stage / DOOR_CHECK, checks)
        roof_doc = roof(model, src / "roof-carrier-study.json")
        save_json(refs / "roof-carrier-study.json", roof_doc)
        comparison = towbar(model, src / "uk-towbar", refs / "uk-towbar")
        trials = phone(model, src / "phone", refs / "phone", run, stage)
        source_names = [p.relative_to(refs) for p in refs.rglob("*")
                        if p.is_file() and not p.relative_to(refs).parts[0].startswith("door-")
                        and p.name not in ("lowering.json", "slide.json")]
        save_json(stage / REPORT, dict(
            fit_verified=False, inputs=model.identity, parked=model.parked, wheel="factory20",
            inherited_inputs_sha256={name.as_posix(): sha256(src / name) for name in source_names},
            scope="Educational model only. The clearance engine checks one installed solid per owner. "
                  "Aliases reference the same surfaces. Backing, motion and construction axes are estimates. "
                  "The door trials check one fixed cube each, not door-to-body fit or vehicle safety.",
            roof_alignment_verified=roof_doc["alignment_verified"], towbar_comparison=comparison,
            phone=trials, sha256=file_hashes(stage)))
        for target in targets:
            path = out / target
            path.parent.mkdir(parents=True, exist_ok=True)
            require(not path.exists() and not path.is_symlink(), "Output appeared " + target)
            (stage / target).rename(path)
    print("Reference checks passed for", len(model.owners), "solid owners and", len(model.rows), "links")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("shape", "solids", "native", "out"):
        parser.add_argument("--" + arg, type=Path, required=True)
    parser.add_argument("--bundle", type=Path, help="Full parked C++ input with parts and motion reports")
    parser.add_argument("--app", type=Path, default=Path("build/p2"))
    build(parser.parse_args())


if __name__ == "__main__":
    main()
