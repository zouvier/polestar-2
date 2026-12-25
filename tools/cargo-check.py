"""Check the fitted cargo geometry in vehicle coordinates and read its four DXFs."""

from pathlib import Path
from functools import lru_cache
import argparse
import json
import runpy

import ezdxf
import numpy as np
import trimesh
from shapely.geometry import MultiLineString, LinearRing

import p2_geometry as geo
from p2_geometry import require, sha256

SEAT_GROUPS = {"Rear seats", "Backrest R", "Rear armrest", "Ski hatch", "Centre restraint"}


def frames(doc):
    read = runpy.run_path(str(Path(__file__).with_name("motion-check.py")))["read_keys"]
    keys = read(doc)

    def at(track, pose):
        name = track.split("/")[0]
        t = keys[track][int(pose.get(name, 0))]
        parent = doc["channels"][name]["parent"] if track else ""
        return keys[parent][int(pose.get(parent, 0))] @ t if parent else t

    return at


def drawing(file, row, scene, matrix):
    axis = "xyz".index(row["axis"])
    level = row["station_mm"]
    keep = [i for i in range(3) if i != axis]
    normal = np.eye(3)[axis]
    doc = ezdxf.readfile(file)
    require(doc.units == 4 and not doc.audit().has_errors, file)
    curves = {}
    for shape in doc.modelspace():
        require(shape.dxftype() == "LWPOLYLINE" and shape.closed and shape.dxf.layer in scene, shape)
        pts = np.asarray(shape.get_points("xy"))
        require(LinearRing(pts).is_simple and np.isfinite(pts).all(), shape.dxf.layer)
        curves.setdefault(shape.dxf.layer, []).append(np.vstack((pts, pts[0])))
    results = {}
    for k, part in scene.items():
        if part.meta["class"] != "Cargo" and (axis == 2 or part.meta["class"] not in SEAT_GROUPS):
            continue
        mat = matrix(part.track, row["settings"])
        xyz = part.vertices @ mat[:3, :3].T + mat[:3, 3]
        if xyz[:, axis].min() > level or xyz[:, axis].max() < level:
            continue
        mesh = trimesh.Trimesh(vertices=xyz, faces=part.faces, process=False)
        edges = trimesh.intersections.mesh_plane(mesh, normal, normal * level)
        if not len(edges):
            continue
        require(k in curves, "Missing section " + k)
        a = MultiLineString(list(edges[:, :, keep]))
        b = MultiLineString(curves[k])
        distance = a.hausdorff_distance(b)
        dl = abs(a.length - b.length)
        require(distance < 0.02 and dl < 0.08, f"{file.name} {k} surface error {distance} length {dl}")
        results[k] = dict(loops=len(curves[k]), edges=len(edges), hausdorff_mm=distance, length_error_mm=dl)
    require(set(results) == set(curves), f"Extra contours in {file} {set(curves) - set(results)}")
    return dict(
        file=file.name, sha256=sha256(file), loops=sum(len(v) for v in curves.values()), parts=results
    )


def boxes(scene, matrix, fold):
    ids = list(scene)
    tracks = [scene[k].track for k in ids]
    limits = np.array([[p.vertices.min(0), p.vertices.max(0)] for p in scene.values()])
    centres = limits.mean(1)
    radii = (limits[:, 1] - limits[:, 0]) / 2
    by_track = {t: np.flatnonzero(np.array(tracks) == t) for t in sorted(set(tracks))}

    @lru_cache(None)
    def solid(k):
        return scene[k].solid()

    def check(name, x, z, span, settings, want=()):
        low = np.array([x, -469.5, z])
        high = np.array([4390, 469.5, z + span])
        block = geo.man.Manifold.cube(tuple(high - low)).translate(tuple(low))
        hits = {}
        nearest = (np.inf, "")
        for t, idx in by_track.items():
            transform = matrix(t, settings)
            c = centres[idx] @ transform[:3, :3].T + transform[:3, 3]
            r = radii[idx] @ np.abs(transform[:3, :3]).T
            nearby = ((c + r >= low - 12.0) & (c - r <= high + 12.0)).all(axis=1)
            for i in idx[nearby]:
                k = ids[i]
                part = solid(k).transform(transform[:3])
                if hit := geo.common(block, part):
                    hits[k] = hit
                nearest = min(nearest, (block.min_gap(part, 12.0), k))
        if want:
            require(set(want) <= set(hits), f"{name} missed negative control {want}")
        else:
            require(not hits, f"{name} overlapping {list(hits)}")
        return dict(
            test=name,
            low_mm=low.tolist(),
            high_mm=high.tolist(),
            settings=settings,
            expected_overlap=bool(want),
            common=hits,
            nearest_mm=nearest[0],
            closest=nearest[1],
        )

    folded = {"backrest-l": fold, "backrest-r": fold, "front-seat-l": 40, "front-seat-r": 40}
    return [
        check("Short flat blank", 3370.0, 667.3, 100.0, {}),
        check("Lifted divider", 3370.0, 667.3, 100.0, {"divider": 86}, ["cargo-grocery-divider"]),
        check("Below deck", 3370.0, 666.8, 100.0, {}, ["cargo-load-floor"]),
        check(
            "Folded backs at carpet level", 2614.0, 667.3, 100.0, folded, ["backrest-r-backrest-load-face-r"]
        ),
        check("Above folded backs", 2614.0, 801.0, 45.0, folded),
    ]


def clear_spans(scene, matrix, fold):
    """First surface hit in both directions, across all represented parts."""
    keys = list(scene)
    raw = np.array([[r.vertices.min(0), r.vertices.max(0)] for r in scene.values()])
    centres, half = raw.mean(axis=1), (raw[:, 1] - raw[:, 0]) / 2
    folded = {"backrest-l": fold, "backrest-r": fold}

    @lru_cache(None)
    def setup(down):
        table = np.array([matrix(p.track, folded if down else {})[:3] for p in scene.values()])
        pos = (table[:, :, :3] @ centres[:, :, None]).squeeze(-1) + table[:, :, 3]
        rad = (np.abs(table[:, :, :3]) @ half[:, :, None]).squeeze(-1)
        return table, pos - rad, pos + rad

    @lru_cache(None)
    def shape(i, down):
        return scene[keys[i]].solid().transform(setup(down)[0][i])

    results = {}

    def span(key, axis, origin, extent, expected, tolerance, markers, down=False):
        point = np.array(origin, dtype=float)
        _, low, high = setup(down)
        found = []
        for sign in (-1, 1):
            dest = point + np.eye(3)[axis] * (sign * extent)
            ids = np.flatnonzero(
                (np.minimum(point, dest) <= high).all(axis=1) & (np.maximum(point, dest) >= low).all(axis=1)
            )
            hits = []
            for i in ids:
                for h in shape(i, down).ray_cast(point, dest):
                    hits.append((h.distance, keys[i], list(h.position)))
            require(hits, "Open clearance ray " + key)
            _, name, hit = min(hits)
            found.append({"part": name, "hit_mm": hit})
        gap = found[1]["hit_mm"][axis] - found[0]["hit_mm"][axis]
        require(
            tuple(x["part"] for x in found) == markers and abs(gap - expected) < tolerance, (key, gap, found)
        )
        results[key] = {
            "pose": "folded" if down else "stowed",
            "axis": "XYZ"[axis],
            "span_mm": gap,
            "surfaces": found,
        }

    liners = ("cargo-side-liner-l", "cargo-side-liner-r")
    span("liner", 1, (3710, 0, 669), 754, 1000.0, 0.001, liners)
    span("pockets", 1, (4100, 0, 669), 754, 1300.0, 0.001, liners)
    span("net", 1, (4030, 0, 732), 754, 1276.2, 0.01, (liners[0], "cargo-pocket-net"))
    span("shelf", 2, (3700, 0, 800), 503, 450.0, 0.001, ("cargo-load-floor", "cargo-parcel-shelf"))
    span(
        "shelf_insert",
        2,
        (3700, 118, 800),
        503,
        442.5,
        0.001,
        ("cargo-load-floor", "cargo-parcel-shelf-insert-r"),
    )
    for y in (0, 323, -323):
        side = "l" if y < 0 else "r"
        pair = ("backrest-" + side + "-backrest-load-face-" + side, "greenhouse-plus-panoramic-glass")
        for x in (2615, 2620):
            span(f"back_{x}_{y}", 2, (x, y, 1100), 557, 710 if y == 0 else 704, 3.0, pair, True)
    return results


def main(root):
    folder = root / "references/cargo"
    table = json.loads((folder / "index.json").read_text())
    doc = json.loads((root / "reports/motion.json").read_text())
    require(doc["channels"]["divider"]["max"] == 86, "Divider stroke")
    fold = int(doc["channels"]["backrest-r"]["max"])
    require(doc["channels"]["backrest-l"]["max"] == fold == 108, "Fold stroke")
    matrix = frames(doc)
    scene = {p.id: p for p in geo.glb(root / "vehicle.glb")}
    deck = scene["cargo-load-floor"].vertices
    origin = deck.min(0)
    end = deck.max(0)
    require(
        np.allclose(end - origin, [1020.0, 939.0, 32.0], rtol=0.0, atol=0.001)
        and abs(end[2] - 667.0) < 0.001,
        origin,
    )
    leading = []
    for side in "lr":
        p = scene["backrest-" + side + "-backrest-load-face-" + side]
        m = matrix(p.track, {p.track: fold})
        v = p.vertices @ m[:3, :3].T + m[:3, 3]
        leading.append(
            dict(side=side, length_mm=float(end[0] - v[:, 0].min()), height_mm=float(v[:, 2].max() - end[2]))
        )
    require(all(abs(r["length_mm"] - 1776.0) < 0.5 for r in leading), leading)
    require(
        table["units"] == "mm"
        and table["fit_verified"] is False
        and set(table["sections"]) == {"floor", "folded", "divider", "stowed"},
        table,
    )
    sections = []
    for name, row in table["sections"].items():
        require(
            row["file"] == name + ".dxf"
            and (row["axis"], row["station_mm"]) == (("z", 658.25) if name == "floor" else ("y", 323.0)),
            row,
        )
        require(
            row["settings"]
            == {"divider": {"divider": 86}, "folded": {"backrest-l": fold, "backrest-r": fold}}.get(name, {}),
            row,
        )
        sections.append(drawing(folder / row["file"], row, scene, matrix))
        print(name, sections[-1]["loops"], "closed loops")
    controls = boxes(scene, matrix, fold)
    result = dict(
        fit_verified=False,
        scope="Rectangular gauges in a reconstruction. No load, opening or physical clearance guarantee.",
        floor_bounds_mm=[origin.tolist(), end.tolist()],
        seat_load_surfaces=leading,
        clearance_rays=clear_spans(scene, matrix, fold),
        sections=sections,
        gauges=controls,
        vehicle_sha256=sha256(root / "vehicle.glb"),
        motion_sha256=sha256(root / "reports/motion.json"),
    )
    (root / "reports/cargo-check.json").write_text(json.dumps(result, indent=2) + "\n")
    print(len(controls), "cargo gauges passed")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    main(parser.parse_args().root)
