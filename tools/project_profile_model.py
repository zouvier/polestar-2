"""Read only the registered project surfaces needed for full-size checks."""

import json
import struct
import zlib

import numpy as np

from p2_geometry import require, sha256

PANELS = ("front-door-r", "rear-door-r", "hood", "front-door-l", "rear-door-l")
# Both describe the nominal origin. The CLI's reduced selection requires
# the first spelling. Project panels may extend forward of that plane.
ORIGIN = "Front plane, car center plane, nominal ground"
PROJECT_ORIGIN = "Nominal front plane, car centre plane and stock tyre ground. Body overhangs X=0."
AXES = "+X rearward, +Y vehicle right, +Z up"


def read(path):
    return json.loads(path.read_bytes())


def write(path, data):
    path.write_text(json.dumps(data, allow_nan=False, indent=2, sort_keys=True) + "\n")


def facets(path):
    records = np.fromfile(path, dtype=[("normal", "<3f"), ("tri", "<f4", (3, 3)), ("tag", "<u2")], offset=84)
    return records["tri"]


def keys(triangles):
    # Match bit-for-bit in the installed binary32 frame. Allow cyclic vertex
    # permutations, but do not accept a reversed face.
    v = np.array(triangles, dtype="<f4", order="C", copy=True)
    v[v == 0] = 0
    point = v.view("<u4").reshape(-1, 3, 3)
    start = np.lexsort((point[:, :, 2], point[:, :, 1], point[:, :, 0]))[:, :1]
    rows = v[np.arange(len(v))[:, None], (start + np.arange(3)) % 3]
    return set(rows.reshape(-1, 9).view("V36").ravel().tolist())


class Project:
    """Static two-level assembled GLB, with translation in glTF metres."""

    def __init__(self, root, bundle):
        self.glb = root / "vehicle.glb"
        index = root / "project-map.json"
        self.map = read(index)
        with self.glb.open("rb") as f:
            magic, version, total, length, kind = struct.unpack("<4sIII4s", f.read(20))
            require((magic, version, total, kind) == (b"glTF", 2, self.glb.stat().st_size, b"JSON"), "GLB header")
            self.doc = json.loads(f.read(length))
            self.size, kind = struct.unpack("<I4s", f.read(8))
            self.offset = f.tell()
        require(kind == b"BIN\0" and self.size + self.offset == total, "GLB binary length")
        meta = self.doc["extras"]
        require(
            self.map["units"] == "m" and self.map["axes"] == "glTF"
            and self.map["file"] == self.glb.name and self.map["wheel"] == "factory20"
            and meta["axes"] == "source(X,Y,Z) to glTF(X,Z,-Y)" and meta["units"] == "metre"
            and meta["fit_verified"] is False and meta["parked"] == self.map["parked"]
            and meta["project_exterior_sha256"] == self.map["descriptor_sha256"],
            "Expected matching parked project map and vehicle",
        )
        self.children = set()
        for i in self.doc["scenes"][self.doc["scene"]]["nodes"]:
            parent = self.doc["nodes"][i]
            require(not ({"translation", "matrix", "rotation", "scale"} & parent.keys()), "Transformed assembly")
            self.children.update(parent["children"])
        self.bundle = bundle
        report = bundle / "reports/parts.json"
        data = read(report)
        require(
            data["axes"] == AXES and data["units"] == "mm" and data["fit_verified"] is False
            and data.get("origin", ORIGIN) in (ORIGIN, PROJECT_ORIGIN)
            and data.get("wheel", "factory20") == "factory20"
            and data["component_count"] == len(data["components"]),
            "Expected installed vehicle millimetres",
        )
        self.rows = {r["component_id"]: r for r in data["components"]}
        require(len(self.rows) == data["component_count"], "Duplicate component ID")
        self.inputs = {
            self.glb.name: sha256(self.glb),
            index.name: sha256(index),
            "reports/parts.json": sha256(report),
            "project_exterior": self.map["descriptor_sha256"],
        }
        if data["component_count"] != len(PANELS) or "vehicle_sha256" in data:
            require(data["vehicle_sha256"] == self.inputs["vehicle.glb"]
                    and data["project_map_sha256"] == self.inputs["project-map.json"],
                    "Installed solids and project have different source hashes")

    def array(self, index, position):
        a = self.doc["accessors"][index]
        view = self.doc["bufferViews"][a["bufferView"]]
        kind, ctype, width, dtype = ("VEC3", 5126, 3, "<f4") if position else ("SCALAR", 5125, 1, "<u4")
        count = a["count"] * width
        offset = view.get("byteOffset", 0)
        require(
            a["type"] == kind and a["componentType"] == ctype and "sparse" not in a
            and not a.get("byteOffset", 0) and "byteStride" not in view and view["buffer"] == 0
            and count > 0 and count % 3 == 0 and 4 * count == view["byteLength"]
            and offset >= 0 and offset + 4 * count <= self.size, "Unexpected surface accessor",
        )
        return np.fromfile(self.glb, dtype=dtype, count=count, offset=self.offset + offset).reshape(-1, 3)

    def triangles(self, component, group=None):
        record = self.map["parts"][component]
        result = []
        for i in record["surfaces"]:
            s = self.map["surfaces"][i]
            if group is not None and s.get("group") != group:
                continue
            node = self.doc["nodes"][s["node"]]
            prim = self.doc["meshes"][s["mesh"]]["primitives"][s["primitive"]]
            translation = node.get("translation", [0, 0, 0])
            require(
                s["node"] in self.children and node["mesh"] == s["mesh"] and s["id"] in record["owners"]
                and node["extras"]["component_id"] == s["id"] and translation == s["translation"]
                and not ({"rotation", "scale", "matrix"} & node.keys())
                and prim.get("mode", 4) == 4 and prim["extras"]["source"] == s["source"]
                and prim["extras"].get("group") == s.get("group"), "Surface map mismatch " + component,
            )
            xyz = self.array(prim["attributes"]["POSITION"], True).astype(float)
            faces = self.array(prim["indices"], False)
            require(len(faces) == s["triangles"] and faces.max() < len(xyz) and np.isfinite(xyz).all(), component)
            xyz += translation
            result.append((xyz[:, [0, 2, 1]] * [1000, -1000, 1000])[faces])
        require(bool(result), "No matching surface " + component)
        return np.concatenate(result)

    def panels(self):
        for assembly in PANELS:
            component = "panels-" + assembly
            row = self.rows[component]
            item = self.map["parts"][component]
            require(
                row["individual_stl"] and row["solid_source"] == "exterior" and not row["fit_verified"]
                and row["assembly_id"] == assembly == item["assembly_id"]
                and item["geometry"] == "project" and item["owners"] == [component]
                and all(self.map["surfaces"][i]["source"] == "project" for i in item["surfaces"])
                and row["stl"] == f"parts/stl/{assembly}/{component}.stl", "Expected project skin " + component,
            )
            path = self.bundle / row["stl"]
            binary = path.read_bytes()
            count, = struct.unpack_from("<I", binary, 80)
            require(len(binary) == 84 + 50 * count and count == row["geometry"]["triangles"]
                    and zlib.crc32(binary) == row["stl_crc32"], "Changed installed panel " + component)
            # Only the inner treatment and small seam unions differ. Reject a
            # stale solid even when its catalogue was replaced along with it.
            view = self.triangles(component)
            retained = len(keys(view) & keys(facets(path)))
            detail = row["solid_detail"]
            require(len(view) == detail["source_triangles"] and retained == detail["retained_triangles"] > 0,
                    "Different project surface " + component)
            self.inputs[row["stl"]] = sha256(path)
            print(f"{component}: {retained}/{len(view)} original oriented triangles in installed STL")
            yield row
