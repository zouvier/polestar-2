"""Check installed contour gauges against the smooth STEP skins.

All coordinates are millimetres. The first axis runs across the thickness
of the gauge, the second points out from the body and the third follows the
sampled contour. The signed result is a directional gap within the band.
It is neither a shortest distance nor a tolerance on the physical vehicle.
"""

from pathlib import Path
import json
import numpy as np
from OCP.Bnd import Bnd_Box
from OCP.BRepAdaptor import BRepAdaptor_Curve, BRepAdaptor_Surface
from OCP.BRepBndLib import BRepBndLib
from OCP.BRepClass3d import BRepClass3d_SolidClassifier
from OCP.GeomAbs import GeomAbs_Line, GeomAbs_Plane
from OCP.TopAbs import TopAbs_EDGE, TopAbs_IN, TopAbs_OUT
from OCP.gp import gp_Pnt
from p2_geometry import require, sha256
from OCP.STEPControl import STEPControl_Reader
from OCP.IFSelect import IFSelect_RetDone
from OCP.BRepAdaptor import BRepAdaptor_Surface
from OCP.BRepCheck import BRepCheck_Analyzer
from OCP.TopExp import TopExp_Explorer
from OCP.TopAbs import TopAbs_FACE, TopAbs_SOLID
from OCP.TopoDS import TopoDS
from OCP.GeomAbs import GeomAbs_BSplineSurface
from OCP.GeomConvert import GeomConvert_BSplineSurfaceToBezierSurface


def read_shape(path):
    reader = STEPControl_Reader()
    require(reader.ReadFile(str(path)) == IFSelect_RetDone and reader.TransferRoots(), f"Cannot read {path}")
    shape = reader.OneShape()
    solids = list(children(shape, TopAbs_SOLID))
    require(len(solids) == 1 and BRepCheck_Analyzer(shape).IsValid(), f"Expected one solid in {path}")
    return solids[0]


def children(s, k):
    e = TopExp_Explorer(s, k)
    while e.More():
        yield e.Current()
        e.Next()


def xyz_bounds(face, axes):
    box = Bnd_Box()
    BRepBndLib.AddOptimal_s(face, box, False, False)
    ends = np.array(box.Get()).reshape(2, 3) @ axes.T
    return ends.min(0), ends.max(0)


def supports(skin, axes, start, end):
    """Reject any intersecting support for which the bound is inapplicable.

    Cover all *untrimmed* surface spans at relevant stations. Over-coverage
    can reduce the claimed gap, but cannot hide a nearer trimmed face.
    """
    count = 0
    for face in children(skin, TopAbs_FACE):
        face = TopoDS.Face_s(face)
        lo, hi = xyz_bounds(face, axes)
        if (hi[[0, 2]] < start).any() or (lo[[0, 2]] > end).any():
            continue
        surf = BRepAdaptor_Surface(face)
        require(surf.GetType() == GeomAbs_BSplineSurface, "Unsupported face inside gauge window")
        bs = surf.BSpline()
        require(
            bs.UDegree() == bs.VDegree() == 3 and not (bs.IsURational() or bs.IsVRational()),
            "Expected non-rational bicubic host",
        )
        split = GeomConvert_BSplineSurfaceToBezierSurface(bs)
        for u in range(1, split.NbUPatches() + 1):
            for v in range(1, split.NbVPatches() + 1):
                patch = split.Patch(u, v)
                yield (
                    np.array([[patch.Pole(i + 1, j + 1).Coord() for j in range(4)] for i in range(4)])
                    @ axes.T
                )
                count += 1
    require(count > 0, "No profile coverage")


def bisect(patches):
    """Subdivide bicubic control nets at the midpoint in both directions."""
    left = np.array([[8, 0, 0, 0], [4, 4, 0, 0], [2, 4, 2, 0], [1, 3, 3, 1]], float) / 8
    right = left[::-1, ::-1]
    split = np.vstack([left, right])
    out = np.einsum("ai,bj,nijc->nabc", split, split, patches, optimize=True)
    return out.reshape(-1, 2, 4, 2, 4, 3).transpose(0, 1, 3, 2, 4, 5).reshape(-1, 4, 4, 3)


def limits(cells, start, end, travel, depth):
    """Upper bound on outward host depth minus actual strip depth.

    For any slopes a and b, D <= max(Dij-a*Xij-b*Tij)+a*X+b*T
    over the convex hull of a patch. A local secant gives useful slopes.
    On a clipped rectangle the linear X term peaks at an endpoint. The
    piecewise linear residual b*T-contour(T) can also peak at any knot.
    """
    hull = cells.reshape(-1, 16, 3)
    lower = np.maximum(hull.min(1)[:, [0, 2]], start)
    upper = np.minimum(hull.max(1)[:, [0, 2]], end)
    ok = (lower <= upper).all(axis=1)
    cells = cells[ok]
    if not len(cells):
        return cells, np.empty(0)
    x0, t0 = lower[ok].T
    x1, t1 = upper[ok].T
    du = (cells[:, 3] - cells[:, 0]).mean(1)
    dv = (cells[:, :, 3] - cells[:, :, 0]).mean(1)
    normal = np.cross(du, dv)
    slope = np.zeros_like(normal[:, [0, 2]])
    denom = normal[:, 1:2]
    np.divide(-normal[:, [0, 2]], denom, out=slope, where=abs(denom) > 1.0e-12)
    a, b = np.clip(slope, -20.0, 20.0).T
    support = np.column_stack([-a, np.ones_like(a), -b])
    values = np.einsum("njk,nk->nj", hull[ok], support).max(1) + np.maximum(a * x0, a * x1)
    ends = np.maximum(b * t0 - np.interp(t0, travel, depth), b * t1 - np.interp(t1, travel, depth))
    i, j = np.nonzero((t0[:, None] < travel) & (travel < t1[:, None]))
    np.maximum.at(ends, i, b[i] * travel[j] - depth[j])
    return cells, values + ends + 1.0e-7


def bracket(cells, start, end, t, d):
    highest = -np.inf
    best = -np.inf
    witness = None
    tested = 0
    for level in range(32):
        cells, bound = limits(cells, start, end, t, d)
        if not len(cells):
            break
        tested += len(cells)
        samples = cells[:, ::3, ::3].reshape(-1, 3)
        window = samples[:, [0, 2]]
        picks = samples[((window > start + 0.0001) & (window < end - 0.0001)).all(1)]
        if len(picks):
            error = picks[:, 1] - np.interp(picks[:, 2], t, d)
            i = np.argmax(error)
            if error[i] > best:
                best, witness = error[i], picks[i]
        done = bound <= best + 0.00025
        if done.any():
            highest = max(highest, float(bound[done].max()))
        if done.all():
            break
        require(len(cells) - done.sum() < 100000, "Unresolved surface bound")
        cells = bisect(cells[~done])
    else:
        raise ValueError("Unresolved contour extrema")
    require(
        witness is not None and best <= highest + 1.0e-7 and highest - best < 0.000251,
        "Unresolved gap witness",
    )
    return -highest, -best, witness, tested, level


def prism_edges(strip, axes):
    for face in children(strip, TopAbs_FACE):
        s = BRepAdaptor_Surface(TopoDS.Face_s(face))
        require(s.GetType() == GeomAbs_Plane, "Non-planar gauge face")
    for e in children(strip, TopAbs_EDGE):
        curve = BRepAdaptor_Curve(TopoDS.Edge_s(e))
        require(curve.GetType() == GeomAbs_Line, "Non-linear gauge edge")
        yield (
            np.array([curve.Value(t).Coord() for t in (curve.FirstParameter(), curve.LastParameter())])
            @ axes.T
        )


def perimeter(edges, t, d):
    """Bound the actual strip at every position, including split edges.

    On a planar face at a fixed travel station the smallest depth is
    achieved on an edge. Along that edge the excess depth is piecewise
    linear, so only its endpoints and interior profile knots are needed.
    """
    pts = edges.reshape(-1, 3)
    v = pts[:, 1] - np.interp(pts[:, 2], t, d)
    first, last = edges[:, 0, :], edges[:, 1, :]
    lo = np.minimum(first[:, 2], last[:, 2])
    hi = np.maximum(first[:, 2], last[:, 2])
    # Limit the size of the knot by edge table for finely sampled strips.
    minimum = v.min()
    for a in range(0, len(edges), 512):
        sel = slice(a, a + 512)
        i, j = np.nonzero((lo[sel, None] < t) & (t < hi[sel, None]))
        if not len(i):
            continue
        f = first[i + a]
        delta = last[i + a] - f
        crossing = f[:, 1] + delta[:, 1] * (t[j] - f[:, 2]) / delta[:, 2]
        minimum = min(minimum, np.min(crossing - d[j]))
    return float(minimum)


def inside(shape, p):
    c = BRepClass3d_SolidClassifier(shape, gp_Pnt(*(float(x) for x in p)), 1.0e-7)
    require(c.State() in (TopAbs_IN, TopAbs_OUT), "Ambiguous test point")
    return c.State() == TopAbs_IN


def study(folder, skin_path):
    p = json.loads((folder / "profile.json").read_text())
    skin = read_shape(skin_path)
    strip_path = folder / "gauge-in-place.step"
    strip = read_shape(strip_path)
    frame = p["local_to_vehicle"]
    axes = np.array([p["station_axis"], frame["y"], frame["x"]])
    require(np.array_equal(axes @ axes.T, np.eye(3)), "Gauge frame")
    t, d = np.array([[sample["travel_mm"], sample["edge_mm"]] for sample in p["samples"]]).T
    require(
        np.all(np.diff(t) > 0)
        and np.allclose([t[0], t[-1]], [p["start_mm"], p["end_mm"]], rtol=0, atol=1.0e-8),
        "Profile extent",
    )
    a, b = p["band"]["station_limits_mm"]
    expected0 = np.array([a, t[0]])
    expected1 = np.array([b, t[-1]])
    edges = np.array(list(prism_edges(strip, axes)))
    pts = edges.reshape(-1, 3)[:, [0, 2]]
    start = pts.min(0)
    end = pts.max(0)
    require(max(abs(start - expected0).max(), abs(end - expected1).max()) < 1.0e-6, "Wrong STEP band")
    residual = perimeter(edges, t, d)
    require(abs(residual) < 1.0e-6, "Installed STEP does not match profile")
    # Cover the reopened STEP and allow the last digit of the strip extent.
    net = np.array(list(supports(skin, axes, start - 1.0e-6, end + 1.0e-6)))
    lo, hi, q, n, level = bracket(net, start - 1.0e-6, end + 1.0e-6, t, d)
    lo += min(0.0, residual) - 1.0e-6
    x = q @ axes
    outward = axes[1]
    # Confirm that the sampled support is an exterior point of the trimmed
    # solid, and that the gauge really has its lip at the projected station.
    lip = x + hi * outward
    for obj, location, normal in [(skin, x, outward), (strip, lip, -outward)]:
        require(
            inside(obj, location - 0.0001 * normal) and not inside(obj, location + 0.0001 * normal),
            "Trim or lip mismatch",
        )
    # Translate the read-back gauge inward by 0.10 mm. Use the same world
    # point in both classifiers with the inverse translation on the gauge.
    test = x - 0.0005 * outward
    inward = 0.1
    require(inside(skin, test) and inside(strip, test + inward * outward), "Negative control failed")
    return dict(
        host=p["selection"].get("id"),
        fit_verified=False,
        skin_step_sha256=sha256(skin_path),
        strip_step_sha256=sha256(strip_path),
        added_stand_off_mm=p.get("placement", {}).get("stand_off_mm", 0.0),
        outward_axis=outward.tolist(),
        band_minimum_gap_bracket_mm=[float(lo), float(hi + 0.0001)],
        support_cells=len(net),
        clipped_cells=n,
        subdivisions=level,
        step_edge_uses=len(edges),
        step_lower_residual_mm=residual,
        skin_point_mm=x.tolist(),
        strip_point_mm=lip.tolist(),
        inside_both_after_inward_shift_mm=inward,
        inside_both_as_exported=inside(strip, test),
        scope="Minimum directional gap over smooth STEP support patches and the reopened strip. The support bound includes untrimmed areas. Numerical estimate only. No physical clearance inferred.",
    )


def verify(root):
    reports = {}
    for name in ("door-right", "hood-right", "front-crease", "rear-crease"):
        folder = root / "gauges" / name
        expected = {
            "door-right": "panels-front-door-r", "hood-right": "panels-hood",
            "front-crease": "panels-front-door-r", "rear-crease": "panels-rear-door-r",
        }[name]
        data = study(folder, root / "cad" / "products" / "factory20" / (expected + ".step"))
        low, high = data["band_minimum_gap_bracket_mm"]
        require(
            data["host"] == expected and 0.01 < low < high < 0.10 and not data["inside_both_as_exported"],
            (name, "Smooth gauge interference or placement", low, high),
        )
        require(data["added_stand_off_mm"] == (0.08 if name.endswith("-crease") else 0.06), (name, "Wrong placement allowance"))
        reports[name] = data
        print(name, "STEP directional minimum", round(low, 6), round(high, 6), "mm")
    (root / "reports" / "native-gauges.json").write_text(
        json.dumps(reports, indent=2, allow_nan=False) + "\n"
    )
    return reports


if __name__ == "__main__":
    import argparse

    command = argparse.ArgumentParser(description=__doc__)
    command.add_argument("root", type=Path)
    verify(command.parse_args().root)
