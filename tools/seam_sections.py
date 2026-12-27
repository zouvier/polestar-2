"""Inspect full component cross-sections beside the closed P2 seam gauge.

No fit verdict. Whole-profile distance, signed projection and a fitted
shoulder opening are different quantities. No change to seams.py statuses.
"""
import argparse
import hashlib
import json
import os
import sys
from dataclasses import dataclass
from pathlib import Path

if __name__ == "__main__":
    for key in (
        "OMP_NUM_THREADS", "VECLIB_MAXIMUM_THREADS", "OPENBLAS_NUM_THREADS",
        "NUMEXPR_NUM_THREADS", "MKL_NUM_THREADS", "BLIS_NUM_THREADS",
    ):
        os.environ[key] = "1"

import numpy as np

import seams


@dataclass
class Frame:
    center: np.ndarray
    along: np.ndarray
    across: np.ndarray
    normal: np.ndarray

    @property
    def basis(self):
        return np.stack([self.across, self.normal], axis=1)

    def xyz(self, xy):
        return self.center + np.asarray(xy) @ self.basis.T


@dataclass
class Section:
    name: str
    uv: np.ndarray
    faces: np.ndarray
    normals: np.ndarray


def plane(args):
    """Keep the gauge plane even if its visibility check later vetoes a row."""
    try:
        z = seams.at_station(*args)
    except seams.Reject:
        _, p, t, across, hint = args
        r, n = seams.frame(t, hint, across)
        return Frame(p, t, r, n), None
    return Frame(z["center"], z["travel"], z["across"], z["normal"]), z


def section(mesh, name, f):
    """Complete plane intersection with original triangle indices. No depth crop."""
    t = f.along
    u, v = np.maximum(t, 0.0), np.minimum(t, 0.0)
    shift = f.center @ t
    # Bounds in the existing reader are float32. Pad for their rounding.
    indices = np.flatnonzero(
        (mesh.high @ u + mesh.low @ v >= shift - 0.002)
        & (mesh.low @ u + mesh.high @ v <= shift + 0.002)
    )
    tri = mesh.v[mesh.f[indices]]
    d = (tri - f.center) @ t
    if (abs(d) < 1e-10).any():
        raise seams.Reject("cut through vertex or coplanar feature of " + name)
    sign = d > 0
    keep = sign.any(1) & ~sign.all(1)
    if not keep.any():
        raise seams.Reject("empty section of " + name)
    tri, d, sign = tri[keep], d[keep], sign[keep]
    i, j = np.where(sign != np.roll(sign, -1, axis=1))
    k = (j + 1) % 3
    w = d[i, j] / (d[i, j] - d[i, k])
    points = tri[i, j] + w[:, None] * (tri[i, k] - tri[i, j])
    uv = ((points - f.center) @ f.basis).reshape(-1, 2, 2)
    normal = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    length = np.linalg.norm(normal, axis=1)
    if (length <= 1e-12).any() or (np.linalg.norm(uv[:, 1] - uv[:, 0], axis=1) <= 1e-10).any():
        raise seams.Reject("degenerate intersection of " + name)
    return Section(name, uv, indices[keep], normal / length[:, None])


def sq(v):
    return (v * v).sum(axis=-1)


def cross(a, b):
    return a[:, 0] * b[:, 1] - b[:, 0] * a[:, 1]


def closest(a, b):
    """Euclidean distance between two complete 2-D segment sets and witnesses.

    A real endpoint pair bounds the search. A pair of boxes separated by
    more than that bound cannot win. Evaluate crossings and all four
    projections on each surviving segment pair, including parallel overlap.
    """
    if len(a) == 0 or len(b) == 0:
        raise seams.Reject("empty segment set")
    p = a.reshape(-1, 2)
    q = b.reshape(-1, 2)
    p0, q0 = p[np.argmin(sq(p))], q[np.argmin(sq(q))]
    bound = min(sq(q - p0).min(), sq(p - q0).min())
    al, ah = a.min(axis=1), a.max(axis=1)
    bl, bh = b.min(axis=1), b.max(axis=1)

    def keep(low, high, other_low, other_high):
        delta = np.maximum(other_low.min(0) - high, low - other_high.max(0))
        return np.flatnonzero(sq(np.maximum(delta, 0)) <= bound + 1e-10)

    ia, ib = keep(al, ah, bl, bh), keep(bl, bh, al, ah)
    best = np.inf
    answer = None
    chunk = max(1, 65536 // max(1, len(ib)))
    for offset in range(0, len(ia), chunk):
        rows = ia[offset:offset + chunk]
        separation = np.maximum(bl[ib] - ah[rows, None], al[rows, None] - bh[ib])
        i, j = np.nonzero(sq(np.maximum(separation, 0)) <= bound + 1e-10)
        if not len(i):
            continue
        i, j = rows[i], ib[j]
        x, y = a[i, 0], b[j, 0]
        u, v = a[i, 1] - x, b[j, 1] - y
        det = cross(u, v)
        s = cross(y - x, v)
        t = cross(y - x, u)
        inside = (det != 0) & (s * det >= 0) & (t * det >= 0)
        ix = np.flatnonzero(inside & (abs(s) <= abs(det)) & (abs(t) <= abs(det)))
        if len(ix):
            k = ix[0]
            z = x[k] + u[k] * (s[k] / det[k])
            return i[k], j[k], z, z

        def foot(pt, base, direction):
            w = ((pt - base) * direction).sum(1) / sq(direction)
            return base + np.clip(w, 0, 1)[:, None] * direction

        for r, h in (
            (x, foot(x, y, v)), (x + u, foot(x + u, y, v)),
            (foot(y, x, u), y), (foot(y + v, x, u), y + v),
        ):
            dist = sq(r - h)
            k = int(dist.argmin())
            if dist[k] < best:
                best = dist[k]
                answer = i[k], j[k], r[k], h[k]
    if answer is None:
        raise seams.Reject("no segment candidates")
    return answer


def witness(f, part, i, p):
    return {
        "id": part.name, "triangle": int(part.faces[i]),
        "xyz": f.xyz(p), "uv": p, "face_normal": part.normals[i],
        "dot_out": part.normals[i] @ f.normal,
    }


def pair(f, a, b, result):
    i, j, p, q = result
    return {
        "distance": np.linalg.norm(q - p), "du": q[0] - p[0], "dv": q[1] - p[1],
        "A": witness(f, a, i, p), "B": witness(f, b, j, q),
    }


def extreme(part, sign):
    p = part.uv.reshape(-1, 2)
    x = p[:, 0] * sign
    ties = np.flatnonzero(x >= x.max() - 1e-9)
    k = ties[np.argmax(p[ties, 1])]
    return k // 2, p[k]


def projected(f, a, b):
    i, p = extreme(a, 1)
    j, q = extreme(b, -1)
    return pair(f, a, b, (i, j, p, q))


def local_contour(q):
    """Nearest complete loop to the frame origin, never a width/depth crop."""
    # Match floating-point re-evaluations of shared edges only for connectivity.
    nodes = {}
    edges = []
    for i, (a, b) in enumerate(q.uv.round(7)):
        x, y = tuple(a), tuple(b)
        if x == y:
            raise seams.Reject("unresolved short segment of " + q.name)
        for key in (x, y):
            nodes.setdefault(key, []).append(i)
        edges.append((x, y))
    if any(len(pair) != 2 for pair in nodes.values()):
        raise seams.Reject("open or ambiguous contour of " + q.name)
    a = q.uv[:, 0]
    d = q.uv[:, 1] - a
    scale = np.clip(-(a * d).sum(1) / sq(d), 0, 1)
    distance = np.linalg.norm(a + scale[:, None] * d, axis=1)
    seen = np.zeros(len(edges), dtype=bool)
    loops = []
    for i in range(len(edges)):
        if seen[i]:
            continue
        pending, ids = [i], []
        while pending:
            j = pending.pop()
            if seen[j]:
                continue
            seen[j] = True
            ids.append(j)
            for key in edges[j]:
                pending.extend(nodes[key])
        if len(ids) < 3:
            raise seams.Reject("incomplete loop of " + q.name)
        loops.append((distance[ids].min(), sorted(ids)))
    loops.sort()
    if len(loops) > 1 and loops[1][0] - loops[0][0] <= 1e-5:
        raise seams.Reject("ambiguous nearest contour of " + q.name)
    ind = loops[0][1]
    return Section(q.name, q.uv[ind], q.faces[ind], q.normals[ind])


def inspect(f, a, b):
    return {
        "minimum": pair(f, a, b, closest(a.uv, b.uv)),
        "profile_support": projected(f, a, b),
        "segment_counts": [len(a.uv), len(b.uv)],
    }


def clean(o):
    if isinstance(o, np.ndarray):
        return clean(o.tolist())
    if isinstance(o, (float, np.floating)):
        return round(float(o), 9)
    if isinstance(o, np.bool_):
        return bool(o)
    if isinstance(o, np.integer):
        return int(o)
    if isinstance(o, dict):
        return {k: clean(v) for k, v in o.items()}
    if isinstance(o, (tuple, list)):
        return list(map(clean, o))
    return o


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    parser.add_argument("--group", action="append", choices=tuple(seams.STATIONS))
    parser.add_argument("--controls", action="store_true", help="include measured rows too")
    opt = parser.parse_args()
    scene = seams.Vehicle(opt.model)
    rows = []
    for key, args in seams.stations(scene, dict.fromkeys(opt.group or seams.STATIONS)):
        gauge = seams.record(key, args, scene)
        if gauge["status"] == "measured" and not opt.controls:
            continue
        f, z = plane(args)
        row = {
            "gauge": gauge, "frame": vars(f),
            "plane": "normal recut" if z is not None else "axial guide",
        }
        try:
            a, b = [section(scene.mesh(k), k, f) for k in key[2]]
            row["full_profiles"] = inspect(f, a, b)
            row["nearest_loops"] = inspect(f, local_contour(a), local_contour(b))
        except seams.Reject as exc:
            row["unknown"] = str(exc)
        rows.append(row)
    out = {
        "model_sha256": scene.sha256,
        "gauge_sha256": hashlib.sha256(Path(seams.__file__).read_bytes()).hexdigest(),
        "components": len(scene.names), "units": "model mm",
        "scope": "Section estimates only. Verify visibility and feature identity separately.",
        "rows": rows,
    }
    json.dump(clean(out), sys.stdout, allow_nan=False, separators=(",", ":"))
    print()


if __name__ == "__main__":
    main()
