"""Read back the actual output, including the two different review poses."""
import csv
import json
import struct

import numpy as np
from scipy.spatial import cKDTree
from scipy.spatial.transform import Rotation
import trimesh as tr

from p2_geometry import glb, require, sha256, solid
from p2_sections import sections
from project_reference_geometry import (ANGLE, DOOR_CHECK, EXAMPLES, FILES, PANEL, SEATS, TRACK,
                                        read, shape_mesh)


def file_hashes(root):
    files = [root / DOOR_CHECK]
    for name in FILES:
        path = root / "references" / name
        files.extend([path] if path.is_file() else [p for p in path.rglob("*") if p.is_file()])
    return {p.relative_to(root).as_posix(): sha256(p) for p in files}


def inspection(path, cube):
    candidate, = glb(path)
    require(candidate.meta["component"] == "Candidate" and len(candidate.faces) == 12 and
            len(candidate.vertices) == 8 and cKDTree(candidate.vertices).query(cube)[0].max() < .0003,
            "Wrong inspection candidate")
    data = path.read_bytes()
    span, = struct.unpack_from("<I", data, 12)
    return json.loads(data[20:20 + span])["extras"]["p2_inspection"]


def check_frames(model, info, clear):
    tracks = model.motion["tracks"]
    error = 0.
    for name, a in (("start", 0.), ("review", 67. if clear else ANGLE), ("end", 67.)):
        frame = info[name]
        poses = frame["transforms"]
        require(frame["settings"] == {**SEATS, TRACK: a} and poses.keys() == tracks.keys() and
                frame["candidate"] == {"q": [0, 0, 0, 1], "mm": [0, 0, 0]}, "Wrong frame " + name)
        for key, pose in poses.items():
            require(abs(np.linalg.norm(pose["q"]) - 1) < 1e-9, "Invalid rigid pose " + key)
            channel = key.split("/")[0]
            parent = model.motion["channels"][channel]["parent"]
            # These tracks are absolute in the overlay. A seat displacement
            # must also reach its child without moving the parked STL twice.
            if key in (TRACK, "mirror-l", "front-window-l"):
                points = Rotation.from_quat(pose["q"]).apply(model.vertices) + pose["mm"]
                error = max(error, float(np.max(np.linalg.norm(points - model.swing(model.vertices, a), axis=1))))
            elif channel != TRACK:
                expected = tracks[parent or key][SEATS.get(parent or key, 0)]
                require(np.max(np.abs(np.subtract(pose["mm"] + pose["q"], expected["mm"] + expected["q"])))
                        < 1e-8, "Stale assembly pose " + key)
    require(error < 1e-7, "Door matrix drift")
    return error


def review(model, path, cube, pair, angle):
    block, part = glb(path)
    key = pair["component_id"]
    require(block.meta["component"] == "Candidate" and
            cKDTree(block.vertices).query(cube)[0].max() < .0003 and
            part.meta["component"] == key and model.owners[key]["motion_track"] == TRACK, path.name)
    vertices, _ = shape_mesh(model.solids / model.owners[key]["stl"])
    placed = model.swing(vertices, angle)
    # The C++ review writer removes redundant vertices on flat faces.
    # Check both directions, including omitted vertices against the surface.
    delta = cKDTree(placed).query(part.vertices)[0]
    reverse = cKDTree(part.vertices).query(placed)[0]
    omitted = placed[reverse > .0003]
    residual = 0.
    if len(omitted):
        mesh = tr.Trimesh(part.vertices, part.faces, process=False)
        residual = float(tr.proximity.closest_point(mesh, omitted)[1].max())
    require(delta.max() < .0003 and residual < .003, "Wrong posed review " + key)
    return dict(sha256=sha256(path), component_id=key, angle_deg=angle,
                max_vertex_error_mm=float(delta.max()), removed_vertex_to_surface_max_mm=residual)


def overlap(model, directory, info, cube, block):
    guard = info["guard"]
    hit = guard["witness"]
    require(guard["status"] == "within_margin" and hit["settings"] == {**SEATS, TRACK: ANGLE} and
            hit["state"] == "overlap" and hit["origin"] == "between samples" and hit["sample"] is None
            and hit["component_id"] == PANEL and hit["motion_track"] == TRACK and
            all(hit[k] == v for k, v in info["critical"].items()), "Wrong guarded hit")
    require(guard["overlap"] == "guard/peak-overlap.stl" and guard["review"] == "guard/review.glb",
            "Missing guarded output")
    peak = solid(*shape_mesh(directory / guard["overlap"]))
    at_angle = solid(model.swing(model.vertices, ANGLE), model.faces)
    volume = (at_angle ^ block).volume()
    require(.5 < volume <= 1.00001 and abs(volume - hit["common_volume_mm3"]) < 1e-5
            and abs(volume - peak.volume()) < .00035, "Intersection readback")
    # 29.3125 degrees is an exact saved inspection transform. Normal playback
    # uses tenths, so separately test the neighbouring real viewer samples.
    samples = []
    for step in (292, 293, 294):
        row = model.playback["tracks"][TRACK][step]
        x = Rotation.from_quat(row[:4]).apply(model.vertices) + row[4:]
        obj = solid(x, model.faces)
        v = (obj ^ block).volume()
        gap = obj.min_gap(block, 5.)
        require(v > .5 if step == 293 else v == 0 and gap > .05, "Lost playback control")
        samples.append(dict(angle_deg=step / 10, overlap_mm3=v, gap_mm=gap))
    return dict(review_deg=ANGLE, reconstructed_overlap_mm3=volume, peak_stl_mm3=peak.volume(),
                playback=samples, guard_review=review(model, directory / guard["review"], cube, hit, ANGLE))


def check_doors(model, refs):
    centre, evidence = model.site()
    results = []
    for i, name in enumerate(EXAMPLES):
        directory = refs / name
        cube, faces = shape_mesh(refs / (name + ".stl"))
        block = solid(cube, faces)
        require(len(cube) == 8 and abs(block.volume() - 1) < 1e-6 and
                np.max(abs(cube.mean(0, dtype=float) - centre - [0, -760 * i, 0])) < .00015, "Wrong obstacle")
        if not i:
            point = evidence["ray_start_mm"].copy()
            point[1] = evidence["visible_crossings_y_mm"][0]
            visible = model.swing(point, ANGLE)
            require((cube.min(0) < visible).all() and (visible < cube.max(0)).all(),
                    "Guard hits the backing but misses the visible face")
            evidence["posed_visible_point_mm"] = visible.tolist()
        path = directory / "inspection.glb"
        info = inspection(path, cube)
        doc = read(directory / "clearance.json")
        require(info["version"] == 1 and info["fit_verified"] is doc["fit_verified"] is False
                and info["file"] == doc["candidate"]["file"] == name + ".stl"
                and info["catalogue_crc32"] == model.identity["catalogue_crc32"]
                and info["component_count"] == doc["component_count"] == len(model.owners)
                and info["wheel"] == doc["wheel"] == "factory20" and info["sweep"] == doc["sweep"] == TRACK
                and info["samples"] == doc["sample_count"] == len(doc["samples"]) == 2
                and doc["broad_phase_pairs"] == 2 * len(model.owners)
                and doc["overlap_pairs"] == doc["contact_pairs"] == 0 and not doc["continuous_sweep"],
                "Wrong installed identity or sample coverage")
        guard = info["guard"]
        require(guard == doc["guard"] and guard["fit_verified"] is False and guard["requested_gap_mm"] == 0
                and guard["unresolved_intervals"] == 0 and guard["extra_detailed_tests"] > 0
                and guard["intervals_examined"] > 0 and info["section"] == doc["inspection_section"]
                and info["section"]["file"] == "inspection.dxf", "Incomplete guard or section")
        with (directory / "pairs.csv").open(newline="") as stream:
            pairs = list(csv.DictReader(stream))
        require(len(pairs) == 2, "Missing endpoint pairs")
        for angle, sample, line in zip((0., 67.), doc["samples"], pairs):
            pair, = sample["reported"]
            key = pair["component_id"]
            require(sample["settings"] == {**SEATS, TRACK: angle} and pair["state"] == "separate"
                    and line["component_id"] == key and float(line["sweep_value"]) == angle
                    and model.owners[key]["motion_track"] == TRACK, "Endpoint pair identity")
            x, f = shape_mesh(model.solids / model.owners[key]["stl"])
            gap = solid(model.swing(x, angle), f).min_gap(block, 2000.)
            require(abs(gap - pair["material_gap_mm"]) < 1e-5 and
                    abs(gap - float(line["material_gap_mm"])) < 1e-5, "Endpoint gap readback")
        critical = doc["critical_pair"]
        require(doc["review_sample"] == 1 and critical == doc["samples"][1]["reported"][0]
                and critical["material_gap_mm"] > 100, "Unexpected endpoint review")
        section = sections(directory, info["section"], info["critical"])
        require((section["overlap_mm2"] > 0) == (i == 0), "Wrong DXF result")
        result = dict(example=name, max_transform_error_mm=check_frames(model, info, i),
                      sampled_min_mm=critical["material_gap_mm"], inspection_sha256=sha256(path),
                      status=guard["status"], guard_tests=guard["extra_detailed_tests"], section=section,
                      endpoint_review=review(model, directory / "review.glb", cube, critical, 67.))
        if i:
            bound = guard["minimum_gap_lower_bound_mm"]
            require(guard["status"] == "above_margin" and info["critical"] == critical
                    and 0 < bound <= result["sampled_min_mm"], "Invalid clear control")
            result["lower_bound_mm"] = bound
        else:
            result.update(overlap(model, directory, info, cube, block))
        results.append(result)
    return dict(fit_verified=False, component=PANEL, panel_sha256=sha256(model.panel_file),
                parts=len(model.owners), tracks=len(model.motion["tracks"]), inputs=model.identity,
                parked=model.parked, site=evidence, checks=results)
