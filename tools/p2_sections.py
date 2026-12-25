"""Validate an exported UZ section in the actual review pose."""

import ezdxf
import numpy as np
from shapely.geometry import Polygon, Point
from p2_geometry import require, sha256
from functools import reduce
from shapely.geometry import GeometryCollection


def symmetric_difference_all(parts):
    return reduce(lambda a, b: a.symmetric_difference(b), parts, GeometryCollection())


def sections(folder, entry, critical):
    source = folder / entry["file"]
    doc = ezdxf.readfile(source)
    audit = doc.audit()
    require(doc.units == 4 and not audit.errors and not audit.fixes, "Bad DXF units or records")
    u, n = np.array([entry["horizontal"], entry["normal"]])
    require(np.allclose(np.cross(u, n), [0, 0, 1], rtol=0, atol=1e-10) and abs(u @ n) < 1e-9, "Frame")
    ref = critical["component_id"]
    parts = {"test-block": [], ref: []}
    for entity in doc.modelspace():
        require(entity.dxftype() == "LWPOLYLINE" and entity.closed, "Open cut")
        p = Polygon(entity.get_points(format="xy"))
        require(p.is_valid and p.area > 0.0, "Degenerate DXF contour")
        parts[entity.dxf.layer].append(p)
    for layer, key, field in [
        ("test-block", "block", "on_candidate_mm"),
        (ref, "component", "on_component_mm"),
    ]:
        rings = parts[layer]
        require(len(rings) == len(entry[key]) > 0, "Wrong DXF ring count")
        for xy in entry[key]:
            poly = Polygon(xy)
            require(min(poly.hausdorff_distance(q) for q in rings) < 0.000001, "Viewer contour drift")
        p = np.array(critical[field])
        require(abs(p @ n - entry["station_mm"]) < 0.00001, "Point misses cut plane")
        require(min(r.exterior.distance(Point(p @ u, p[2])) for r in rings) < 0.00001, "Off-section witness")
    # Odd-even material also handles an inner loop through a window.
    block, panel = (symmetric_difference_all(parts[key]) for key in ("test-block", ref))
    dist = block.distance(panel)
    expected = critical.get("witness_separation_mm", critical.get("material_gap_mm"))
    require(abs(dist - expected) < 1.0e-5, "Separated or hidden witnesses")
    common = block.intersection(panel)
    if "shared" in entry:
        display = symmetric_difference_all([Polygon(chain) for chain in entry["shared"]])
        residual = display.symmetric_difference(common).area
        require(residual < 2e-5, (residual, common.area, display.area))
    return {"sha256": sha256(source), "distance_mm": dist, "axes": entry["axes"], "overlap_mm2": common.area}
