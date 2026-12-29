"""Serialize p2's checked selection and installed-frame transforms."""
from collections import defaultdict
from html import escape
import json
from pathlib import Path
import struct
import sys
from tempfile import TemporaryDirectory
from xml.etree import ElementTree as ET
from zlib import crc32

# p2 runs with -I. Import only from this source tree and the project Python.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import numpy as np
from scipy.spatial.transform import Rotation

from p2_geometry import require, sha256
from project_solid_mesh import Scene, compact, mm, stl_points
import project_solid_archive as archive


def subset(scene, keys):
    """Copy only reachable resources, retaining texture and material extensions."""
    src = scene.g
    tables, indices, binary = {}, defaultdict(dict), bytearray()

    def textures(obj):
        for name, value in obj.items():
            if name.endswith("Texture"):
                value["index"] = take("textures", value["index"])
            elif isinstance(value, dict):
                textures(value)

    def take(table, index):
        if index in indices[table]:
            return indices[table][index]
        entry = src[table][index]
        if table == "bufferViews":
            offset, length = entry["byteOffset"], entry["byteLength"]
            require(0 <= offset < offset + length <= len(scene.binary), "Invalid buffer range")
            entry["byteOffset"] = len(binary)
            binary.extend(memoryview(scene.binary)[offset:offset + length])
            binary.extend(b"\0" * (-length % 4))
        elif table in ("accessors", "images"):
            entry["bufferView"] = take("bufferViews", entry["bufferView"])
        elif table == "textures":
            entry["source"] = take("images", entry["source"])
            entry["sampler"] = take("samplers", entry["sampler"])
        elif table == "materials":
            textures(entry)
        elif table == "meshes":
            for prim in entry["primitives"]:
                for attr, value in prim["attributes"].items():
                    prim["attributes"][attr] = take("accessors", value)
                prim["indices"] = take("accessors", prim["indices"])
                prim["material"] = take("materials", prim["material"])
        dest = tables.setdefault(table, [])
        indices[table][index] = len(dest)
        dest.append(entry)
        return len(dest) - 1

    nodes, roots = [], []
    for parent in src["scenes"][src["scene"]]["nodes"]:
        group = src["nodes"][parent]
        children = []
        for i in group["children"]:
            node = src["nodes"][i]
            if node["extras"]["component_id"] in keys:
                node["mesh"] = take("meshes", node["mesh"])
                children.append(len(nodes))
                nodes.append(node)
        if children:
            roots.append(len(nodes))
            nodes.append(dict(group, children=children))
    return (dict(asset=src["asset"], extras=src["extras"], extensionsUsed=src["extensionsUsed"],
                 scene=0, scenes=[dict(nodes=roots)], nodes=nodes, buffers=[dict(byteLength=len(binary))],
                 **tables), binary)


def glb(path, scene, keys, poses, job):
    # A full pose changes the JSON only. Keep every vertex, material, UV,
    # texture, normal and index byte, including the shared metadata nodes.
    g, data = scene.g, scene.binary
    if "report" in job:
        report = job["report"]
        g["extras"]["pose"] = {**g["extras"]["parked"], **report["angles_deg"], **report["stroke_percent"]}
        for key, (rotation, shift) in poses.items():
            part = scene.parts[key]
            node = g["nodes"][part["node"]]
            position = rotation.apply(mm(part["translation"])) + shift
            node["translation"] = (position[[0, 2, 1]] * [.001, .001, -.001]).tolist()
            x, y, z, w = rotation.as_quat().tolist()
            node["rotation"] = [x, z, -y, w]
    elif len(keys) != len(g["meshes"]):
        g, data = subset(scene, keys)
    header = json.dumps(g, allow_nan=False, separators=(",", ":")).encode()
    header += b" " * (-len(header) % 4)
    with path.open("xb") as out:
        out.write(struct.pack("<4sIII4s", b"glTF", 2, len(header) + len(data) + 28, len(header), b"JSON"))
        out.write(header)
        out.write(struct.pack("<I4s", len(data), b"BIN\0"))
        out.write(data)


def assembly(path, scene, selected, poses, scale):
    def emit(write, palette):
        write(archive.header("P2 MY24 PPP | installed components", scale))
        # The installed palette already has the extra plate finish added
        # by the native-to-project packager. Keep every slot exactly once.
        colors = ET.fromstring(palette)
        slots = {}
        for base in list(colors):
            name = base.attrib["name"]
            if name in slots:
                require(base.attrib == colors[slots[name]].attrib, "Inconsistent palette")
                colors.remove(base)
            else:
                slots[name] = len(slots)
        write(ET.tostring(colors) + b"\n")
        groups = defaultdict(list)
        index = 1
        for key, row in selected.items():
            raw = (scene.root / row["stl"]).read_bytes()
            require(crc32(raw) == row["stl_crc32"], "Changed STL " + key)
            points = stl_points(raw)
            v, f = compact(points.reshape(-1, 3), np.arange(points.size // 3).reshape(-1, 3))
            labels = archive.materials(scene, key, slots, v, f)
            if key in poses:
                rotation, shift = poses[key]
                v = rotation.apply(v) + shift
            index += 1
            groups[row["assembly"]].append(index)
            name, slot = escape(row["component"]), slots[row["finish"]]
            write((f'<object id="{index}" type="model" name="{name}" partnumber="{key}" '
                   f'pid="1" pindex="{slot}">').encode())
            archive.mesh_xml(write, v * scale, f, labels)

        def group(title, children):
            nonlocal index
            index += 1
            write(f'<object id="{index}" type="model" name="{escape(title)}"><components>\n'.encode())
            for child in children:
                write(f'<component objectid="{child}"/>\n'.encode())
            write(b"</components></object>\n")
            return index

        refs = [group(name, members) for name, members in sorted(groups.items())]
        archive.finish(write, group("P2 MY24 | reference", refs))

    archive.package(scene.root, path, emit)


def export(root, out, job):
    doc = json.loads((root / "reports/parts.json").read_bytes())
    for name, field in (("project-map.json", "project_map_sha256"), ("vehicle.glb", "vehicle_sha256")):
        file = root / name
        require(file.resolve() == file and sha256(file) == doc[field], "Wrong project file " + name)
    scene = Scene(root)
    rows = doc["components"]
    selected, poses = {}, {}
    for row in rows:
        key = row["component_id"]
        part = scene.parts[key]
        node = scene.g["nodes"][part["node"]]["extras"]
        require(node["motion_track"] == row["motion_track"] and part["assembly_id"] == row["assembly_id"]
                and part["owners"] == [row.get("shared_owner", key)] and scene.source(key) == row["solid_source"],
                "Mismatched project owner " + key)
        if row["solid_source"] == "translated":
            require(np.array_equal(mm(part["translation"]), row["solid_detail"]["translation_mm"]),
                    "Mismatched installed position " + key)
        match = job["id"] in ("all", row["assembly_id"]) if job["assembly"] else key == job["id"]
        if match and row["individual_stl"]:
            selected[key] = row
    require(len(selected) == job["count"] > 0, "Selection changed")
    for t in job.get("transforms", []):
        transform = Rotation.from_quat(t["q"]), np.array(t["mm"])
        for i in t["rows"]:
            key = rows[i]["component_id"]
            require(key in selected and key not in poses, "Stale pose " + key)
            poses[key] = transform
    out.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=out.parent) as scratch:
        staged = Path(scratch) / out.name
        if out.suffix == ".glb":
            glb(staged, scene, selected, poses, job)
        else:
            assembly(staged, scene, selected, poses, job["scale"])
        out.touch(exist_ok=False)
        staged.replace(out)
    if "report" in job:
        print(json.dumps(job["report"], indent=2))


if __name__ == "__main__":
    try:
        export(Path(sys.argv[1]), Path(sys.argv[2]), json.loads(sys.argv[3]))
    except Exception as exc:
        sys.exit(f"p2: {exc}")
