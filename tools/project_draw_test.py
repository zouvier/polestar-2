"""Focused fixtures and independent readback of the installed drawing set.

python tools/project_draw_test.py
python tools/project_draw.py NATIVE PROJECT OUTPUT --verify-only
"""
from collections import defaultdict
import re
import unittest
import xml.etree.ElementTree as ET

import ezdxf
import numpy as np
import pymupdf as fitz
from reportlab.lib.units import mm
from scipy.spatial import cKDTree
from scipy.spatial.transform import Rotation
import trimesh

import book
from project_draw_checks import crossing_count, dimensions, heights, phone_check
from project_draw_geometry import chains, intersect, millimetres, read, require, sha256, STATIONS


class DrawingTests(unittest.TestCase):
    def test_translation_and_handedness(self):
        v = np.array([1., .75, .35])
        self.assertTrue(np.allclose(millimetres(v + [.2, -.03, .04]), [1200., -390., 720.]))

    def test_open_and_closed(self):
        mesh = trimesh.creation.box(extents=(2, 4, 6))
        pts, = chains(intersect(mesh.vertices, mesh.faces, 0, .25))
        self.assertTrue(np.array_equal(pts[0], pts[-1]))
        self.assertTrue(np.array_equal(np.ptp(pts, 0), [4, 6]))
        xyz = np.array([[0., 0., 0.], [2., 4., 2.], [0., 0., 4.]])
        run, = chains(intersect(xyz, np.array([[0, 1, 2], [2, 1, 0]]), 0, 1.))
        np.testing.assert_allclose(run, [[2, 1], [2, 3]])
        self.assertFalse(chains(intersect(xyz, np.array([[0, 1, 2]]), 0, 2.)))

    def test_box_and_ray(self):
        face = np.array([[0, 1, 2]])
        v = np.array([[-5., -5., 0.], [5., -5., 0.], [0., 5., 0.]])
        bound = np.ones(3)
        self.assertEqual(crossing_count(v, face, -bound, bound), 1)
        self.assertEqual(crossing_count(v+[0, 0, 2], face, -bound, bound), 0)
        np.testing.assert_allclose(heights(v, face, 2, [0, 0, 7]), [0])
        np.testing.assert_allclose(heights(v, face[:, ::-1], 2, [0, 0, 7]), [0])
        self.assertEqual(len(heights(v, face, 2, [10, 10, 0])), 0)


def read_dxf(path):
    doc = ezdxf.readfile(path)
    require(doc.units == 4 and not doc.audit().has_errors, path)
    by_layer = defaultdict(list)
    counts = dict(open=0, closed=0, segments=0)
    for item in doc.modelspace():
        require(item.dxftype() == "LWPOLYLINE" and not item.has_arc, path)
        pts = np.array(item.get_points("xy"))
        if item.closed:
            pts = np.vstack([pts, pts[0]])
        require(np.isfinite(pts).all() and np.all(np.any(np.diff(pts, axis=0) != 0, axis=1)),
                "Degenerate polyline")
        counts["closed" if item.closed else "open"] += 1
        counts["segments"] += len(pts)-1
        by_layer[item.dxf.layer].append(pts)
    require(len(by_layer), path)
    return by_layer, dict(counts, layers=len(by_layer))


def plane_edges(s, axis, level):
    # Independent face-edge calculation, using signed distances and
    # symmetric weights rather than the directional production interpolation.
    d = s.vertices[:, axis] - level
    signs = d[s.faces] < 0
    active = s.faces[signs.any(1) & ~signs.all(1)]
    if not len(active):
        return np.empty((0, 2, 2))
    ends = active[:, [[0, 1], [1, 2], [2, 0]]].reshape(-1, 2)
    a, b = ends[(d[ends] < 0).sum(axis=1) == 1].T
    v = np.delete(s.vertices, axis, 1)
    p = (d[b, None]*v[a] - d[a, None]*v[b])/(d[b]-d[a])[:, None]
    pair = p.reshape(-1, 2, 2)
    return pair[np.any(pair.round(8)[:, 0] != pair.round(8)[:, 1], axis=1)]


def section_check(car, root, report):
    names = {"assembly/"+a+str(x)+".dxf" for a, stations in zip("XYZ", STATIONS) for x in stations}
    names |= {name.replace("assembly", "envelope") for name in names
              if name.split("/")[1] not in {"X875.dxf", "X1810.dxf", "X2860.dxf", "Z725.dxf"}}
    names |= {"wheels/factory20-front-r.dxf", "wheels/factory20-rear-r.dxf"}
    require(set(report["sections"]) == names and len(names) == 48, "Section inventory")
    totals = defaultdict(int)
    worst = 0.
    for name in sorted(names):
        path = root / "sections" / name
        if name.startswith("wheels/"):
            axle = "front" if "front" in name else "rear"
            axis, level = 0, 860.021 if axle == "front" else 3595.021
        else:
            axis, level = "XYZ".index(path.stem[0]), float(path.stem[1:])
        saved, count = read_dxf(path)
        require(report["sections"][name] == count, name)
        for key, value in count.items():
            totals[key] += value
        expected = defaultdict(list)
        for i in np.flatnonzero((car.bounds[:, 0, axis] <= level) & (car.bounds[:, 1, axis] >= level)):
            s = car.surfaces[i]
            if name.startswith("wheels/") and not (s.id.startswith(axle+"-wheels-") and s.id.endswith("-r")):
                continue
            if name.startswith("envelope/") and s.entry["source"] not in {"project", "screen"}:
                continue
            cut = plane_edges(s, axis, level)
            if len(cut):
                expected[s.id].append(cut)
        require(saved.keys() == expected.keys(), (name, expected.keys() ^ saved.keys()))
        for k, paths in saved.items():
            left = np.vstack([np.column_stack((p[:-1], p[1:])) for p in paths])
            right = np.concatenate(expected[k]).reshape(-1, 4)
            for a, b in [(left, right), (right, left)]:
                both = np.vstack([b, b[:, [2, 3, 0, 1]]])
                error = cKDTree(both).query(a)[0].max()
                require(error < 2.e-7, (name, k, error))
                worst = max(worst, error)
    print(f"48 DXF sections {dict(totals)}, max paired edge error {worst:.3g} mm", flush=True)


def opening_check(model, car, root):
    folder = root / "references/openings"
    table = read(folder / "index.json")
    motion = read(model / "reports/motion.json")
    playback = read(model / "reports/playback.json")["tracks"]
    require(table["units"] == "mm" and table["fit_verified"] is False and table["sample_interval_deg"] == .1
            and len(table["openings"]) == 6, "Opening schema")
    total = 0
    worst = 0.
    for key, row in table["openings"].items():
        name = key+".dxf"
        layers, counts = read_dxf(folder / name)
        require(row["file"] == name and not counts["open"] and counts["layers"] == len(row["guides"])+1,
                name)
        for guide in [*row["guides"], dict(layer="SAMPLED_HULL", outline=row["envelope"])]:
            path, = layers[guide["layer"]]
            np.testing.assert_allclose(path[:-1], guide["outline"], atol=1.e-8, rtol=0)
        samples = np.array(row["samples"])
        n = int(10*motion["channels"][key]["max"])
        require(len(samples) == 1+n and np.array_equal(samples[:, 0], np.arange(n+1)/10), key)
        total += len(samples)
        records = []
        for k, meta in car.meta.items():
            ch = meta["motion_track"].split("/")[0]
            if ch and (motion["channels"][ch]["parent"] or ch) == key:
                records.append(k)
        require(sorted(records) == sorted(row["components"]), key)
        # Recheck selected positions against every mesh vertex, including
        # the intermediate peak and the first and last sampled rotations.
        ticks = {0, 35, n//2, n, round(row["rearward"]["degrees"]*10)}
        for t in sorted(ticks):
            low, high = np.full(3, np.inf), np.full(3, -np.inf)
            for k in records:
                for s in car.by_id.get(k, []):
                    channel = s.track.split("/")[0]
                    track = motion["channels"][channel]["parent"] or s.track
                    sample = playback[track][t]
                    rotation = Rotation.from_quat(sample[:4])
                    after = s.meta["class"] in {"Bonnet hardware", "Hatch linkage"} or (
                        s.meta["class"] in {"Door hardware", "Pillar hardware"} and
                        any(x in k for x in ("-hinge-", "-check-", "-latch-")))
                    offset = millimetres(s.entry["translation"]) if after else 0.
                    v = rotation.apply(s.vertices-offset)+sample[4:]+offset
                    low = np.minimum(low, v.min(0))
                    high = np.maximum(high, v.max(0))
            error = abs(samples[t, 1:]-np.r_[low, high]).max()
            require(error < .00001, (key, t, error))
            worst = max(worst, error)
    print(f"Six openings, {total} samples, maximum selected full-vertex error {worst:.3g} mm", flush=True)


def cargo_check(model, car, root):
    data = read(root / "reports/cargo-check.json")
    index = read(root / "references/cargo/index.json")
    require(data["vehicle_sha256"] == car.hashes["vehicle_sha256"] and
            data["motion_sha256"] == sha256(model / "reports/motion.json") and
            index["gauge_warning"] == data["gauge_warning"] and len(data["gauges"]) == 5, "Cargo identity")
    for row in data["sections"]:
        path = root / "references/cargo" / row["file"]
        layers, counts = read_dxf(path)
        require(row["sha256"] == sha256(path) and "cargo-load-floor" in layers and
                not counts["open"] and counts["closed"] == row["loops"], row["file"])
    for i in (0, 4):
        gauge = data["gauges"][i]
        lower, upper = np.array(gauge["low_mm"]), np.array(gauge["high_mm"])
        hatch, = car.by_id["closure-structure-liftback-inner-pressing"]
        require(gauge["intersects"] and not gauge["expected_overlap"] and
                ((hatch.vertices > lower) & (hatch.vertices < upper)).all(1).any(), "Cargo interference")
    tracks = read(model / "reports/motion.json")["tracks"]
    require(len(data["clearance_rays"]) == 11, "Cargo spans")
    worst = 0.
    for key, ray in data["clearance_rays"].items():
        for hit in ray["surfaces"]:
            s, = car.by_id[hit["part"]]
            vertices = s.vertices
            if ray["pose"] == "folded" and s.track.startswith("backrest-"):
                step = tracks[s.track][108]
                vertices = Rotation.from_quat(step["q"]).apply(vertices)+step["mm"]
            mesh = trimesh.Trimesh(vertices, s.faces, process=False)
            _, distances, _ = trimesh.proximity.closest_point_naive(mesh, [hit["hit_mm"]])
            require(distances[0] < .00001, (key, hit))
            worst = max(worst, distances[0])
    print(f"Four cargo sections, five gauges, eleven rays, maximum witness error {worst:.3g} mm")


def verify(model, car, root, preview=None):
    report = read(root / "reports/dimensions.json")
    for k, value in dimensions(car, model).items():
        require(report[k] == value, "Drawing metadata " + k)
    require(report["phone_study"] == phone_check(model, car), "Phone neighbourhood")
    text = (root / "dimensions.svg").read_text()
    require(text.startswith("<svg ") and not re.search(r"<(?:script|image|foreignObject|use)\b|\bon\w+\s*=|javascript:", text, re.I),
            "Unsafe drawing")
    svg = ET.fromstring(text)
    require(svg.get("viewBox") == "0 0 1880 1280" and
            {n.get("id") for n in svg.iter() if "id" in n.attrib} ==
            {"p2-view-left", "p2-view-front", "p2-view-plan", "p2-view-rear"}, "Projection groups")
    for q in report["geometry_checks"][:4]:
        require(f'{q["result_mm"]:.1f}' in text and f'{q["target_mm"]:.0f}' in text, "Model or reference missing")
    require(ET.parse(root / "sections/closures.svg").getroot().get("viewBox") == "0 0 4400 3640", "Panel sheet")
    doc = root / "dimensions.pdf"
    book.verify(doc, car.hashes["vehicle_sha256"], preview)
    with fitz.open(doc) as pdf:
        for i, scale in enumerate((20, 15)):
            rects = [d["rect"] for d in pdf[i].get_drawings() if d["items"][0][0] == "re"]
            bars = [r.width/mm for r in rects if abs(r.width/mm-250/scale) < .003]
            require(len(bars) == 4 and abs(sum(bars)-1000/scale) < .005, "Printed calibration")
        require("intersect the closed liftback" in pdf[3].get_text(), "Missing cargo warning")
    cargo_check(model, car, root)
    opening_check(model, car, root)
    section_check(car, root, report)
    print("Project drawing readback passed. No physical fit claim.")


if __name__ == "__main__":
    unittest.main()
