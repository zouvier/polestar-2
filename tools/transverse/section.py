"""Exact lateral rays on the stationary P2 GLB, in vehicle millimetres."""
from pathlib import Path
import sys

import numpy as np


def engine(tools=None):
    """Resolve the project loader from a tools sibling or an explicit directory."""
    if tools is None:
        for path in Path(__file__).resolve().parents:
            if (path / "p2_geometry.py").is_file():
                tools = path
                break
            if (path / "tools/p2_geometry.py").is_file():
                tools = path / "tools"
                break
    if tools is None or not (Path(tools) / "p2_geometry.py").is_file():
        raise ValueError("Specify --tools with the directory containing p2_geometry.py")
    import importlib.util
    spec = importlib.util.spec_from_file_location("_p2_geometry", Path(tools) / "p2_geometry.py")
    mod = importlib.util.module_from_spec(spec)
    sys.modules[spec.name] = mod
    spec.loader.exec_module(mod)
    return mod


def cut(points, faces, zmin, zmax, z):
    """Each straddling triangle gives one segment. Top endpoints are open."""
    tri = faces[(zmin <= z) & (z < zmax)]
    if not len(tri):
        return np.empty((0, 2, 2))
    v = points[tri]
    above = v[:, :, 2] > z
    i, j = np.nonzero(above != np.roll(above, -1, axis=1))
    a, b = v[i, j], v[i, (j + 1) % 3]
    rate = ((z - a[:, 2]) / (b[:, 2] - a[:, 2]))[:, None]
    return (a[:, :2] + rate * (b[:, :2] - a[:, :2])).reshape(-1, 2, 2)


def sample(segments, x):
    """Largest signed-outboard y at each ascending x. Preserve an actual miss."""
    hit = np.full(len(x), -np.inf)
    if not len(segments):
        return hit
    a, b = segments[:, 0], segments[:, 1]
    start = np.searchsorted(x, np.minimum(a[:, 0], b[:, 0]), side="left")
    end = np.searchsorted(x, np.maximum(a[:, 0], b[:, 0]), side="right")
    use = np.flatnonzero(end > start)
    if not len(use):
        return hit
    n = end[use] - start[use]
    idx = np.repeat(use, n)
    pos = np.arange(len(idx)) + np.repeat(end[use] - np.cumsum(n), n)
    dx = b[idx, 0] - a[idx, 0]
    t = np.divide(x[pos] - a[idx, 0], dx, out=np.zeros(len(idx)), where=dx != 0)
    y = np.where(dx == 0, np.maximum(a[idx, 1], b[idx, 1]),
                 a[idx, 1] + (b[idx, 1] - a[idx, 1]) * t)
    np.maximum.at(hit, pos, y)
    return hit


class Sections:
    def __init__(self, file, side, geom):
        self.sign = -1 if side == "left" else 1
        suffix = "-" + side[0]
        self.front = "panels-front-door" + suffix
        self.rear = "panels-rear-door" + suffix
        self.doors = {self.front, self.rear}
        self.fender = "panels-front-fender" + suffix
        self.quarter = "panels-rear-quarter-and-roof-rail" + suffix
        self.parts, self.records, self.axle, self.scope = {}, {}, [], {}
        for part in geom.glb(file):
            self.records[part.id] = part.meta
            v, f = part.vertices, part.faces
            if part.meta["role"] == "tyre" and "front" in part.meta["assembly_id"]:
                self.axle.append(float((v[:, 0].max() + v[:, 0].min()) / 2))
            v[:, 1] *= self.sign
            if self.sign < 0:  # Preserve outward winding under reflection.
                f = f[:, ::-1]
            if v[:, 1].max() <= 300:
                continue
            z = v[f, 2]
            self.parts[part.id] = v, f, z.min(axis=1), z.max(axis=1)
            self.scope[part.id] = (v.min(axis=0), v.max(axis=0))
        if not self.doors <= self.parts.keys():
            raise ValueError(f"Both installed {side} door skins are required")
        self.partial = not self.axle or not any(r.get("class") == "Handles" for r in self.records.values())

    def row(self, xs, z):
        x, remap = np.unique(np.asarray(xs, dtype=float), return_inverse=True)
        y = np.full(len(x), -np.inf)
        skin = np.full(len(x), -np.inf)
        owner = np.full(len(x), "", dtype=object)
        panel = np.full(len(x), "", dtype=object)
        seams = {}
        for key, arrays in self.parts.items():
            low, high = self.scope[key]
            if z < low[2] or z >= high[2]:
                continue
            if key not in self.doors and key not in (self.fender, self.quarter):
                if high[0] < x[0] or low[0] > x[-1]:
                    continue
                if high[1] <= 300:
                    continue
            seg = cut(*arrays, z)
            if not len(seg):
                continue
            if key in self.doors or key in (self.fender, self.quarter):
                pts = seg.reshape(-1, 2)
                pts = pts[pts[:, 1] > 400]
                if len(pts):
                    seams[key] = (float(pts[:, 0].min()), float(pts[:, 0].max()))
            h = sample(seg, x)
            new = (h > y) & (h > 300)
            y[new] = h[new]
            owner[new] = key
            if self.records[key]["class"] == "Panels":
                new = (h > skin) & (h > 300)
                skin[new] = h[new]
                panel[new] = key
        result = []
        for i in remap.reshape(-1):
            # Include both first hit and exposed sheet, even behind trim.
            result.append({"owner": owner[i], "outer": float(y[i]) if owner[i] else None,
                           "panel": panel[i], "skin": float(skin[i]) if panel[i] else None})
        return result, seams
