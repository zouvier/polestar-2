"""Read a parked project GLB alongside its owner map. Write indexed mm meshes."""
import hashlib
import json
import struct
from dataclasses import dataclass
from pathlib import Path
from zlib import crc32

import numpy as np
import manifold3d as man

from p2_geometry import require, solid
from project_solid_shell import boundary, compact, contacts, cross, single, unit

DESCRIPTOR = "ed0dcc19a1f744ca861e2bdba9dde4b3ca105d9c9a34c7603241ba87d582042b"
HEADER = b"P2 MY24 | mm | reconstructed display model | no physical fit validation"
STL = np.dtype([("normal", "<f4", (3,)), ("xyz", "<f4", (3, 3)), ("attr", "<u2")])


def read_json(path):
    return Path(path).read_text(encoding="utf-8")


def mm(x):
    return np.asarray(x, dtype="d")[..., [0, 2, 1]] * [1000., -1000., 1000.]


class Scene:
    def __init__(self, root):
        self.root = Path(root)
        doc = json.loads(read_json(self.root / "project-map.json"))
        self.parts = doc["parts"]
        self.surfaces = doc["surfaces"]
        path = self.root / "vehicle.glb"
        with path.open("rb") as stream:
            magic, version, size, length, kind = struct.unpack("<4sIII4s", stream.read(20))
            require((magic, version, size, kind) == (b"glTF", 2, path.stat().st_size, b"JSON"), "GLB header")
            g = self.g = json.loads(stream.read(length))
            count, kind = struct.unpack("<I4s", stream.read(8))
            start = stream.tell()
        self.binary = np.memmap(path, dtype="u1", mode="r", offset=start, shape=(count,))
        extras = g["extras"]
        require(count + start == size and kind == b"BIN\0" and g["buffers"] == [{"byteLength": count}], "GLB buffer")
        require(doc["units"] == "m" and doc["axes"] == "glTF" and doc["wheel"] == "factory20" and
                doc["version"] == 1 and doc["file"] == path.name and extras["units"] == "metre" and
                extras["axes"] == "source(X,Y,Z) to glTF(X,Z,-Y)" and extras["fit_verified"] is False and
                doc["descriptor_sha256"] == extras["project_exterior_sha256"] == DESCRIPTOR, "Wrong project model")
        nodes = g["nodes"]
        parents = g["scenes"][g["scene"]]["nodes"]
        leaves = [i for j in parents for i in nodes[j]["children"]]
        require(len(self.parts) == 5634 and len({p["assembly_id"] for p in self.parts.values()}) == 129 and
                sorted(leaves) == sorted(p["node"] for p in self.parts.values()) and
                sorted(parents + leaves) == list(range(len(nodes))) and
                all(not n.keys() & {"scale", "rotation", "matrix"} for n in nodes) and
                all("translation" not in nodes[j] for j in parents), "Unexpected installed hierarchy")
        used = []
        for key, part in self.parts.items():
            node = nodes[part["node"]]
            owner, = part["owners"]
            require(node["extras"]["component_id"] == key and node["extras"]["project_owner"] == owner and
                    node["extras"]["assembly_id"] == part["assembly_id"] and part["surfaces"] and
                    node.get("translation", [0, 0, 0]) == part["translation"], "Owner or position " + key)
            if part["geometry"] == "shared":
                target = self.parts[owner]
                require("mesh" not in node and target["geometry"] != "shared" and
                        target["assembly_id"] == part["assembly_id"] and
                        part["surfaces"] == target["surfaces"], "Invalid alias " + key)
                continue
            require(key == owner, "Orphan solid " + key)
            prims = g["meshes"][node["mesh"]]["primitives"]
            require(len(prims) == len(part["surfaces"]), "Missing surface " + key)
            for j, i in enumerate(part["surfaces"]):
                s = self.surfaces[i]
                require(s["id"] == key and s["node"] == part["node"] and
                        s["mesh"] == node["mesh"] and s["translation"] == part["translation"] and
                        s["primitive"] == j and s["materialIndex"] == prims[j]["material"] and
                        prims[j].get("mode", 4) == 4, "Unexpected primitive " + key)
                used.append(i)
        project = [s for s in self.surfaces if s["source"] == "project"]
        require(sorted(used) == list(range(len(self.surfaces))) and len(project) == 364 and
                sum(s["triangles"] for s in project) == 530350 and
                sum(s["source"] == "screen" for s in self.surfaces) == 4, "Project completeness")

    def values(self, index, width):
        a = self.g["accessors"][index]
        v = self.g["bufferViews"][a["bufferView"]]
        kind = {5126: "<f4", 5125: "<u4", 5123: "<u2"}[a["componentType"]]
        n = a["count"] * width
        off = v.get("byteOffset", 0)
        require(not a.get("byteOffset", 0) and a["type"] == {1: "SCALAR", 3: "VEC3"}[width] and
                (kind == "<f4") == (width == 3) and "sparse" not in a and v["buffer"] == 0 and
                "byteStride" not in v and n * np.dtype(kind).itemsize == v["byteLength"] and
                0 <= off < off + v["byteLength"] <= len(self.binary), "Unexpected accessor")
        return np.frombuffer(self.binary, dtype=kind, count=n, offset=off).reshape(-1, 3)

    def read(self, s):
        prim = self.g["meshes"][s["mesh"]]["primitives"][s["primitive"]]
        x = self.values(prim["attributes"]["POSITION"], 3)
        f = self.values(prim["indices"], 1)
        require(len(f) == s["triangles"] and f.max() < len(x) and np.isfinite(x).all(), "Bad geometry")
        return mm(x.astype("d") + s["translation"]), f.astype(np.int64)

    def items(self, key):
        return [self.surfaces[i] for i in self.parts[key]["surfaces"]]

    def source(self, key):
        rec = self.parts[key]
        if rec["geometry"] == "shared":
            return "alias"
        if any(p["source"] == "project" for p in self.items(key)):
            return "exterior"
        if rec["geometry"] == "fitted":
            return "fitted"
        return "translated" if any(rec["translation"]) else "unchanged"


def stl_points(data):
    require(data[:80] == HEADER.ljust(80, b"\0") and
            len(data) == 84 + 50 * struct.unpack_from("<I", data, 80)[0], "Invalid STL")
    entries = np.frombuffer(data, offset=84, dtype=STL)
    require(not entries["attr"].any() and np.isfinite(entries["xyz"]).all(), "STL data")
    return entries["xyz"]


def stl_bytes(x, f):
    a = np.zeros(len(f), dtype=STL)
    a["xyz"] = x[f]
    q = a["xyz"].astype("d")
    a["normal"] = unit(np.cross(q[:, 1] - q[:, 0], q[:, 2] - q[:, 0]))
    return HEADER.ljust(80, b"\0") + struct.pack("<I", len(f)) + a.tobytes()


def write_file(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("xb") as stream:
        stream.write(data)


def save_json(path, obj):
    write_file(path, (json.dumps(obj, sort_keys=True, allow_nan=False, indent=2) + "\n").encode())


def stats(x, f, check=True):
    if check:
        require(not len(boundary(x, f)) and not len(contacts(x, f)), "Open shell or self-intersection")
        require(len(np.unique(x, axis=0)) == len(x), "Coincident vertices")
    area = np.linalg.norm(cross(x, f), axis=1)
    obj = solid(x, f)
    require(area.min() > 0 and obj.num_tri() == len(f), "Zero area or changed triangle count")
    pieces = obj.decompose()
    require(all(p.volume() > 0 for p in pieces), "Nonpositive shell")
    return dict(triangles=len(f), vertices=len(x), shells=len(pieces), degenerate_triangles=0,
                genus=sum(p.genus() for p in pieces), surface_mm2=float(area.sum() / 2),
                volume_mm3=obj.volume(), min_mm=x.min(0).tolist(), max_mm=x.max(0).tolist(),
                spans_mm=np.ptp(x, axis=0).tolist())


def joined(pieces):
    vertices, faces, n = [], [], 0
    for x, f in pieces:
        vertices.append(x)
        faces.append(f + n)
        n += len(x)
    return np.vstack(vertices), np.vstack(faces)


def combine(pieces, fine=False):
    x, f = joined(pieces)
    if len(pieces) == 1 or not len(contacts(x, f)) and len(np.unique(x, axis=0)) == len(x):
        return x, f, False
    # The viewer can place overlapping bands on one owner. Resolve only
    # overlaps within that component. Do not fuse independently moving parts.
    obj = man.Manifold.batch_boolean([solid(p, t) for p, t in pieces], man.OpType.Add)
    for epsilon in ((3e-8, 4e-8, 5e-8) if fine else ()) + (1e-7, 2e-7, 5e-7, 1e-6, 3e-6):
        mesh = obj.with_precision(epsilon).remove_degenerates().to_mesh64()
        out = single(mesh.vert_properties)
        tri = np.asarray(mesh.tri_verts, dtype=np.int64)
        if len(out) and len(np.unique(out, axis=0)) == len(out) and not len(contacts(out, tri)):
            return out, tri, True
    raise ValueError("Unable to join surface bands in binary32")


def triangle_keys(x, f):
    # Winding-preserving comparison independent of start corner.
    tri = single(x)[f].astype("<f4")
    tri[tri == 0] = 0
    pts = tri.view("<u4").reshape(len(f), 3, 3)
    start = np.lexsort((pts[:, :, 2], pts[:, :, 1], pts[:, :, 0]))[:, 0]
    order = (start[:, None] + np.arange(3)) % 3
    return tri[np.arange(len(f))[:, None], order].reshape(-1, 9).view("V36").ravel()
