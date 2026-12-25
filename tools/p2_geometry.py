"""Read our closed GLB parts back into the original vehicle frame.

Strictly for the C++ exporter's static GLB layout. Reject transforms, stride
changes, extra primitives or malformed buffers instead of ignoring them.
"""
from collections import Counter
from dataclasses import dataclass
from pathlib import Path
import hashlib
import json
import struct

import manifold3d as man
import numpy as np


def require(ok, detail):
    if not ok:
        raise ValueError(detail)


def sha256(path):
    with Path(path).open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def weld(points, triangles):
    # Normal discontinuities use several glTF vertices at the same point.
    # Merge bit-exact float positions only. In particular a small panel
    # gap or a thin inner return must survive this operation.
    a = np.array(points, dtype="<f4", order="C", copy=True)
    a[a == 0] = 0
    _, ids, remap = np.unique(a.view("V12").ravel(), return_index=True, return_inverse=True)
    return a[ids], remap.reshape(-1)[triangles]


def solid(vertices, faces):
    obj = man.Manifold(man.Mesh64(vert_properties=np.ascontiguousarray(vertices, dtype=np.float64),
                                 tri_verts=np.ascontiguousarray(faces, dtype=np.uint64)))
    require(obj.status() == man.Error.NoError and not obj.is_empty() and obj.volume() > 0,
            f"Rejected triangle body {obj.status()}")
    return obj


@dataclass
class Mesh:
    meta: dict
    vertices: np.ndarray
    faces: np.ndarray
    finish: str = ""

    @property
    def id(self):
        return self.meta["component_id"]

    @property
    def track(self):
        return self.meta["motion_track"]

    def solid(self):
        try:
            return solid(self.vertices, self.faces)
        except ValueError as exc:
            raise ValueError(f"{self.id} {exc}") from exc


def glb(path):
    data = Path(path).read_bytes()
    magic, version, length, json_len, kind = struct.unpack_from("<4sIII4s", data)
    require((magic, version, length, kind) == (b"glTF", 2, len(data), b"JSON"), f"Bad header {path}")
    tree = json.loads(data[20:20+json_len])
    size, kind = struct.unpack_from("<I4s", data, 20+json_len)
    offset = 28 + json_len
    require(kind == b"BIN\0" and size + offset == length and tree["buffers"] == [{"byteLength": size}],
            "Invalid binary buffer")
    require(tree["extras"]["axes"] == "source(X,Y,Z) to glTF(X,Z,-Y)" and
            tree["extras"]["units"] == "metre" and tree["extras"]["fit_verified"] is False, "Missing axes")
    nodes = tree["nodes"]
    require(all(not (node.keys() & {"scale", "translation", "rotation", "matrix"}) for node in nodes),
            "Unexpected node transform")
    parents = tree["scenes"][tree["scene"]]["nodes"]
    ids = [idx for p in parents for idx in nodes[p]["children"]]
    require(sorted(ids + parents) == list(range(len(nodes))), "Unreachable nodes")
    require(sorted(nodes[i]["mesh"] for i in ids) == list(range(len(tree["meshes"]))), "Unlinked geometry")

    def values(idx, kind):
        a = tree["accessors"][idx]
        b = tree["bufferViews"][a["bufferView"]]
        ctype, shape, width, dtype = {"point": (5126, "VEC3", 3, "<f4"),
                                      "index": (5125, "SCALAR", 1, "<u4")}[kind]
        n = a["count"] * width
        begin = b.get("byteOffset", 0)
        require(a["type"] == shape and a["componentType"] == ctype and b["buffer"] == 0 and
                n * 4 == b["byteLength"] and begin >= 0 and begin + n * 4 <= size and
                not a.get("byteOffset", 0) and "byteStride" not in b and n > 0 and n % 3 == 0,
                "Unexpected accessor layout")
        return np.frombuffer(data, dtype=dtype, offset=offset+begin, count=n).reshape((-1, 3))

    seen = set()
    for node in nodes:
        if "mesh" not in node:
            continue
        meta = node["extras"]
        prim, = tree["meshes"][node["mesh"]]["primitives"]
        require(node["name"] == meta["component"] and meta["component_id"] not in seen and
                meta["fit_verified"] is False and prim.get("mode", 4) == 4, "Bad component identity")
        seen.add(meta["component_id"])
        pts = values(prim["attributes"]["POSITION"], "point")
        faces = values(prim["indices"], "index")
        require(np.isfinite(pts).all() and faces.max() < len(pts), "Bad mesh array")
        v, f = weld(pts, faces)
        # Rotation from glTF Y-up to vehicle Z-up has determinant +1.
        v = v[:, [0, 2, 1]].astype(np.float64) * [1000., -1000., 1000.]
        mat=prim["material"]
        require(0<=mat<len(tree["materials"]), "Material index out of range")
        yield Mesh(meta, np.ascontiguousarray(v), f,tree["materials"][mat]["name"])


def broad_pairs(a, b, same=False):
    """Inclusive comparisons retain possible face contacts for the narrow test."""
    flag = np.ones((len(a), len(b)), dtype=bool)
    for k in range(3):
        flag &= a[:, k+3, None] >= b[None, :, k]
        flag &= a[:, k, None] <= b[None, :, k+3]
    if same:
        flag = np.triu(flag, 1)
    return np.argwhere(flag)


def common(a, b):
    intersection = a ^ b
    require(intersection.status() == man.Error.NoError, f"Boolean failed {intersection.status()}")
    if intersection.is_empty():
        return None
    volume = intersection.volume()
    require(np.isfinite(volume), "Boolean reported non-finite volume")
    return dict(volume_mm3=volume, bounds_mm=np.array(intersection.bounding_box()).round(6).tolist())
