"""Reopen the project-only deliverables. Use --bundle, --project and --out from project_profiles.py."""

import argparse
from pathlib import Path
import runpy
import tempfile
from xml.etree import ElementTree as ET
from zipfile import ZipFile

import ezdxf
import numpy as np
import pymupdf as pdf
import shapely as sh
import trimesh
from scipy.spatial import cKDTree

import validate
import worksheet
from p2_geometry import require, solid
from project_profile_model import Project, read

COUPON = runpy.run_path(str(Path(__file__).with_name("coupon-check.py")))
MM = 72 / 25.4
BANDS = {
    "door-right": (1900, 465, 645, 0.50, 0.06),
    "hood-right": (860, 400, 580, 0.50, 0.06),
    "front-crease": (2060, 805, 985, 0.25, 0.08),
    "rear-crease": (2990, 840, 1020, 0.25, 0.08),
}


def match(got, expected, tolerance, description):
    a, b = np.asarray(got), np.asarray(expected)
    require(a.shape == b.shape, "Wrong size " + description)
    error = np.max(abs(a - b))
    require(error < tolerance, f"{description}: {error} >= {tolerance}")
    return float(error)


def cast(mesh, points, axis):
    origins = points.copy()
    origins[:, axis] = 1500
    direction = np.zeros_like(origins)
    direction[:, axis] = -1
    hits, indices, _ = mesh.ray.intersects_location(origins, direction, multiple_hits=False)
    require(len(set(indices)) == len(points), "Uncovered panel")
    return hits[np.argsort(indices), axis]


def check_gauge(root, project, name, no_step):
    folder = root / "gauges" / name
    p = read(folder / "profile.json")
    station, lo, hi, pitch, lift = BANDS[name]
    require((p["station_mm"], p["start_mm"], p["end_mm"], p["sample_step_mm"],
             p["placement"]["stand_off_mm"]) == BANDS[name], "Gauge station " + name)
    require(p["source"].startswith("Reconstructed") and p["units"] == "mm" and p["thickness_mm"] == 4
            and p["edge"]["verification"]["min_edge_minus_outermost_mm"] >= lift, "Gauge width or placement")
    flat = trimesh.load_mesh(folder / "gauge.stl", process=False)
    same = validate.open_3mf(folder / "gauge.3mf")
    match(flat.triangles, same.triangles, 1e-7, "STL vs 3MF")
    match(flat.extents[[0, 2]], [180, 4], 1e-5, "Gauge length and thickness")
    # Independent of the installed solid checks above, trace the project GLB
    # directly, including the two outer planes. Its coordinates are in metres.
    tri = project.triangles(p["contact_surface"]["component_id"])
    view = trimesh.Trimesh(tri.reshape(-1, 3), np.arange(tri.size // 3).reshape(-1, 3), process=False)
    t, d = (2, 1) if p["view"] == "right" else (1, 2)
    points = np.zeros((3 * len(p["samples"]), 3))
    points[:, 0] = np.tile([station - 2, station, station + 2], len(p["samples"]))
    points[:, t] = np.repeat([s["travel_mm"] for s in p["samples"]], 3)
    expected = np.array([s["depths_mm"] for s in p["samples"]]).ravel()
    error = match(cast(view, points, d), expected, 0.0001, "GLB vs gauge")
    # Manifold may reorder faces during the installed warp. Establish a
    # vertex bijection before comparing the full face sets.
    frame = p["local_to_vehicle"]
    matrix = np.array([frame[c] for c in "xyz"])
    installed = folder / "gauge-in-place-mm.stl"
    placed = trimesh.load_mesh(installed)
    unique = trimesh.load_mesh(folder / "gauge.stl")
    distance, index = cKDTree(placed.vertices).query(unique.vertices @ matrix + frame["origin_mm"])
    require(distance.max() < 0.0003 and len(set(index)) == len(unique.vertices) == len(placed.vertices)
            and set(map(tuple, np.sort(index[unique.faces], axis=1))) == set(map(tuple, np.sort(placed.faces, axis=1))),
            "Installed gauge geometry changed")
    if no_step:
        require("cad" not in p and not list(folder.glob("*.step")), "Preview gauge contains CAD")
        for ext in ("3mf", "stl"):
            validate.validate_print(folder / ("gauge." + ext), p["mesh"]["spans_mm"], p["mesh"])
        validate.validate_print(installed, abs(matrix.T @ flat.extents), p["mesh"])
        panel = validate.component_mesh(root, name, p["contact_surface"])
        stl_error = match(cast(panel, points, d), expected, 0.0001, "STL vs gauge")
    else:
        stl_error = validate.gauge_check(folder)["max_ray_error_mm"]
    print(f"{name}: {len(points)} rays per mesh, STL {stl_error:.3g} mm, "
          f"GLB {error:.8f} mm, thickness {flat.extents[2]:g} mm")


def check_paper(root):
    for file, sheets, strips, bars in (
        ("print-at-100-percent.pdf", 2, ("door-right", "hood-right"), [(100, 0)]),
        ("door-creases.pdf", 1, ("front-crease", "rear-crease"), [(0, 100), (50, 0)]),
    ):
        with pdf.open(root / "gauges" / file) as doc:
            require(len(doc) == sheets and all(tuple(p.rect) == (0, 0, 792, 612) for p in doc), "Letter sheets")
            if sheets == 2:
                require(not any(worksheet.fields(doc[1]).values()), "Expected 60 blank fields")
            drawings = doc[0].get_drawings()
            lengths = np.array([(d["rect"].width, d["rect"].height) for d in drawings]) / MM
            for bar in bars:
                require(abs(lengths - bar).max(axis=1).min() < 0.001, "Missing scale check")
            outlines = [d for d in drawings if len(d["items"]) > 300]
            require(len(outlines) == 2, "Both profiles required")
            polygons = []
            for name, path in zip(strips, outlines):
                xy = np.array([list(edge[1]) for edge in path["items"]]) / MM
                require((xy >= 8).all() and (xy <= [271.4, 207.9]).all(), "Print margin")
                polygons.append(sh.Polygon(xy))
                if sheets == 1:
                    xy = xy[:, ::-1] * ([1, -1] if name == "front-crease" else [-1, 1])
                drawing = ezdxf.readfile(root / "gauges" / name / "gauge.dxf")
                loop, = drawing.modelspace()
                require(drawing.units == 4 and loop.closed and not drawing.audit().has_errors, "Gauge DXF")
                err = match(xy - xy.min(0), loop.get_points("xy"), 0.0001, "PDF vs DXF " + name)
                print(f"{name}: {len(xy)} paper vertices, max DXF difference {err:.8f} mm")
            require(all(p.is_valid for p in polygons) and polygons[0].distance(polygons[1]) > 5, "Paper cuts")


def visible(mesh, box, axes):
    # Find the foremost triangle at an interior point of each clipped face.
    # Then compare affine depths at every overlap vertex, including the
    # intersections of triangle edges. No generator group IDs are used.
    d = axes[2]
    tri = mesh.triangles[mesh.face_normals[:, d] > 0.001][:, :, axes]
    candidates = sh.polygons(tri[:, :, :2])
    tri = tri[sh.intersects(candidates, box)]
    clip = sh.intersection(sh.polygons(tri[:, :, :2]), box)
    good = sh.area(clip) > 1e-10
    polygon, coeff = COUPON["faces"](tri[good])
    uv = sh.get_coordinates(sh.point_on_surface(clip[good]))
    xyz = np.zeros((len(uv), 3))
    xyz[:, axes[:2]] = uv
    front = cast(mesh, xyz, d)
    depth = (uv * coeff[:, :2]).sum(1) + coeff[:, 2]
    keep = abs(front - depth) < 1e-6
    return polygon[keep], coeff[keep]


def check_coupon(root, project, name, no_step):
    folder = root / "coupons" / name
    doc = read(folder / "coupon.json")
    panel = doc["source"]["sheet"]
    component = "panels-front-door-r" if name == "door-right" else "panels-hood"
    require(panel["component_id"] == component and doc["source"]["kind"] == "part"
            and panel["stl_crc32"] == project.rows[component]["stl_crc32"]
            and doc["scale"] == 1 and doc["units"] == "mm" and doc["min_backing_mm"] == 3.2, "Coupon identity")
    mesh = trimesh.load_mesh(project.bundle / panel["stl"], process=False)
    axes = [0, 2, 1] if name == "door-right" else [0, 1, 2]
    region = doc["region"]
    lo, hi = np.array([region["minimum_mm"], region["maximum_mm"]])[:, axes]
    match((hi - lo)[:2], [180, 180], 1e-6, "Coupon footprint")
    box = sh.box(*lo[:2], *hi[:2])
    source = visible(mesh, box, axes)
    patch = root / "surface-examples" / name
    grid = read(patch / "survey-patch.json")
    survey = read(patch / "deviation.json")
    if no_step:
        require("cad" not in grid and not list(patch.glob("*.step")), "Preview patch contains CAD")
        drawing = ezdxf.readfile(patch / "survey-grid.dxf")
        require(drawing.units == 4 and len(drawing.modelspace()) == 16380
                and not drawing.audit().has_errors, "Preview grid DXF")
    require(survey["region"] == region and survey["panel"]["member"] == panel
            and grid["panel"]["member"] == panel and region["max_error_mm"] == 0.1
            and survey["max_absolute_depth_error_mm"] <= region["max_error_mm"]
            and len(source[0]) == survey["selected_triangles"] == doc["source"]["surface_polygons"],
            "Coupon/grid mismatch")
    points = np.array([p["point_mm"] for p in grid["points"]])
    require(len(points) == 8281, "2 mm survey grid")
    csv = np.loadtxt(patch / "sampled-grid.csv", delimiter=",", skiprows=1, usecols=[3, 4, 5])
    match(csv, points, 1e-8, "Survey CSV")
    grid_error = match(cast(mesh, points, axes[2]), points[:, axes[2]], 1e-6, "First-hit grid")
    contact = []
    integral = 0
    for hand, sign, count in (("positive", 1, 1), ("negative", -1, 2)):
        spec = doc[hand]
        pose = spec["bed_to_vehicle"]
        matrix = np.array([pose[c] for c in "xyz"])
        require(np.array_equal(matrix @ matrix.T, np.eye(3)) and np.linalg.det(matrix) == 1
                and matrix[2, axes[2]] == sign and spec["index_pips"] == count, "Handedness or marks")
        for ext in ("3mf", "stl"):
            summary = validate.validate_print(folder / (hand + "." + ext), spec["spans_mm"], spec)
            require(abs(summary["volume_mm3"] - spec["volume_mm3"]) < 0.12, "Flat volume changed")
        flat = validate.open_3mf(folder / (hand + ".3mf"))
        stl = trimesh.load_mesh(folder / (hand + ".stl"), process=False)
        match(flat.triangles, stl.triangles, 1e-7, "Coupon STL vs 3MF")
        placed = folder / (hand + "-in-place-mm.stl")
        validate.validate_print(placed, abs(matrix.T @ flat.extents), spec)
        match(flat.triangles @ matrix + pose["origin_mm"], trimesh.load_mesh(placed, process=False).triangles,
              0.0003, "Coupon placement")
        match(flat.bounds[0], [0, 0, 0], 1e-6, "Print origin")
        match(flat.extents[:2], [180, 180], 1e-6, "Coupon spans")
        top = flat.triangles[flat.face_normals[:, 2] > 0.001]
        backing = top[:, :, 2].min()
        require(abs(backing - 3.2) < 1e-5, "Backing depth")
        marks = flat.vertices[(flat.vertices[:, 2] > 0) & (flat.vertices[:, 2] < 3)]
        require(len(marks) == count * 32 and abs(marks[:, 2] - 0.6).max() < 1e-5, "Pip depth")
        cover = COUPON["faces"]((top @ matrix + pose["origin_mm"])[:, :, axes])
        require(sh.symmetric_difference(sh.union_all(cover[0]), box).area < 0.001, "Incomplete sample")
        error = COUPON["compare"](cover, source, box)
        contact.append(cover)
        integral += spec["volume_before_marking_mm3"]
        print(f"{name} {hand}: backing {backing:.6f} mm before marks, {count} recesses, "
              f"contact peak {error['max_absolute_mm']:.8f} mm")
    require(abs(integral - box.area * doc["mated_height_mm"]) < 0.001, "Complementary volume")
    pair = COUPON["compare"](*contact, box)
    print(f"{name}: {len(points)} grid points, max {grid_error:.3g} mm, "
          f"{pair['coverage_mm2']:.4f} mm2 pair, peak mismatch {pair['max_absolute_mm']:.8f} mm")


def check_gap(root, project):
    folder = root / "parts/door-gap-proof"
    report = read(folder / "origin.json")
    require(report["vehicle_point_equals_print_point_plus_mm"] == [2370, -940, 697]
            and report["crop_spans_mm"] == [150, 110, 100] and report["scale"] == 1, "Gap frame")
    drawing = ezdxf.readfile(folder / "mid-height.dxf")
    require(drawing.units == 4 and not drawing.audit().has_errors, "Gap DXF")
    sections = {line.dxf.layer: line for line in drawing.modelspace()}
    with ZipFile(folder / "both-edges-mm.3mf") as package:
        require(package.testzip() is None, "3MF CRC")
        model = ET.fromstring(package.read("3D/3dmodel.model"))
    for node in model.iter():
        node.tag = node.tag.split("}")[-1]
        require("transform" not in node.attrib, "Gap assembly moved")
    items = model.findall("./build/item")
    objects = {item.get("id"): item for item in model.findall("./resources/object")}
    require(model.get("unit") == "millimeter" and len(items) == 1 and len(objects) == 5, "Gap assembly")
    parent = objects[items[0].get("objectid")]
    groups = parent.findall("./components/component")
    require(len(groups) == 2 and len(sections) == 2, "Gap child count")
    bodies = []
    for group, end in zip(groups, ("front", "rear")):
        link, = objects[group.get("objectid")].findall("./components/component")
        obj = objects[link.get("objectid")]
        part = f"panels-{end}-door-l"
        require(obj.get("partnumber") == part, "Gap ID")
        points = np.array([[float(v.get(c)) for c in "xyz"] for v in obj.findall(".//vertex")])
        faces = np.array([[int(f.get(c)) for c in ("v1", "v2", "v3")] for f in obj.findall(".//triangle")])
        body = solid(points, faces)
        bodies.append(body)
        path = folder / (end + "-door-l.stl")
        validate.validate_print(path, np.ptp(points, axis=0), None)
        match(points[faces], trimesh.load_mesh(path, process=False).triangles, 1e-7, "Gap STL vs assembly")
        require(points.min() >= 0 and (points <= [150, 110, 100]).all() and np.ptp(points[:, 2]) == 100, "Crop")
        original = trimesh.load_mesh(project.bundle / project.rows[part]["stl"])
        distances = trimesh.proximity.closest_point(original, points + report["vehicle_point_equals_print_point_plus_mm"])[1]
        require(distances.max() < 0.0001, "Crop left installed skin")
        loop, = body.slice(50).to_polygons()
        curve = sections[part]
        require(curve.closed and sh.Polygon(loop).hausdorff_distance(sh.Polygon(curve.get_points("xy"))) < 0.0001,
                "Gap section")
    gap = bodies[0].min_gap(bodies[1], 20.0)
    require(0 < gap < 20 and abs(gap - report["digital_minimum_separation_mm"]) < 1e-7, "Door separation")
    print(f"Left doors: {gap:.8f} mm model gap, two child meshes, one build item, Z50 section")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("project", "bundle", "out"):
        parser.add_argument("--" + arg, type=Path, required=True)
    parser.add_argument("--no-step", action="store_true", help="Verify a preview without CAD")
    args = parser.parse_args()
    root = args.out.resolve()
    model = Project(args.project, args.bundle)
    list(model.panels())
    reports = [root / "parts/door-gap-proof/origin.json"]
    for folder in ("gauges", "coupons", "surface-examples"):
        reports.extend((root / folder).glob("*/*.json"))
    require(len(reports) == 11, "Unexpected report inventory")
    for path in reports:
        report = read(path)
        require(report["inputs_sha256"] == model.inputs and report["fit_verified"] is False, "Stale " + path.name)
    # Existing component checks expect one combined directory. Use a
    # disposable view without modifying the bundle or generated products.
    with tempfile.TemporaryDirectory() as tmp:
        view = Path(tmp)
        for name in ("parts", "reports", "surface-examples", "gauges"):
            source = args.bundle.resolve() if name in ("parts", "reports") else root
            (view / name).symlink_to(source / name, target_is_directory=True)
        for name in BANDS:
            check_gauge(view, model, name, args.no_step)
        if not args.no_step:
            validate.patch_check(view)
    for name in ("door-right", "hood-right"):
        check_coupon(root, model, name, args.no_step)
    check_gap(root, model)
    check_paper(root)
    print("Project profiles passed. Digital checks only. No physical fit determination.")


if __name__ == "__main__":
    main()
