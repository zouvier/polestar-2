"""Verify a combined project tree, or pass separate roots for a staged build.

python tools/project_reference_test.py CAR
"""
import argparse
from pathlib import Path
import subprocess
from zlib import crc32

import numpy as np
from scipy.spatial import cKDTree
import trimesh as tr

from p2_geometry import require, sha256
from p2_sections import sections
from project_reference_check import check_doors, file_hashes
from project_reference_geometry import DOOR_CHECK, Model, REPORT, SEATS, catalogue, read


def reject_bad_alias(model):
    rows = model.rows.copy()
    i = next(i for i, r in enumerate(rows) if not r["individual_stl"])
    original = rows[i]
    for change in (dict(stl="extra.stl"), dict(shared_owner=original["component_id"])):
        rows[i] = dict(original, **change)
        try:
            catalogue(rows, model.scene, model.motion["tracks"])
        except ValueError:
            continue
        raise AssertionError("Accepted a duplicated or redirected alias")


def check_phone(model, folder, large):
    spec = read(folder / "path.json")
    require(spec["fit_verified"] is False and spec["units"] == "mm" and
            spec["complete_in_model"] is (not large) and len(spec["moves"]) == 2, "Phone trial outcome")
    block = tr.load_mesh(folder / "block.stl")
    printed = tr.load_mesh(folder / "block.3mf")
    require(block.is_volume and printed.is_volume and
            np.max(abs(block.extents - spec["size_mm"])) < .0001 and
            len(block.vertices) == len(printed.vertices) and len(block.faces) == len(printed.faces)
            and cKDTree(block.vertices).query(printed.vertices)[0].max() < .0001, "Phone print scale")
    basis = np.array([spec["forward"], spec["left"], spec["normal"]])
    require(abs(np.linalg.det(basis) - 1) < 1e-8, "Phone orientation")
    bodies = []
    for pos, name in zip(spec["path_mm"], ("approach", "landed", "installed"), strict=True):
        mesh = tr.load_mesh(folder / (name + ".stl"))
        expected = block.vertices @ basis + pos
        require(mesh.is_volume and len(mesh.vertices) == len(expected) and
                cKDTree(expected).query(mesh.vertices)[0].max() < .0002, "Phone registration " + name)
        bodies.append(mesh.vertices)
    for i, name in enumerate(("lowering", "slide")):
        move = spec["moves"][i]
        doc = read(folder / (name + ".json"))
        pair = doc["critical_pair"]
        require(doc["fit_verified"] is False and doc["continuous_sweep"] and doc["settings"] == SEATS and
                doc["catalogue_crc32"] == model.identity["catalogue_crc32"] and
                doc["component_count"] == spec["catalogue_links"] == len(model.rows) and
                doc["installed_solid_count"] == move["checked_components"] == doc["broad_phase_pairs"]
                == len(model.owners) and doc["shared_references"] == len(model.rows) - len(model.owners)
                and pair == move["critical_pair"] and doc["candidate"]["file"] == move["stl"]
                and doc["encountered_components"] == move["encountered_components"] == int(large and i)
                and all(model.owners[p["component_id"]]["solid_source"] == "unchanged"
                        for p in doc["by_component"]), "Phone study " + name)
        bound = tr.load_mesh(folder / (name + ".stl"))
        # Convex sweep must enclose both ends and thus every point in between.
        points = np.vstack(bodies[i:i+2])
        outside = (points[:, None, :] - bound.triangles_center) * bound.face_normals
        require(bound.is_volume and bound.is_convex and outside.sum(2).max() < .0002 and
                np.max(abs(np.diff(spec["path_mm"], axis=0)[i] - doc["travel_mm"])) < 1e-8,
                "Invalid phone path envelope")
        require(move["section"]["file"] == name + ".dxf", "Wrong phone section")
        sections(folder, move["section"], pair)
    require(spec.get("first_stop") == (dict(move=1, fraction=pair["fraction"]) if large else None),
            "First contact")


def check_accessories(root, model, report):
    roof = read(root / "roof-carrier-study.json")
    require(roof["measured_mounts"] == [] and roof["alignment_verified"] is roof["fit_verified"] is False,
            "Unsupported roof fit")
    points = [point for group in roof["study_only"] for point in group["illustrative"]]
    require(len({p["insert_id"] for p in points}) == 8, "Incomplete receiver set")
    for point in points:
        for kind in ("web", "insert"):
            row = model.owners[point[kind + "_id"]]
            position = np.array(point["model_" + kind + "_point_mm"])
            lo, hi = [np.array(row["geometry"][k + "_mm"]) for k in ("min", "max")]
            # A front web point lies on the inboard face of its receiver.
            require((lo <= position).all() and (position <= hi).all(), "Construction point outside support")
        shift = np.subtract(point["model_insert_point_mm"], point["model_web_point_mm"])
        require(np.allclose(shift, point["insert_minus_web_mm"]) and
                np.allclose(abs(shift), [0, 28, 13]) and point["axis_separation_mm"] == 13,
                "Unreported receiver offset")
    uk = read(root / "uk-towbar/towbar.json")
    result = uk["longitudinal_check"]
    aft = model.owners[result["component_id"]]["geometry"]["max_mm"][0]
    require(uk["fit_verified"] is uk["registered_to_vehicle"] is False and uk["market"] == "UK"
            and result == report["towbar_comparison"] and abs(aft - result["parked_rear_x_mm"]) < .001
            and abs(aft + uk["published"]["B"] - result["from_nominal_rear_axle"]
                    - result["bumper_minus_axle_mm"]) < .001, "Incorrect bumper datum")


def matches(a, b):
    if isinstance(a, dict):
        return a.keys() == b.keys() and all(matches(v, b[k]) for k, v in a.items())
    if isinstance(a, list):
        return len(a) == len(b) and all(matches(x, y) for x, y in zip(a, b))
    if isinstance(a, float):
        return abs(a - b) < 1e-7
    return a == b


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    for name in ("shape", "solids", "native"):
        parser.add_argument("--" + name, type=Path)
    parser.add_argument("--viewer", type=Path, default=Path(__file__).resolve().parents[1] / "viewer")
    args = parser.parse_args()
    root = args.root
    shape, solids, native = args.shape or root, args.solids or root, args.native or root
    model = Model(shape, solids, native)
    report = read(root / REPORT)
    require(report["inputs"] == model.identity and report["parked"] == model.parked
            and report["fit_verified"] is False and file_hashes(root) == report["sha256"],
            "Stale inputs or references")
    for key, row in model.owners.items():
        file = solids / row["stl"]
        require(crc32(file.read_bytes()) == row["stl_crc32"], "Changed solid " + key)
    if args.native:
        for name, value in report["inherited_inputs_sha256"].items():
            require(name in {k.removeprefix("references/") for k in report["sha256"]} and
                    sha256(native / "references" / name) == value, "Changed reference input " + name)
    reject_bad_alias(model)
    refs = root / "references"
    require(matches(check_doors(model, refs), read(root / DOOR_CHECK)), "Door results changed")
    check_phone(model, refs / "phone", False)
    check_phone(model, refs / "phone/large", True)
    check_accessories(refs, model, report)
    test = Path(__file__).with_name("project_reference_viewer_test.mjs")
    subprocess.run(["node", test, args.viewer, root, shape, solids, native], check=True)
    print("Checked", len(model.owners), "owner CRCs, both controls, four phone moves and accessory references")


if __name__ == "__main__":
    main()
