"""Reopen the delivered files independently of the C++ writers. Run on stock package."""

import argparse
import json
from pathlib import Path
import zipfile
import zlib

import numpy as np
from lxml import etree
import trimesh
import pymeshlab as ml


def require(ok, detail):
    if not ok:
        raise RuntimeError(detail)


def open_3mf(path):
    uri = "{http://schemas.microsoft.com/3dmanufacturing/core/2015/02}"
    with zipfile.ZipFile(path) as package:
        require(package.testzip() is None, "Failed 3MF CRC")
        doc = etree.fromstring(package.read("3D/3dmodel.model"))
        require(doc.get("unit") == "millimeter", "3MF units")
        items = doc.findall(f"./{uri}build/{uri}item")
        objects = doc.findall(f"./{uri}resources/{uri}object")
        require(
            len(items) == len(objects) == 1
            and items[0].get("objectid") == objects[0].get("id")
            and not items[0].get("transform"),
            "Unexpected 3MF object layout",
        )
        mesh = objects[0].find(uri + "mesh")
        v = [[float(p.get(k)) for k in ("x", "y", "z")] for p in mesh.find(uri + "vertices")]
        t = [[int(f.get(k)) for k in ("v1", "v2", "v3")] for f in mesh.find(uri + "triangles")]
    return trimesh.Trimesh(vertices=v, faces=t, process=False)


def validate_print(path, expected, steps):
    mesh = open_3mf(path) if path.suffix.lower() == ".3mf" else trimesh.load_mesh(path)
    checks = {
        "watertight": mesh.is_watertight,
        "positive_volume": mesh.is_volume,
        "consistent_winding": mesh.is_winding_consistent,
        "one_body": mesh.body_count == 1,
        "euler_two": mesh.euler_number == 2,
        "finite": np.isfinite(mesh.vertices).all(),
        "positive_area": mesh.area_faces.min() > 0,
        "scale": np.allclose(mesh.extents, expected, atol=0.001, rtol=0),
    }
    ms = ml.MeshSet()
    ms.add_mesh(
        ml.Mesh(
            vertex_matrix=np.ascontiguousarray(mesh.vertices, dtype=np.float64),
            face_matrix=np.ascontiguousarray(mesh.faces, dtype=np.int32),
        )
    )
    ms.apply_filter("compute_selection_by_self_intersections_per_face")
    count = int(ms.current_mesh().face_selection_array().sum())
    checks["no_self_intersections"] = count == 0
    checks = {k: bool(v) for k, v in checks.items()}
    print(path.name, len(mesh.faces), checks, "intersecting faces", count, flush=True)
    require(all(checks.values()), f"{path.name} failed {checks}")
    if steps:
        require(len(mesh.faces) == steps["triangles"], "Face count changed")
    return {
        "faces": len(mesh.faces),
        "extents_mm": mesh.extents.tolist(),
        "checks": checks,
        "intersecting_faces": count,
        "volume_mm3": float(mesh.volume),
    }


def inspect_prints(root):
    prints = json.loads((root / "reports/prints.json").read_text())
    results = {}
    for file in sorted((root / "print").glob("*")):
        if file.suffix.lower() not in (".3mf", ".stl"):
            continue
        rec = prints[file.name.split("-")[0]]
        target = rec["spans_mm" if "full-mm" in file.name else "scaled_spans_mm"]
        results[file.name] = validate_print(file, target, rec)
    require(len(results) == 7, "Expected five 3MFs and both STLs")
    require(
        np.allclose(results["factory20-full-mm.stl"]["extents_mm"], [4606, 1985, 1473], atol=0.001, rtol=0),
        "Stock full-size bounds",
    )
    return results


def check_rims(file):
    from OCP.STEPCAFControl import STEPCAFControl_Reader
    from OCP.TDocStd import TDocStd_Document
    from OCP.TCollection import TCollection_ExtendedString
    from OCP.TDataStd import TDataStd_Name
    from OCP.XCAFDoc import XCAFDoc_DocumentTool, XCAFDoc_ShapeTool
    from OCP.TDF import TDF_LabelSequence
    from OCP.IFSelect import IFSelect_RetDone

    doc = TDocStd_Document(TCollection_ExtendedString("BinXCAF"))
    reader = STEPCAFControl_Reader()
    reader.SetNameMode(True)
    require(reader.ReadFile(str(file)) == IFSelect_RetDone and reader.Transfer(doc), "Wheel CAD metadata")
    st = XCAFDoc_DocumentTool.ShapeTool_s(doc.Main())
    labels = TDF_LabelSequence()
    st.GetShapes(labels)
    group = {}
    for i in range(1, labels.Length() + 1):
        label = labels.Value(i)
        if not XCAFDoc_ShapeTool.IsSimpleShape_s(label):
            continue
        name = TDataStd_Name()
        require(label.FindAttribute(TDataStd_Name.GetID_s(), name), "Lost wheel label")
        group[name.Get().ToExtString()] = XCAFDoc_ShapeTool.GetShape_s(label)
    from OCP.TopAbs import TopAbs_SOLID, TopAbs_FACE
    from OCP.TopExp import TopExp_Explorer
    from OCP.TopoDS import TopoDS
    from OCP.BRepAdaptor import BRepAdaptor_Surface
    from OCP.GeomAbs import GeomAbs_Cylinder

    # The spokes, carrier and barrel now form one pierced forging. Read
    # the through holes from the analytic cylindrical surfaces, in mm.
    stock = file.name == "factory20-wheels.step"
    result = {}
    for axle, x in (("Front", 860.0), ("Rear", 3595.0)):
        for side in "LR":
            product = f"{axle} {'Performance' if stock else 'study'} rim {side}"
            rim = group[product]
            solids = TopExp_Explorer(rim, TopAbs_SOLID)
            require(solids.More(), "Empty rim " + product)
            solids.Next()
            require(not solids.More(), "Multiple rim solids " + product)
            holes = set()
            it = TopExp_Explorer(rim, TopAbs_FACE)
            while it.More():
                surface = BRepAdaptor_Surface(TopoDS.Face_s(it.Current()))
                it.Next()
                if surface.GetType() != GeomAbs_Cylinder:
                    continue
                cyl = surface.Cylinder()
                u, _, v = cyl.Location().Coord()
                if (
                    abs(cyl.Axis().Direction().Y()) > 0.99999
                    and abs(np.hypot(u - x, v - 345.0) - 54.0) < 0.0001
                ):
                    holes.add((round(u - x, 5), round(v - 345.0, 5)))
            require(len(holes) == 5, product + " lug centres")
            angles = np.sort(np.arctan2(*np.array(sorted(holes)).T))
            require(
                np.allclose(np.diff(angles), 2 * np.pi / 5, atol=1.0e-6, rtol=0), product + " angular pitch"
            )
            result[product] = sorted(holes)
    return result


def check_step(file):
    from OCP.STEPControl import STEPControl_Reader
    from OCP.IFSelect import IFSelect_RetDone
    from OCP.BRepBndLib import BRepBndLib
    from OCP.BRepCheck import BRepCheck_Analyzer
    from OCP.BRepAlgoAPI import BRepAlgoAPI_Check
    from OCP.BRepAdaptor import BRepAdaptor_Surface, BRepAdaptor_Curve
    from OCP.Bnd import Bnd_Box
    from OCP.TopExp import TopExp_Explorer
    from OCP.TopoDS import TopoDS
    from OCP.TopAbs import TopAbs_SOLID, TopAbs_FACE, TopAbs_EDGE
    from OCP.GeomAbs import GeomAbs_Cylinder, GeomAbs_Circle, GeomAbs_Plane

    r = STEPControl_Reader()
    require(r.ReadFile(str(file)) == IFSelect_RetDone and r.TransferRoots() > 0, file)
    body = r.OneShape()
    require(BRepCheck_Analyzer(body).IsValid(), file)

    def parts(what):
        it = TopExp_Explorer(body, what)
        while it.More():
            yield it.Current()
            it.Next()

    def bounds(shape):
        b = Bnd_Box()
        BRepBndLib.AddOptimal_s(shape, b, False, False)
        return np.array(b.Get())

    b = bounds(body)
    items = list(parts(TopAbs_SOLID))
    solids = [bounds(s) for s in items]
    for i, s in enumerate(items):
        require(
            BRepAlgoAPI_Check(s, True, True).IsValid(),
            f"Small edge or interference within {file.name} solid {i}",
        )
    result = {
        "valid": True,
        "solids": len(solids),
        "individual_solid_checks": len(items),
        "bounds_mm": b.tolist(),
    }
    if file.name in ("front_disc_reference.step", "rear_disc_reference.step"):
        front = file.name.startswith("front")
        x, r, inner, outer, mount = (
            (860.0, 187.5, 803.0, 838.0, 851.0) if front else (3595.0, 170.0, 810.5, 830.5, 853.5)
        )
        require(
            np.allclose(b, [x - r, inner, 345 - r, x + r, mount, 345 + r], atol=0.001, rtol=0),
            "Disc envelope",
        )
        holes = []
        faces = []
        radius = False
        for face in parts(TopAbs_FACE):
            v = BRepAdaptor_Surface(TopoDS.Face_s(face))
            if v.GetType() == GeomAbs_Plane:
                p = v.Plane()
                if (
                    abs(p.Axis().Direction().Y()) > 0.99999
                    and v.LastUParameter() - v.FirstUParameter() > 2 * r - 10.0
                ):
                    faces.append(p.Location().Y())
            if v.GetType() != GeomAbs_Cylinder:
                continue
            c = v.Cylinder()
            radius |= abs(c.Radius() - r) < 0.00001
            if abs(c.Radius() - 7.9) < 0.00001:
                u, _, z = c.Location().Coord()
                holes.append([u - x, z - 345])
        # The outer cylinders terminate at the two vent openings and
        # chamfers. Use the broad friction *planes* for axial span.
        require(
            radius
            and len(faces) >= 4
            and np.allclose([min(faces), max(faces)], [inner, outer], atol=0.00001, rtol=0),
            "Vented rotor friction faces",
        )
        require(
            len(holes) == 5 and np.allclose(np.linalg.norm(holes, axis=1), 54, rtol=0, atol=0.001),
            "5x108 pattern",
        )
        angles = np.sort(np.arctan2(*np.array(holes).T))
        require(np.allclose(np.diff(angles), 2 * np.pi / 5, atol=1e-7, rtol=0), "Hole spacing")
        result.update(bolt_hole_centres_local_xz_mm=holes, friction_thickness_mm=max(faces) - min(faces))
    elif file.name == "layout.step":
        circles = []
        for edge in parts(TopAbs_EDGE):
            curve = BRepAdaptor_Curve(TopoDS.Edge_s(edge))
            if curve.GetType() == GeomAbs_Circle:
                c = curve.Circle()
                circles.append([*c.Location().Coord(), c.Radius()])
        require(len(circles) == 16, "Missing references")
        for x, y, et, width in [(860, 801, 50, 203.2), (3595, 800.5, 53, 228.6)]:
            for side in (-1, 1):
                for dist, radius in [(y, 352), (y + et, 54), (y - width / 2, 254), (y + width / 2, 254)]:
                    require(
                        any(
                            np.allclose([x, side * dist, 345, radius], c, atol=0.001, rtol=0) for c in circles
                        ),
                        "Datum circle missing",
                    )
        result["reference_circles"] = len(circles)
    else:
        require(len(solids) > 0, "Empty solid layer")
    if file.name.endswith("-wheels.step"):
        result["integral_rim_bores_mm"] = check_rims(file)
    print(file.name, len(solids), "valid solids", flush=True)
    return result


def dxf_check(root):
    import ezdxf
    from shapely.geometry import Polygon

    results = {}
    for p in sorted((root / "sections" / "envelope").glob("*.dxf")):
        doc = ezdxf.readfile(p)
        audit = doc.audit()
        require(doc.units == 4 and not audit.errors and not audit.fixes, "DXF audit " + p.name)
        outlines = []
        for lw in doc.modelspace():
            require(lw.dxftype() == "LWPOLYLINE" and lw.closed, "Open section")
            require(
                lw.dxf.layer == "REFERENCE_ONLY" and lw.dxf.layer in doc.layers, "Missing reference layer"
            )
            poly = Polygon(lw.get_points(format="xy"))
            require(poly.area > 0 and poly.is_valid, "Section crosses itself " + p.name)
            outlines.append(list(poly.bounds))
        require(bool(outlines), "No section contours")
        results[p.name] = outlines
    require(len(results) == 21, "Expected 21 sections")
    ext = results["Y0.dxf"][0]
    require(
        abs(ext[0]) < 0.001 and abs(ext[2] - 4606) < 0.001 and abs(ext[1] - 146) < 0.001,
        "Centre section axes",
    )
    return results


def component_mesh(root, name, record):
    expected = {
        "door-right": "panels-front-door-r", "hood-right": "panels-hood",
        "front-crease": "panels-front-door-r", "rear-crease": "panels-rear-door-r",
    }[name]
    table = json.loads((root / "reports" / "parts.json").read_text())
    (reference,) = [part for part in table["components"] if part["component_id"] == expected]
    require(record["component_id"] == expected and reference["stl"] == record["stl"], "Wrong panel")
    p = root / reference["stl"]
    require(zlib.crc32(p.read_bytes()) == reference["stl_crc32"] == record["stl_crc32"], "Changed panel STL")
    return trimesh.load_mesh(p)


def gauge_check(folder):
    import ezdxf
    from shapely.geometry import Polygon

    p = json.loads((folder / "profile.json").read_text())
    info = p["mesh"]
    r = {name: validate_print(folder / name, info["spans_mm"], info) for name in ("gauge.3mf", "gauge.stl")}
    t = p["local_to_vehicle"]
    rotation = np.array([t[k] for k in "xyz"])
    require(abs(np.linalg.det(rotation) - 1) < 1e-9, "Gauge frame handedness")
    body = trimesh.load_mesh(folder / "gauge-in-place-mm.stl")
    step = check_step(folder / "gauge-in-place.step")
    require(
        np.allclose(body.bounds.flatten(), step["bounds_mm"], atol=0.001, rtol=0), "Gauge STEP/STL mismatch"
    )
    spans = abs(rotation.T @ np.array(info["spans_mm"]))
    r["gauge-in-place-mm.stl"] = validate_print(folder / "gauge-in-place-mm.stl", spans, info)
    r["cad"] = step
    doc = ezdxf.readfile(folder / "gauge.dxf")
    audit = doc.audit()
    (loop,) = doc.modelspace()
    border = Polygon(loop.get_points(format="xy"))
    require(
        doc.units == 4 and not audit.errors and not audit.fixes and loop.closed and border.is_valid,
        "Gauge DXF",
    )
    require(abs(border.area * p["thickness_mm"] - info["volume_mm3"]) < 0.005, "Gauge DXF area")
    # Test every sample against the actual placed STL after recovering its
    # local axes. Distances reported here are file-to-file, not physical fit.
    local = trimesh.Trimesh(
        vertices=(body.vertices - t["origin_mm"]) @ rotation.T, faces=body.faces, process=False
    )
    vals = p["samples"]
    z = np.array([row["outermost_mm"] for row in vals])
    x = np.array([row["travel_mm"] - p["start_mm"] for row in vals])
    query = np.c_[x, z - z.min(), np.full_like(x, p["thickness_mm"] / 2)]
    error = trimesh.proximity.closest_point(local, query)[1].max()
    require(error < 0.001, "Placed contact profile lost samples")
    r["max_sample_to_placed_mesh_mm"] = float(error)
    r["sample_count"] = len(vals)
    part = p["contact_surface"]
    source = component_mesh(folder.parent.parent, folder.name, part)
    # Recast all three station rays for every profile coordinate. The
    # through-width maximum can lie between these rays on a ridge.
    probes = np.array(p["band"]["depths_at_stations_mm"])
    origins = np.array([[station, 0.0, 0.0] for val in vals for station in probes])
    v, w = (2, 1) if p["view"] == "right" else (1, 2)
    origins[:, v] = np.repeat([val["travel_mm"] for val in vals], len(probes))
    origins[:, w] = source.bounds[1, w] + 10
    directions = np.zeros_like(origins)
    directions[:, w] = -1
    loc, index, _ = source.ray.intersects_location(origins, directions, multiple_hits=False)
    expected = np.array([d for val in vals for d in val["depths_mm"]])
    require(len(set(index)) == len(origins), "Gauge rays missed installed panel")
    ray_error = np.max(np.abs(loc[:, w] - expected[index]))
    require(ray_error < 1.0e-4, "Profile samples differ from their installed STL")
    edge = np.array([row["edge_mm"] for row in vals])
    require(np.min(edge - z) >= -1.0e-6, "Gauge edge is inside panel")
    require(np.max(np.abs(edge - z - (edge - z).mean())) < 1.0e-6, "Gauge lift must be constant")
    r.update(
        component_id=part["component_id"],
        rays=len(index),
        max_ray_error_mm=float(ray_error),
        min_edge_minus_surface_mm=float((edge - z).min()),
    )
    return r


def patch_check(root):
    """Check the reopened demo patches at off-grid points and worst case."""
    import ezdxf
    from OCP.BRepAdaptor import BRepAdaptor_Surface
    from OCP.IFSelect import IFSelect_RetDone
    from OCP.STEPControl import STEPControl_Reader
    from OCP.TopAbs import TopAbs_FACE
    from OCP.TopExp import TopExp_Explorer
    from OCP.TopoDS import TopoDS

    checks = {}
    for name in ("door-right", "hood-right"):
        path = root / "surface-examples" / name
        data = json.loads((path / "deviation.json").read_text())
        member = data["panel"]["member"]
        source = component_mesh(root, name, member)
        require(
            data["source_file"] == Path(member["stl"]).name and not data["fit_verified"], "Patch provenance"
        )
        spec = data["region"]
        lo, hi = [np.array(spec[k], dtype=float) for k in ("minimum_mm", "maximum_mm")]
        u, v, w = ["xyz".index(c) for c in spec["plane"] + data["depth_axis"]]
        spacing = np.array(data["actual_grid_spacing_mm"])
        nu, nv = np.rint((hi - lo)[[u, v]] / spacing).astype(int)
        drawing = ezdxf.readfile(path / "survey-grid.dxf")
        audit = drawing.audit()
        require(
            drawing.units == 4
            and not audit.errors
            and not audit.fixes
            and len(drawing.modelspace()) == nu * (nv + 1) + nv * (nu + 1),
            "Grid DXF failed",
        )
        rd = STEPControl_Reader()
        require(
            rd.ReadFile(str(path / "survey-patch.step")) == IFSelect_RetDone and rd.TransferRoots() == 1,
            "Open CAD patch",
        )
        faces = TopExp_Explorer(rd.OneShape(), TopAbs_FACE)
        require(faces.More(), "Missing surface")
        surface = BRepAdaptor_Surface(TopoDS.Face_s(faces.Current()))
        faces.Next()
        require(
            not faces.More() and surface.UDegree() == 1 and surface.VDegree() == 1,
            "Expected one bilinear sheet",
        )
        # Independently locate heights on the model STL between regular samples.
        origins = np.random.default_rng(2024).uniform(lo, hi, size=(500, 3))
        origins[:, w] = hi[w] + 1
        directions = np.zeros_like(origins)
        directions[:, w] = -1
        xyz, indices, _ = source.ray.intersects_location(origins, directions, multiple_hits=False)
        require(
            len(set(indices)) == len(origins) and np.all(xyz[:, w] >= lo[w]), "Missed underlying triangles"
        )

        def deviation(p):
            i, j = (p - lo)[[u, v]] / spacing
            q = np.array(surface.Value(float(i), float(j)).Coord())
            require(np.linalg.norm((q - p)[[u, v]]) < 1e-6, "STEP patch axes moved")
            return float(q[w] - p[w])

        observed = max(abs(deviation(p)) for p in xyz)
        reported = data["max_absolute_depth_error_mm"]
        peak = deviation(np.array(data["worst_input_point_mm"]))
        require(
            abs(data["signed_depth_error_there_mm"] - peak) < 1e-6
            and observed <= reported + 1e-6
            and reported <= spec["max_error_mm"],
            "Patch error mismatch",
        )
        checks[name] = {
            "scope": "Model-derived example. No physical survey.",
            "rays": len(xyz),
            "dxf_lines": len(drawing.modelspace()),
            "grid_points": data["grid_points"],
            "sampled_max_absolute_mm": observed,
            "reopened_worst_point_signed_mm": peak,
            "cpp_max_absolute_mm": reported,
        }
        print(name, checks[name], flush=True)
    return checks


def data(path):
    return json.loads(path.read_bytes())


def digest(path):
    import hashlib

    with path.open("rb") as reader:
        return hashlib.file_digest(reader, "sha256").hexdigest()


def check_reference_files(root):
    """Reopen reference sheets, brake rotors and complete wheel layers with a second OCCT reader."""
    files = ["layout.step", "base-envelope.step", "front_disc_reference.step", "rear_disc_reference.step"]
    files.extend(wheel["id"] + "-wheels.step" for wheel in data(root / "reports/wheels.json"))
    result = {}
    for item in files:
        path = root / "cad" / item
        result[item] = check_step(path)
        result[item]["sha256"] = digest(path)
    return result


def step_inventory(root, refs):
    # The independent p2_native reader covers all installed analytic
    # products in XCAF, including placement, labels and volume. It writes
    # per-part planar cuts. section-check.py compares them with mesh DXFs.
    reports = root / "reports"
    cad = root / "cad"
    table = data(reports / "step.json")
    by_name = {r["file"]: r for r in table}
    require(
        len(table) == len(by_name) and by_name.keys() == {p.name for p in cad.glob("*.step")},
        "STEP inventory",
    )
    for name, r in by_name.items():
        require(r["valid"] and (cad / name).stat().st_size > 100, "Invalid native file " + name)
        if name != "layout.step":
            require(r["solids"] > 0 and len(set(r["products"])) == r["solids"], "Solid count " + name)
        if name in refs:
            rr = refs[name]
            require(
                rr["valid"] and rr["solids"] == r["solids"] and rr["sha256"] == digest(cad / name),
                "Reference readback changed " + name,
            )
            require(
                np.allclose(rr["bounds_mm"], r["min_mm"] + r["max_mm"], atol=0.001, rtol=0), name + " bounds"
            )
    car = by_name["vehicle.step"]
    n = car["solids"]
    require(
        set(by_name["body-and-discs.step"]["products"]).isdisjoint(
            by_name["factory20-wheels.step"]["products"]
        )
        and sorted(by_name["body-and-discs.step"]["products"] + by_name["factory20-wheels.step"]["products"])
        == sorted(car["products"]),
        "Vehicle assembly or wheels do not match the installed native modules",
    )
    require(
        np.allclose(car["min_mm"] + car["max_mm"], [0, -992.5, 0, 4606, 992.5, 1473], atol=0.001, rtol=0),
        "STEP size",
    )
    native = data(reports / "native-sections.json")
    require(
        native["errors"] == [] and native["product_count"] == len(native["products"]) == n,
        "Native inspection",
    )
    require(
        sorted(p["product"] for p in native["products"].values()) == sorted(car["products"]), "Native labels"
    )
    comp = data(reports / "section-comparison.json")
    require(
        not comp["discrepancies"] and comp["products"] == n and comp["loops_compared"] > 0,
        "Native section comparison",
    )
    static = data(reports / "native-static.json")
    require(
        static["products"] == n
        and static["pairs"] == n * (n - 1) // 2
        and static["screen_only"] is False
        and not any(static[k] for k in ["common_bodies", "errors", "unchecked", "warnings"]),
        "Native intersection",
    )
    index = data(root / "parts/step-index.json")
    require(
        index["fit_verified"] is False and index["units"] == "mm" and index["wheel"] == "factory20",
        "Per-part CAD metadata",
    )
    require(index["native_files"] + index["faceted_files"] == index["unique_files"], "Per-part CAD totals")
    return {
        "assembly_solids": n,
        "native_modules": len(by_name),
        "reopened_references": refs,
        "native_static_pairs": static["pairs"],
        "step_mesh_section_pairs": comp["loops_compared"],
        "max_sampled_step_mesh_section_delta_mm": comp["max_sampled_separation_mm"],
        "individual_steps": {k: index[k] for k in ("native_files", "faceted_files", "unique_files")},
    }


def installed(root):
    # Unpack the actual serialized coordinates in one component at a time.
    from p2_geometry import glb

    reports = root / "reports"
    catalog = data(reports / "parts.json")
    count = catalog["component_count"]
    audit = data(reports / "parts-check.json")
    vehicle = audit["vehicle"]
    require(
        catalog["wheel"] == audit["stock"] == "factory20" and catalog["fit_verified"] is False,
        "Expected the MY24 PPP stock package",
    )
    require(
        vehicle["objects"] == audit["stl"]["files"] == audit["3mf"]["factory20"]["parts"] == count,
        "Component inventory",
    )
    require(vehicle["sha256"] == digest(root / "vehicle.glb"), "Vehicle changed after inspection")
    require(audit["3mf"]["factory20"]["sha256"] == digest(root / "parts/P2-assembled-mm.3mf"), "3MF changed")
    require(
        audit["static"]["factory20"]["pairs"] == count * (count - 1) // 2
        and not any(s["overlaps"] for s in audit["static"].values()),
        "Static mesh contact",
    )
    for name, layer in audit["layers"].items():
        require(layer["sha256"] == digest(root / "layers" / (name + ".glb")), "Changed layer " + name)
    bounds = np.array([[np.inf] * 3, [-np.inf] * 3])
    body = bounds.copy()
    total = 0
    for p in glb(root / "vehicle.glb"):
        total += 1
        extent = np.stack([p.vertices.min(axis=0), p.vertices.max(axis=0)])
        bounds[0] = np.minimum(bounds[0], extent[0])
        bounds[1] = np.maximum(bounds[1], extent[1])
        if p.meta["class"] == "Panels":
            body[0] = np.minimum(body[0], extent[0])
            body[1] = np.maximum(body[1], extent[1])
    require(
        total == count and np.allclose(bounds, [[0, -992.5, 0], [4606, 992.5, 1473]], atol=0.001, rtol=0),
        "Vehicle bounds",
    )
    cuts = data(reports / "installed-check.json")
    require(
        cuts["max_sampled_3d_mm"] <= cuts["max_3d_allowed_mm"] and cuts["samples"] > 0, "Installed sections"
    )
    motion = data(reports / "tests/motion-check.json")
    require(
        motion["passed"]
        and not motion["overlaps"]
        and motion["glb_sha256"] == vehicle["sha256"]
        and motion["motion_sha256"] == digest(reports / "motion.json"),
        "Motion inputs or overlap",
    )
    pack = data(reports / "pack-display.json")
    require(
        not pack["hits"] and pack["pairs"] == pack["parts"] * (pack["parts"] - 1) // 2, "Pack display path"
    )
    return {
        "installed": vehicle,
        "vehicle_bounds_mm": bounds.tolist(),
        "outer_panel_bounds_mm": body.tolist(),
        "mesh_pairs": audit["static"]["factory20"]["pairs"],
        "sections": cuts["samples"],
        "pack_display_pairs": pack["pairs"],
        "motion_tests": motion["total_booleans"],
    }


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("folder", type=Path, nargs="?", default=Path("out/P2-v2"))
    ap.add_argument(
        "--references-only",
        action="store_true",
        help="Reopen reference files and wheel assemblies now for later verification",
    )
    args = ap.parse_args()
    root = args.folder
    reports = root / "reports"
    ref = reports / "reference-readback.json"
    if args.references_only or not ref.exists():
        refs = check_reference_files(root)
        ref.write_text(json.dumps(refs, indent=2, allow_nan=False) + "\n")
        if args.references_only:
            return
    else:
        refs = data(ref)
    require(
        set(refs)
        == {
            "layout.step",
            "base-envelope.step",
            "front_disc_reference.step",
            "rear_disc_reference.step",
            "factory20-wheels.step",
            "square20-wheels.step",
            "study19-wheels.step",
            "study21-wheels.step",
        },
        "Expected reference and wheel inventory",
    )
    result = {
        "scope": "Digital exchange, topology and unit checks. No vehicle or physical print test.",
        "fit_verified": False,
        "units": "mm",
    }
    result["vehicle"] = installed(root)
    result["step"] = step_inventory(root, refs)
    result["stock_print_and_studies"] = inspect_prints(root)
    result["envelope_section_bounds"] = dxf_check(root)
    meta = data(reports / "dimensions.json")
    result["base_envelope"] = validate_print(
        root / "layers/base-envelope-mm.stl", meta["body_without_trim"]["spans_mm"], meta["body_without_trim"]
    )
    result["surface_examples"] = patch_check(root)
    from gauge_native import verify as native_gauges

    result["gauges"] = {name: gauge_check(root / "gauges" / name) for name in ("door-right", "hood-right", "front-crease", "rear-crease")}
    result["smooth_panel_gauges"] = native_gauges(root)
    (reports / "readback.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print("Combined stock readback passed.")


if __name__ == "__main__":
    main()
