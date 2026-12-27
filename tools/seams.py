"""Measure selected exterior seams on a closed P2 vehicle.glb in millimeters.

Use Python 3.11+ with NumPy. The output describes visible mesh sections only.
No production tolerances, functional clearances or physical fit are inferred.
"""

import argparse
import csv
import hashlib
import json
import math
import os
import struct
import sys
from pathlib import Path

if __name__ == "__main__":
    for flag in (
        "VECLIB_MAXIMUM_THREADS",
        "NUMEXPR_NUM_THREADS",
        "OPENBLAS_NUM_THREADS",
        "OMP_NUM_THREADS",
        "MKL_NUM_THREADS",
        "BLIS_NUM_THREADS",
    ):
        os.environ[flag] = "1"

import numpy as np


class Reject(ValueError):
    """A station failed a geometric precondition."""


def unit(v):
    n = float(np.linalg.norm(v))
    if not np.isfinite(n) or n < 1e-8:
        raise Reject("direction undefined")
    return v / n


class Mesh:
    def __init__(self, vertices, indices):
        self.v = vertices
        self.f = indices
        if (
            len(indices) == 0
            or int(indices.max()) >= len(vertices)
            or not np.isfinite(vertices).all()
        ):
            raise ValueError("invalid mesh")
        a, b, c = (vertices[indices[:, i]] for i in range(3))
        self.low = np.minimum(np.minimum(a, b), c).astype(np.float32)
        self.high = np.maximum(np.maximum(a, b), c).astype(np.float32)

    def near(self, position, span):
        ok = np.ones(len(self.f), dtype=bool)
        for i in range(3):
            ok &= self.high[:, i] >= position[i] - span - 0.001
            ok &= self.low[:, i] <= position[i] + span + 0.001
        return self.v[self.f[ok]]

    def slab(self, origin, t, r, n, low, high, floor):
        # Conservative projection of each triangle box into the section frame.
        mask = np.arange(len(self.f))
        for direction, lo, hi in ((t, 0.0, 0.0), (n, floor, np.inf), (r, low, high)):
            a, b = self.low[mask], self.high[mask]
            u = np.maximum(direction, 0.0)
            v = np.minimum(direction, 0.0)
            offset = direction @ origin
            good = a @ v + b @ u >= lo + offset - 0.002
            if np.isfinite(hi):
                good &= a @ u + b @ v <= hi + offset + 0.002
            mask = mask[good]
            if not len(mask):
                break
        return self.v[self.f[mask]]


class Vehicle:
    """P2 static export only. Read geometry on demand after validating the bounds."""

    def __init__(self, path):
        self.path = Path(path)
        with self.path.open("rb") as f:
            magic, version, length, size, tag = struct.unpack("<4s4I", f.read(20))
            if (
                (magic, version, tag) != (b"glTF", 2, 0x4E4F534A)
                or length != self.path.stat().st_size
                or size > length - 28
            ):
                raise ValueError("expected a complete GLB 2.0")
            self.h = h = json.loads(f.read(size))
            n, kind = struct.unpack("<II", f.read(8))
            self.offset = f.tell()
            if (
                kind != 0x004E4942
                or self.offset + n != length
                or h["buffers"] != [{"byteLength": n}]
            ):
                raise ValueError("expected a single local binary buffer")
            self.size = n
            f.seek(0)
            self.sha256 = hashlib.file_digest(f, "sha256").hexdigest()
        meta = h.get("extras", {})
        if (
            meta.get("axes") != "source(X,Y,Z) to glTF(X,Z,-Y)"
            or meta.get("units") != "metre"
            or h["asset"]["version"] != "2.0"
            or h.get("animations")
            or h.get("extensionsRequired")
        ):
            raise ValueError("expected the static P2 export with declared axes and metre units")
        # Every node and mesh occurs exactly once in the active, untransformed scene.
        nodes = h["nodes"]
        todo = list(h["scenes"][h["scene"]]["nodes"])
        seen = set()
        while todo:
            idx = todo.pop()
            if not 0 <= idx < len(nodes) or idx in seen:
                raise ValueError("invalid scene hierarchy")
            seen.add(idx)
            todo.extend(nodes[idx].get("children", []))
        if len(seen) != len(nodes) or sorted(v["mesh"] for v in nodes if "mesh" in v) != list(
            range(len(h["meshes"]))
        ):
            raise ValueError("unreachable or repeated geometry")
        self.parts, self.boxes, self.cache = {}, {}, {}
        for node in h["nodes"]:
            if any(
                k in node for k in ("matrix", "rotation", "translation", "scale", "skin", "weights")
            ):
                raise ValueError("node transforms or deformation unsupported")
            if "mesh" not in node:
                continue
            name = node["extras"]["component_id"]
            polys = h["meshes"][node["mesh"]]["primitives"]
            if (
                not name
                or name in self.parts
                or len(polys) != 1
                or polys[0].get("mode", 4) != 4
                or "indices" not in polys[0]
                or "targets" in polys[0]
            ):
                raise ValueError("expected one indexed triangle primitive for " + name)
            p = self.parts[name] = polys[0]
            a = h["accessors"][p["attributes"]["POSITION"]]
            # A bad box can otherwise conceal an occluding part before any ray is cast.
            pts = self.array(p["attributes"]["POSITION"], 3)
            lo, hi = pts.min(axis=0).astype(float), pts.max(axis=0).astype(float)
            bounds = np.array((lo, hi))
            if not np.isfinite(bounds).all() or not np.allclose(
                bounds, [a["min"], a["max"]], rtol=0.0, atol=2e-6
            ):
                raise ValueError("bounds disagree for " + name)
            self.boxes[name] = np.array([[lo[0], -hi[2], lo[1]], [hi[0], -lo[2], hi[1]]]) * 1000.0
        self.names = list(self.parts)
        self.bounds = np.array(list(self.boxes.values()))

    def array(self, i, count):
        if not 0 <= i < len(self.h["accessors"]):
            raise ValueError("invalid accessor index")
        a = self.h["accessors"][i]
        if not 0 <= a["bufferView"] < len(self.h["bufferViews"]):
            raise ValueError("invalid buffer view")
        b = self.h["bufferViews"][a["bufferView"]]
        dtype = np.dtype({5126: "<f4", 5125: "<u4", 5123: "<u2", 5121: "u1"}[a["componentType"]])
        if (
            "sparse" in a
            or b.get("buffer", 0)
            or a.get("normalized", False)
            or a["type"] != ("VEC3" if count == 3 else "SCALAR")
            or (dtype.kind == "f") != (count == 3)
        ):
            raise ValueError("unsupported accessor")
        width = dtype.itemsize * count
        stride = b.get("byteStride", width)
        start = a.get("byteOffset", 0)
        size = (a["count"] - 1) * stride + width
        offset = b.get("byteOffset", 0)
        if (
            a["count"] <= 0
            or stride < width
            or start < 0
            or start + size > b["byteLength"]
            or offset < 0
            or offset + b["byteLength"] > self.size
        ):
            raise ValueError("out of bounds accessor")
        with self.path.open("rb") as f:
            f.seek(self.offset + offset + start)
            return np.ndarray(
                (a["count"], count), dtype, buffer=f.read(size), strides=(stride, dtype.itemsize)
            )

    def mesh(self, k):
        if k not in self.cache:
            p = self.parts[k]
            g = self.array(p["attributes"]["POSITION"], 3)
            v = g[:, [0, 2, 1]].astype(float) * [1000.0, -1000.0, 1000.0]
            f = self.array(p["indices"], 1).reshape(-1, 3)
            m = Mesh(v, f)
            self.cache[k] = m
        return self.cache[k]


def cut(tri, origin, tangent):
    """Intersect triangle edges with a 3-D plane, ignoring coplanar facets."""
    d = (tri - origin) @ tangent
    signs = d >= 0.0
    pick = signs.any(axis=1) & ~signs.all(axis=1)
    t, d, signs = tri[pick], d[pick], signs[pick]
    i, j = np.where(signs != np.roll(signs, -1, axis=1))
    k = (j + 1) % 3
    alpha = d[i, j] / (d[i, j] - d[i, k])
    p = t[i, j] + alpha[:, None] * (t[i, k] - t[i, j])
    pairs = p.reshape(-1, 2, 3)
    nf = np.cross(t[:, 1] - t[:, 0], t[:, 2] - t[:, 0])
    length = np.linalg.norm(nf, axis=1)
    ok = (np.linalg.norm(pairs[:, 0] - pairs[:, 1], axis=1) > 1e-8) & (length > 1.0e-12)
    return pairs[ok], nf[ok] / length[ok, None]


# Approximate guides in the P2 frame. Both hands and all revisions use the same
# guides. They locate the cut and do not prescribe its center, gap or step.
# Each row gives (station, rough across coordinate, rough outward coordinate).
# The indices are x=0, |y|=1, z=2. The sign sets the direction A -> B.
HEAD = "panels-nose-header"
HOOD = "panels-hood"
FENDER = "panels-front-fender-{}"
FRONT = "panels-front-door-{}"
REAR = "panels-rear-door-{}"
QUARTER = "panels-rear-quarter-and-roof-rail-{}"
LENS = "tail-lamps-outer-tail-lamp-cover-{}"
HATCH = "panels-liftback"
ROOF = "panels-roof-header"
BUMPER = "panels-rear-bumper-cover"
HEADLIGHT = "headlights-headlamp-cover-{}"
# fmt: off
STATIONS = {
    'header-hood':(HEAD,HOOD,1,0,1,(-.48,0,1),[
        (60,158,834),(120,159,834),(200,162,834),(280,166,834),(360,170,834),
        (440,177,832),(500,182,829),(550,187,828),(600,193,822),(630,196,816),(655,199,810)]),
    'hood-fender':(HOOD,FENDER,0,1,1,(0,.52,1),[
        (390,824,850),(420,828,860),(450,832,871),(460,833,874),(480,834,879),(500,836,884),
        (530,838,891),(560,839,896),(580,840,899),(600,841,902),(620,842,905),
        (650,843,909),(750,844,920),
        (850,845,929),(950,846,937),(1050,846,944),(1150,846,952),(1250,844,958),(1310,841,959)]),
    'bumper-fender':("panels-front-bumper-cover",FENDER,0,2,1,(-.17,1,.22),[
        (605,837,890),(612,831,892),(620,824,894),(630,816,898),(640,808,902),
        (650,800,907),(660,791,915),(670,783,919),(680,775,920),(690,767,919),
        (700,758,919),(710,750,918)]),
    'fender-front':(FENDER,FRONT,2,0,1,(0,1,0),[
        (410,1356,893),(450,1355,893),(500,1355,891),(510,1355,890),(520,1355,889),
        (530,1355,888),(550,1355,890),(580,1355,893),
        (600,1355,895),(620,1355,897),(650,1355,900),(700,1355,904),(750,1356,906),
        (800,1359,908),(850,1361,910),(890,1363,908),(910,1365,899),(925,1369,885)]),
    'front-rear':(FRONT,REAR,2,0,1,(0,1,0),[
        (410,2413,903),(450,2417,900),(500,2421,890),(550,2425,881),(600,2430,889),
        (650,2435,896),(700,2440,900),(750,2446,902),(800,2451,899),
        (850,2457,890),(900,2463,877),(925,2467,869),(950,2471,860),(970,2475,852)]),
    'rear-quarter':(REAR,QUARTER,2,0,1,(0,1,0),[
        (790,3441,917),(800,3443,914),(805,3445,913),(810,3446,912),(815,3447,910),
        (820,3448,908),(825,3449,906),(830,3450,904),(835,3451,901),(840,3452,899),
        (845,3453,897),(850,3454,894),(855,3456,892),(860,3457,890),(865,3458,887),
        (870,3459,885),(880,3461,880),(890,3464,876),(900,3466,871),
        (930,3471,856),(960,3475,841),(980,3478,829),(1000,3480,818),(1020,3480,806),
        (1050,3474,785),(1080,3455,778)]),
    'quarter-lamp':(QUARTER,LENS,2,0,1,(.25,1,0),[
        (850,4159,825),(870,4135,824),(890,4116,821),(910,4099,815),
        (930,4085,808),(950,4071,800),(970,4060,793)]),
    'hatch-quarter':(HATCH,QUARTER,0,1,1,(0,.5,1),[
        (3500,620,1359),(3550,624,1343),(3600,628,1325),(3700,635,1289),
        (3800,642,1251),(3900,648,1213),(4000,654,1176),(4100,658,1137),
        (4200,662,1101),(4250,664,1090),(4300,666,1082),(4350,667,1076)]),
    'roof-hatch':(ROOF,HATCH,1,0,1,(.25,0,1),[
        (80,3460,1405),(160,3459,1404),(240,3457,1404),(320,3455,1403),
        (400,3453,1401),(480,3450,1398),(550,3446,1392)]),
    'hatch-lamp':(HATCH,LENS,2,1,1,(1,.32,0),[
        (875,629,4456),(890,629,4456),(910,629,4455),(930,629,4454),(945,629,4454)]),
    'quarter-lamp-top':(QUARTER,LENS,0,2,-1,(0,1,.32),[
        (4120,1004,778),(4175,1004,774),(4230,1004,769),(4280,1004,762),(4330,1004,754)]),
    'hatch-bumper':(HATCH,BUMPER,1,2,-1,(1,0,0),[
        (80,725,4587),(160,725,4585),(240,725,4583),(320,725,4580),(400,726,4575),(480,726,4561),(550,729,4540)]),
    'lamp-hood':(HEADLIGHT,HOOD,1,0,1,(-.72,0,1),[
        (730,228,798),(745,243,802),(760,260,804),(775,278,808),(790,297,812)]),
}
# fmt: on


def frame(t, hint, across):
    t = unit(t)
    n = unit(hint - t * np.dot(t, hint))
    r = unit(np.cross(t, n))
    return (r if r @ across > 0 else -r), n


def heights(segments, x):
    """First skin reached by each outside ray in the cut plane."""
    a, b = segments[:, 0], segments[:, 1]
    dx = b[:, 0] - a[:, 0]
    ok = abs(dx) > 1.0e-9
    if not np.any(ok):
        raise Reject("no outside segments")
    t = (x[:, None] - a[ok, 0]) / dx[ok]
    points = a[ok, 1] + t * (b[ok, 1] - a[ok, 1])
    return np.where((t >= -1.0e-7) & (t <= 1.0 + 1.0e-7), points, -np.inf).max(axis=1)


def fit(segments, edge, sign, window):
    # Uniform tangential sampling avoids weighting the roll's short mesh segments.
    x = edge - sign * np.linspace(window[0], window[1], 21)
    y = heights(segments, x)
    if not np.all(np.isfinite(y)):
        raise Reject("outside shoulder incomplete")
    u = x - x.mean()
    slope = float(u @ y / (u @ u))
    intercept = float(y.mean() - slope * x.mean())
    error = float(np.max(abs(y - (slope * x + intercept))))
    return slope, intercept, error


def support(seg, line, sign, depth, anchor):
    """Outermost lip before a prescribed setback from its own tangent.
    Each linear triangle intersection is clipped against the shifted fit line.
    """
    m, c, _ = line
    y = seg[:, :, 1] - (m * seg[:, :, 0] + c) + depth
    ok = y >= -1.0e-9
    cross = ok[:, 0] != ok[:, 1]
    clipped = seg.copy()
    if np.any(cross):
        t = y[cross, 0] / (y[cross, 0] - y[cross, 1])
        clipped[~ok & cross[:, None]] = seg[cross, 0] + t[:, None] * (seg[cross, 1] - seg[cross, 0])
    clipped = clipped[ok.any(axis=1)]
    # Follow only the projected interval containing the shoulder. A disconnected
    # return or nearby upright can otherwise win a global extreme-point search.
    lo, hi = np.sort(sign * clipped[:, :, 0], axis=1).T
    u = sign * anchor
    end = None
    for i in np.argsort(lo):
        if lo[i] > u + 0.002:
            break
        if hi[i] >= u:
            u = hi[i]
            end = i
    if end is None:
        raise Reject("disconnected outer lip")
    q = clipped[end]
    return q[np.argmax(sign * q[:, 0])].copy()


def local_edges(seg, u_limit, w_limit):
    """Clip true segments to the search box, including long facet crossings."""
    a = seg[:, 0]
    d = seg[:, 1] - a
    lo = np.array((-u_limit, -w_limit))
    hi = -lo
    parallel = abs(d) < 1.0e-12
    inside = ~np.any(parallel & ((a < lo) | (a > hi)), axis=1)
    den = np.where(parallel, 1.0, d)
    v, w = (lo - a) / den, (hi - a) / den
    enter = np.maximum(0.0, np.where(parallel, 0.0, np.minimum(v, w)).max(1))
    leave = np.minimum(1.0, np.where(parallel, 1.0, np.maximum(v, w)).min(1))
    keep = inside & (leave > enter)
    return a[keep, None] + d[keep, None] * np.stack((enter[keep], leave[keep]), axis=1)[:, :, None]


def shoulder(section, origin, r, n, sign, guess, window, depth):
    p, face = section
    # Front-facing facets only. Do not use smoothed vertex normals or colors.
    q = ((p - origin) @ np.stack([r, n], axis=1))[face @ n > 1.0e-7]
    q = local_edges(q, 28.0, 22.0)
    if not len(q):
        raise Reject("no local outward skin")
    a = float(guess @ r)
    # Start on the same band used by the far sensitivity probe. Requiring
    # 12 mm of shoulder just to initialize can skip a real 10–11 mm strip.
    for i in range(36):
        band = (5.0, 10.0) if i == 0 else window
        line = fit(q, a, sign, band)
        tip = support(q, line, sign, depth, a - sign * band[0])
        if abs(tip[0]) > 16:
            raise Reject("lip outside search area")
        if i and abs(tip[0] - a) < 0.0025:
            return tip, line, q
        a = 0.15 * a + 0.85 * tip[0] if i else tip[0]
    raise Reject("lip unstable")


def solve(cuts, origin, t, hint, across, window=(4.0, 9.0), depth=1.0):
    """Solve for the bisector of the two fitted outer tangents in this plane."""
    r, n = frame(t, hint, across)
    points = [-2.5 * r, 2.5 * r]
    for iteration in range(10):
        sides = [
            shoulder(c, origin, r, n, s, p, window, depth) for c, s, p in zip(cuts, (1, -1), points)
        ]
        slopes = [math.atan(f[0]) for tip, f, q in sides]
        tilt = sum(slopes) * 0.5
        points = [r * tip[0] + n * tip[1] for tip, f, q in sides]
        if abs(tilt) < math.radians(0.025):
            break
        r, n = math.cos(tilt) * r + math.sin(tilt) * n, math.cos(tilt) * n - math.sin(tilt) * r
    else:
        raise Reject("mean normal unstable")
    a, b = [p[0] for p in sides]
    gap = b[0] - a[0]
    mid = 0.5 * (a[0] + b[0])
    la, lb = [p[1] for p in sides]
    z_a, z_b = la[0] * mid + la[1], lb[0] * mid + lb[1]
    if not (0.0 < gap < 22.0):
        raise Reject("overlapping or missing skin projections")
    if max(abs(z_a), abs(z_b)) > 15.0:
        raise Reject("surface drifted beyond seed")
    return {
        "center": origin + mid * r + 0.5 * (z_a + z_b) * n,
        "lips": origin + np.array(points),
        "gap": float(gap),
        "step": float(z_a - z_b),
        "tilt": math.degrees(slopes[0] - slopes[1]),
        "error": max(la[2], lb[2]),
        "sides": sides,
        "travel": t,
        "across": r,
        "normal": n,
        "origin": origin,
    }


def sections(meshes, origin, t):
    return [cut(tri, origin, t) for tri in meshes]


def locate(cuts, p, axis, hint, across):
    """Find opposing exterior edges afresh in each axial slice.

    Limit depth to avoid chasing returns. An extremum on the crop boundary
    or reversed shoulders is not a seam. Never search around a rejected
    measurement for a more convenient one.
    """
    r, n = frame(axis, hint, across)
    limits = np.array([40.0, 14.0])
    provisional = []
    for (pairs, face), sign in zip(cuts, (1, -1)):
        coords = (pairs - p) @ np.stack((r, n), axis=1)
        points = local_edges(coords[face @ n > 0.50], *limits).reshape(-1, 2)
        if not len(points):
            raise Reject("no exterior orientation at seed")
        lip = points[np.argmax(sign * points[:, 0])]
        if (np.abs(lip) >= limits - 0.002).any():
            raise Reject("exterior edge clipped by search window")
        provisional.append(lip)
    if provisional[0][0] >= provisional[1][0]:
        raise Reject("opposing exterior edges overlap or reverse")
    pos, level = np.mean(provisional, axis=0)
    return p + pos * r + level * n


def at_station(meshes, seed, axis, across, hint, span=7.0):
    """Estimate seam tangent from neighboring center points, refit in a normal section."""

    def first(p):
        cuts = sections(meshes, p, axis)
        origin = locate(cuts, p, axis, hint, across)
        return solve(cuts, origin, axis, hint, across)

    start = first(seed)
    ref = start["center"]
    left = first(seed - span * axis)
    right = first(seed + span * axis)
    t = unit(right["center"] - left["center"])
    d = np.linalg.norm(ref - 0.5 * (left["center"] + right["center"]))
    if t @ axis < 0.40 or d > 3.0:
        raise Reject("turn or endpoint inside stencil")
    cuts = sections(meshes, ref, t)
    result = solve(cuts, ref, t, start["normal"], across)
    result.update(cuts=cuts, axis=axis, stencil_bend=d)
    return result


def samples(locations, pitch):
    """Optionally add whole-millimeter stations, keeping every original guide."""
    if not pitch:
        return locations
    stations, g, h = zip(*locations)
    grid = sorted(set(stations).union(range(stations[0], stations[-1], pitch)))
    return list(zip(grid, np.interp(grid, stations, g), np.interp(grid, stations, h)))


def stations(vehicle, groups, only=None, pitch=None):
    for group in groups:
        a, b, i, j, sgn, out, locations = STATIONS[group]
        for hand, direction in [("r", 1), ("l", -1)]:
            if only and hand != only:
                continue
            ids = a.format(hand), b.format(hand)
            reflect = np.array([1.0, direction, 1.0])
            axis = np.eye(3)[i] * reflect
            across = sgn * np.eye(3)[j] * reflect
            hint = out * reflect
            for s, g, h in samples(locations, pitch):
                seed = np.zeros(3)
                seed[[i, j, 3 - i - j]] = (s, g, h)
                seed *= reflect
                meshes = [vehicle.mesh(k).near(seed, 64.0) for k in ids]
                yield (group, hand, ids, s, seed), (meshes, seed, axis, across, hint)


def visibility(vehicle, ids, result):
    """Line of sight along the fitted normal against the assembled model.
    Opaque geometry test only. Include lenses, trim, both target panels and returns.
    """
    o, t, r, n = [result[k] for k in ("origin", "travel", "across", "normal")]
    side0, side1 = result["sides"]
    x0, x1 = side0[0][0], side1[0][0]
    span = np.r_[0.10, np.arange(0.25, 9.01, 0.25)]
    middle = x0 + (x1 - x0) * np.array([0.25, 0.50, 0.75])
    x = np.r_[x0 - span, middle, x1 + span]
    za = heights(side0[2], x0 - span)
    zb = heights(side1[2], x1 + span)
    if not np.isfinite(np.r_[za, zb]).all():
        raise Reject("outer skin missing at witness")
    edge_heights = [f[0] * p[0] + f[1] for p, f, q in result["sides"]]
    zm = np.interp(middle, [x0, x1], edge_heights)
    z = np.r_[za, zm, zb]
    floor = min(z) - 12.0
    axes = np.stack([t, r, n], axis=1)
    lo, hi = vehicle.bounds[:, 0], vehicle.bounds[:, 1]
    center = (0.5 * (lo + hi) - o) @ axes
    ext = 0.5 * (hi - lo) @ abs(axes) + 0.002
    a, b = center - ext, center + ext
    pick = (
        (a[:, 0] <= 0.0)
        & (b[:, 0] >= 0.0)
        & (a[:, 1] <= max(x))
        & (b[:, 1] >= min(x))
        & (b[:, 2] >= floor)
    )
    top = np.full(len(x), -np.inf)
    which = np.full(len(x), -1, dtype=int)
    for idx in np.flatnonzero(pick):
        k = vehicle.names[idx]
        tri = vehicle.mesh(k).slab(o, t, r, n, min(x), max(x), floor)
        if not len(tri):
            continue
        p, face = cut(tri, o, t)
        q = ((p - o) @ axes[:, 1:])[face @ n > 1.0e-7]
        if not len(q) or not np.any(abs(q[:, 0, 0] - q[:, 1, 0]) > 1.0e-9):
            continue
        h = heights(q, x)
        better = h > top
        which[better] = idx
        top = np.maximum(top, h)
    names = [vehicle.names[k] if k >= 0 else "" for k in which]
    count = len(span)
    if not np.isfinite(np.r_[top[:count], top[-count:]]).all():
        raise Reject("visibility rays missed skin")
    for i in range(count):
        for j, name in ((i, ids[0]), (-i - 1, ids[1])):
            if names[j] != name or abs(top[j] - z[j]) > 0.02:
                raise Reject("shoulder blocked by " + names[j])
    middle_hits = names[count:-count]
    middle_depth = zm - top[count:-count]
    if np.any(middle_depth < 0.97):
        raise Reject("opening covered by " + middle_hits[np.argmin(middle_depth)])
    # Broad-phase culling may retain deeper triangles with large bounding
    # boxes. Only report first hits within a uniform 12 mm witness depth.
    return [name if d <= 12.0 else None for name, d in zip(middle_hits, middle_depth)], [
        round(float(v), 4) if v <= 12.0 else None for v in middle_depth
    ]


def sensitivity(result, args):
    """One-factor variations in section definition, never production tolerances."""
    variants = {}
    for label, window, depth in [
        ("shallow", (4.0, 9.0), 0.5),
        ("deeper", (4.0, 9.0), 1.5),
        ("near", (3.0, 8.0), 1.0),
        ("far", (5.0, 10.0), 1.0),
    ]:
        try:
            v = solve(
                result["cuts"],
                result["origin"],
                result["travel"],
                result["normal"],
                args[3],
                window,
                depth,
            )
            variants[label] = v
        except Reject:
            variants[label] = None
    for label, span in [("short", 4.0), ("long", 10.0)]:
        try:
            variants[label] = at_station(*args, span=span)
        except Reject:
            variants[label] = None
    # A hop to a different feature is an invalid variant, not uncertainty.
    for key, v in variants.items():
        if v and np.linalg.norm(v["lips"] - result["lips"], axis=1).max() > 4.0:
            variants[key] = None
    return variants


def self_test():
    """Oblique and mirrored seams, with round edges and a narrower deep opening."""

    class Scene:
        def __init__(self, parts):
            self.parts = parts
            self.names = list(parts)
            self.bounds = np.array([[m.v.min(0), m.v.max(0)] for m in parts.values()])

        def mesh(self, name):
            return self.parts[name]

    o = np.array((2190.0, 810.0, 515.0))

    def panel(s, t, r, n, gap, step, radius):
        # s=1 approaches gap from negative u. After a circular roll, a
        # hidden ledge 6 mm below the face advances 30% of the true gap.
        q = [(-42.0 * s, s * step / 2.0)]
        for a in np.linspace(0.0, np.pi * 0.5, 61):
            q.append(
                (
                    s * (-gap / 2.0 - radius + radius * math.sin(a)),
                    s * step / 2.0 + radius * (math.cos(a) - 1.0),
                )
            )
        q.extend([(-s * gap / 2.0, -6.0), (-s * gap * 0.2, -6.0)])
        v = np.array([o + r * u + n * w + t * y for u, w in q for y in (-65.0, 65.0)])
        f = []
        for k in range(0, len(v) - 2, 2):
            for triangle in [(k, k + 1, k + 2), (k + 1, k + 3, k + 2)]:
                a, b, c = v[list(triangle)]
                if np.cross(b - a, c - a) @ (n + s * r) < 0:
                    triangle = triangle[::-1]
                f.append(triangle)
        return Mesh(v, np.array(f))

    tests = [(4.25, 0.75, 0.45, 1), (6.10, -0.60, 0.45, -1), (5.5, 0.0, 1.5, 1)]
    for gap, step, radius, hand in tests:
        t = unit(np.array((0.21, -0.32 * hand, 1.0)))
        r, n = frame(t, np.array((-0.2, hand, 0.31)), np.array((1.0, 0.0, 0.0)))
        axis = unit(t + 0.45 * r)
        across = unit(r - (r @ axis) * axis)

        parts = {k: panel(sign, t, r, n, gap, step, radius) for k, sign in (("A", 1), ("B", -1))}
        args = ([m.v[m.f] for m in parts.values()], o, axis, across, n + 0.12 * r)
        z = at_station(*args)
        visibility(Scene(parts), ("A", "B"), z)
        # At depth d=1, a quarter-circle R>d adds R-sqrt(2Rd-d*d) per lip.
        expected = gap if radius <= 1.0 else gap + 2.0 * (radius - math.sqrt(2.0 * radius - 1.0))
        if (
            abs(z["gap"] - expected) > 0.001
            or abs(z["step"] - step) > 0.001
            or abs(z["tilt"]) > 0.001
            or z["travel"] @ t < 0.999999
        ):
            raise RuntimeError("synthetic oblique section did not match its analytic value")
        print(
            f"Oblique {'R' if hand == 1 else 'L'}  R={radius:.2f}  "
            f"gap {z['gap']:.5f} expected {expected:.5f}  "
            f"step {z['step']:+.5f} expected {step:+.5f}  "
            f"deep gap {gap * 0.4:.3f} mm"
        )
        parts["cap"] = Mesh(parts["A"].v + 0.25 * n, parts["A"].f)
        try:
            visibility(Scene(parts), ("A", "B"), z)
        except Reject as e:
            if str(e) != "shoulder blocked by cap":
                raise
        else:
            raise RuntimeError("missed occluding cap")
    print("PASS  Three skew cuts, both step signs, round lips, hidden ledges and three cap vetoes.")


def record(key, args, scene):
    group, hand, ids, s, seed = key
    row = {
        "group": group,
        "side": hand.upper(),
        "axis": ("X", "absY", "Z")[STATIONS[group][2]],
        "station": s,
        "component_A": ids[0],
        "component_B": ids[1],
        "seed_x": round(float(seed[0]), 6),
        "seed_y": round(float(seed[1]), 6),
        "seed_z": round(float(seed[2]), 6),
    }
    try:
        result = at_station(*args)
        behind, recess = visibility(scene, ids, result)
    except Reject as exc:
        row.update(status="excluded", reason=str(exc))
        return row
    variations = sensitivity(result, args)
    invalid = [k for k, v in variations.items() if v is None]
    flags = []
    # These are estimator diagnostics, never panel acceptance limits.
    if abs(result["tilt"]) > 15.0:
        flags.append("angled")
    if result["error"] > 0.10:
        flags.append("curved fit")
    if invalid:
        flags.append("unstable " + ",".join(invalid))
    row.update(status="diagnostic" if flags else "measured", reason=" / ".join(flags))

    def delta(metric, drop_depth=False):
        return max(
            [
                abs(v[metric] - result[metric])
                for k, v in variations.items()
                if v and (not drop_depth or k not in ("shallow", "deeper"))
            ],
            default=None,
        )

    # Direct matched first-hit depths on each skin provide a local cross-check
    # of the tangent extrapolation, with the same section but no line fits here.
    witness = [
        heights(q, np.array([tip[0] - sign * 6.5]))[0]
        for (tip, f, q), sign in zip(result["sides"], (1, -1))
    ]
    row.update(
        gap=result["gap"],
        step=result["step"],
        tilt=result["tilt"],
        fit_residual=result["error"],
        seed_distance=np.linalg.norm(result["center"] - seed),
        stencil_bend=result["stencil_bend"],
        step_at_65=witness[0] - witness[1],
        gap_05=variations["shallow"] and variations["shallow"]["gap"],
        gap_15=variations["deeper"] and variations["deeper"]["gap"],
        gap_fit_dev=delta("gap", True),
        step_dev=delta("step"),
        tilt_dev=delta("tilt"),
    )
    for name, vec in zip(
        ("center", "lip_A", "lip_B", "along", "normal", "across"),
        (result["center"], *result["lips"], result["travel"], result["normal"], result["across"]),
    ):
        for var, val in zip("xyz", vec):
            row[name + "_" + var] = float(val)
    for pos, name, value in zip(("25", "50", "75"), behind, recess):
        row["back_" + pos] = name
        row["depth_" + pos] = value
    return {
        k: round(float(v), 6) if isinstance(v, (float, np.floating)) else v for k, v in row.items()
    }


def row_key(row):
    return row["group"], row["side"], row["axis"], row["station"]


def vector(row, field):
    return np.array([row[field + "_" + k] for k in "xyz"])


def compare(data, prior):
    if prior["script_sha256"] != data["script_sha256"]:
        raise ValueError("comparison needs output from this exact script")
    old = {row_key(r): r for r in prior["rows"]}
    if (
        prior["pitch_mm"] != data["pitch_mm"]
        or len(old) != len(prior["rows"])
        or set(old) != set(map(row_key, data["rows"]))
    ):
        raise ValueError("comparison needs the same unique stations, groups and pitch")
    data["previous_sha256"] = prior["model_sha256"]
    data["same_component_ids"] = prior["component_ids_sha256"] == data["component_ids_sha256"]
    for row in data["rows"]:
        key = row_key(row)
        ref = old[key]
        if any(
            row[k] != ref[k] for k in ("component_A", "component_B", "seed_x", "seed_y", "seed_z")
        ):
            raise ValueError(f"comparison component or seed mismatch at {key}")
        row["previous_status"] = ref["status"]
        row["previous_reason"] = ref["reason"]
        if "excluded" not in (row["status"], ref["status"]):
            prefix = (
                "delta_" if row["status"] == ref["status"] == "measured" else "diagnostic_delta_"
            )
            for field in ("gap", "step", "tilt"):
                row[prefix + field] = round(row[field] - ref[field], 6)
            d = vector(row, "center") - vector(ref, "center")
            row["center_movement"] = round(float(np.linalg.norm(d)), 6)
            for axis, component in zip("xyz", d):
                row[prefix + "center_" + axis] = round(float(component), 6)
            for field in ("normal", "along"):
                a, b = vector(row, field), vector(ref, field)
                angle = math.atan2(np.linalg.norm(np.cross(a, b)), a @ b)
                row[field + "_change_deg"] = round(math.degrees(angle), 6)


def table(data):
    print("Current", data["model_sha256"])
    comparing = "previous_sha256" in data
    if comparing:
        print("Prior  ", data["previous_sha256"])
        if not data["same_component_ids"]:
            print("WARNING  Component inventories differ. Check coverage and occluders.")
    print("Closed model, mm. Opening at 1 mm setback. Positive step means A proud of B.")
    print(
        len(data["rows"]),
        "stations on",
        data["components"],
        "components.",
        "Measured",
        sum(r["status"] == "measured" for r in data["rows"]),
        "diagnostic",
        sum(r["status"] == "diagnostic" for r in data["rows"]),
        "excluded",
        sum(r["status"] == "excluded" for r in data["rows"]),
    )
    print("Counts M/D/E = measured / diagnostic / excluded. Ranges include only M.")
    print("Pair A-B           Side   M/D/E    Gap range      Step range        Worst |step| at XYZ")
    for group in data["groups"]:
        for hand in ("L", "R"):
            rows = [r for r in data["rows"] if r["group"] == group and r["side"] == hand]
            m = [r for r in rows if r["status"] == "measured"]
            d = sum(r["status"] == "diagnostic" for r in rows)
            counts = f"{len(m):2d}/{d:2d}/{len(rows) - len(m) - d:2d}"
            lead = f"{group:18s} {hand:>2s}  {counts}"
            if not m:
                print(lead, "   -")
                continue
            gs = [r["gap"] for r in m]
            ss = [r["step"] for r in m]
            w = max(m, key=lambda r: abs(r["step"]))
            xyz = ", ".join(f"{w['center_' + k]:.1f}" for k in "xyz")
            print(
                f"{lead}  {min(gs):.2f}..{max(gs):.2f}    {min(ss):+.2f}..{max(ss):+.2f}     "
                f"{w['step']:+.2f} at ({xyz})"
            )
    rows = data["rows"]
    if comparing:
        common = [r for r in rows if "delta_gap" in r]
        changed = [
            r
            for r in rows
            if r["status"] != r["previous_status"] or r["reason"] != r["previous_reason"]
        ]
        print(f"{len(common)} matched M rows, {len(changed)} status or reason changes")
        for r in changed:
            print(
                " ",
                *row_key(r),
                r["previous_status"],
                r["previous_reason"],
                "->",
                r["status"],
                r["reason"],
            )
        if common:
            print("Largest absolute changes, signed as current minus prior")
            for k in (
                "delta_gap",
                "delta_step",
                "delta_tilt",
                "center_movement",
                "normal_change_deg",
            ):
                w = max(common, key=lambda r: abs(r[k]))
                print(f"  {k} {w[k]:+.6f}", *(row_key(w) if w[k] else []))
    print("Use --format csv or json for diagnostics, XYZ lips, sensitivity and section directions.")
    print("Screening of a mesh only. No tolerance, clearance or physical fit verdict.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", nargs="?", type=Path, help="full closed P2 vehicle.glb")
    parser.add_argument("--format", choices=("table", "csv", "json"), default="table")
    parser.add_argument("--compare", type=Path, help="prior JSON from the same script and stations")
    parser.add_argument(
        "--pitch",
        type=int,
        metavar="MM",
        help="add stations every MM from each first station (positive integer)",
    )
    parser.add_argument(
        "--group",
        action="append",
        choices=tuple(STATIONS),
        help="restrict to a panel pair, repeatable",
    )
    parser.add_argument(
        "--self-test", action="store_true", help="test analytic synthetic panels without a model"
    )
    opt = parser.parse_args()
    if opt.self_test:
        if opt.model or opt.group or opt.compare or opt.pitch is not None or opt.format != "table":
            parser.error("run --self-test alone")
        self_test()
        return
    if not opt.model:
        parser.error("a model path or --self-test is required")
    if opt.pitch is not None and opt.pitch < 1:
        parser.error("pitch must be a positive integer in millimeters")
    scene = Vehicle(opt.model)
    groups = list(dict.fromkeys(opt.group or STATIONS))
    missing = sorted(
        {pattern.format(hand) for g in groups for pattern in STATIONS[g][:2] for hand in "lr"}
        - set(scene.names)
    )
    if missing:
        raise ValueError("missing component IDs " + ", ".join(missing))
    data = {
        "model_sha256": scene.sha256,
        "components": len(scene.names),
        "component_ids_sha256": hashlib.sha256(
            json.dumps(sorted(scene.names)).encode()
        ).hexdigest(),
        "script_sha256": hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        "python": sys.version.split()[0],
        "numpy": np.__version__,
        "groups": groups,
        "pitch_mm": opt.pitch,
        "units": "mm and degrees",
        "step": "A minus B along local outward normal",
        "opening": "tangent span at 1 mm setback from each fitted shoulder",
        "rows": [
            record(key, args, scene) for key, args in stations(scene, groups, pitch=opt.pitch)
        ],
    }
    if opt.compare:
        compare(data, json.loads(opt.compare.read_bytes()))
    if opt.format == "json":
        json.dump(data, sys.stdout, ensure_ascii=True, allow_nan=False, separators=(",", ":"))
        print()
    elif opt.format == "csv":
        info = {
            k: data[k]
            for k in ("model_sha256", "script_sha256", "previous_sha256", "same_component_ids")
            if k in data
        }
        writer = csv.DictWriter(
            sys.stdout,
            fieldnames=[*info, *dict.fromkeys(k for r in data["rows"] for k in r)],
            lineterminator="\n",
        )
        writer.writeheader()
        writer.writerows(info | r for r in data["rows"])
    else:
        table(data)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, KeyError, TypeError, struct.error, IndexError) as exc:
        sys.exit("seams.py: " + str(exc))
