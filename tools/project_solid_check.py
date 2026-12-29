"""Read the delivered bytes, independently of the GLB and mesh writers."""
import argparse
import csv
import json
from pathlib import Path
import re
from xml.etree import ElementTree as ET
from xml.parsers.expat import ParserCreate
from zipfile import ZipFile
import zlib

import numpy as np

from p2_geometry import require, sha256
from project_solid_mesh import Scene, compact, stats, stl_points, triangle_keys
from project_solid_shell import cross, unit


def vertices(payload):
    first, rest = payload.split(b"</vertices><triangles>")
    numbers = first.split(b"<vertices>")[1].replace(b"<vertex ", b"").translate(None, b'xyz="/>')
    xyz = np.fromstring(numbers, sep=" ", dtype=np.float64).reshape(-1, 3)
    faces = rest.split(b"</triangles>")[0]
    faces = re.sub(rb' pid="1" p1="\d+"', b"", faces)
    tri = np.fromstring(re.sub(rb'<triangle v1="| v2="| v3="|"/>', b" ", faces).replace(b'"', b' '),
                        sep=" ", dtype=np.int64).reshape(-1, 3)
    require(tri.min() >= 0 and tri.max() < len(xyz) and np.isfinite(xyz).all(), "Invalid 3MF mesh")
    require(len(tri) == faces.count(b"<triangle ") and len(xyz) == first.count(b"<vertex "), "Incomplete mesh")
    return xyz, tri


def objects(path):
    # Parse the entire XML with Expat and check each object as it arrives.
    # Avoid retaining a multi-gigabyte syntax tree for the full assembly.
    xml = ParserCreate()
    with ZipFile(path) as archive:
        require(sorted(archive.namelist()) == ["3D/3dmodel.model", "[Content_Types].xml", "_rels/.rels"],
                "3MF archive entries")
        for name in ("[Content_Types].xml", "_rels/.rels"):
            ET.fromstring(archive.read(name))
        with archive.open("3D/3dmodel.model") as stream:
            buffer = bytearray()
            start = True
            while chunk := stream.read(2**20):
                xml.Parse(chunk, False)
                if start:
                    require(b'unit="millimeter"' in chunk and b'non-commercial education' in chunk and
                            b'Physical fit unverified' in chunk, "3MF units or notice")
                    start = False
                require(b" transform=" not in chunk, "Unexpected nested transform")
                buffer.extend(chunk)
                while (end := buffer.find(b"</object>")) >= 0:
                    item = buffer[:end+9]
                    del buffer[:end+9]
                    header = item[item.index(b"<object "):].split(b">", 1)[0]
                    meta = ET.fromstring(header + b"/>")
                    if b"<mesh>" in item:
                        yield "mesh", meta.attrib, vertices(bytes(item))
                    else:
                        links = ET.fromstring(item[item.index(b"<object "):])
                        yield "links", meta.attrib, [int(e.attrib["objectid"]) for e in links[0]]
            xml.Parse(b"", True)
            items = re.findall(rb'<item objectid="(\d+)"/>', buffer)
            require(len(items) == 1, "3MF root")
            yield "build", {}, int(items[0])


def verify_assembly(root, project, check_all=True):
    scene = Scene(project)
    doc = json.loads((root / "reports/parts.json").read_bytes())
    require(doc["vehicle_sha256"] == sha256(project / "vehicle.glb") and
            doc["project_map_sha256"] == sha256(project / "project-map.json"), "Stale project input")
    rows = {r["component_id"]: r for r in doc["components"]}
    require(len(rows) == doc["component_count"] == 5634 and doc["fit_verified"] is False, "Catalogue")
    with (root / "parts/parts.csv").open(newline="", encoding="utf-8") as stream:
        table = {r["component_id"]: r for r in csv.DictReader(stream)}
    keys = set()
    for key, row in rows.items():
        rec = scene.parts[key]
        require(scene.source(key) == row["solid_source"] == table[key]["solid_source"] and
                row["assembly_id"] == rec["assembly_id"] and not row["fit_verified"], key)
        if rec["geometry"] == "shared":
            require(not row["individual_stl"] and "stl" not in row and "geometry" not in row and
                    row["shared_owner"] == rec["owners"][0] and not table[key]["stl"], key)
        else:
            require(row["individual_stl"] and row["stl"] == table[key]["stl"], key)
            keys.add(key)
    require(len(keys) == doc["installed_solid_count"] == 5396 and
            {root / rows[k]["stl"] for k in keys} == set((root / "parts/stl").rglob("*.stl")), "Orphan STL")
    leaves, groups, total = {}, {}, 0
    refs = set()
    for kind, fields, payload in objects(root / "parts/P2-assembled-mm.3mf"):
        if kind == "build":
            require(payload in groups and set(groups[payload]) == set(groups) - {payload} and
                    len(groups[payload]) == 129, "3MF top assemblies")
            continue
        obj = int(fields["id"])
        require(obj not in refs and obj > 1, "Duplicate 3MF ID")
        refs.add(obj)
        if kind == "links":
            require(len(payload) == len(set(payload)) and set(payload) < refs, "Broken assembly links")
            groups[obj] = payload
            if set(payload) <= set(leaves):
                require(all(rows[leaves[i]]["assembly"] == fields["name"] for i in payload), "Assembly owner")
            continue
        key = fields["partnumber"]
        keys.remove(key)
        row = rows[key]
        require(fields["name"] == row["component"] and fields["pid"] == "1", key)
        leaves[obj] = key
        x, f = payload
        data = (root / row["stl"]).read_bytes()
        require(zlib.crc32(data) == row["stl_crc32"] and np.array_equal(x[f], stl_points(data)) and
                len(f) == row["geometry"]["triangles"], "STL / 3MF mismatch " + key)
        total += len(f)
        q = x[f]
        normals = np.ndarray((len(f), 3), dtype="<f4", buffer=data, offset=84, strides=(50, 4))
        require(np.allclose(unit(cross(x, f)), normals, atol=1e-6, rtol=0), "Normals " + key)
        if row["solid_source"] in {"unchanged", "translated"}:
            v, t = scene.read(scene.items(key)[0])
            require(np.max(abs(v[t]-q)) < .00085, "Frame or scale " + key)
        elif row["solid_source"] == "exterior":
            before = np.concatenate([triangle_keys(*scene.read(s)) for s in scene.items(key)])
            n = int(np.isin(before, triangle_keys(x, f)).sum())
            require(n == row["solid_detail"]["retained_triangles"], "Source triangles " + key)
        if check_all:
            geo = stats(x, f)
            require(geo["shells"] == row["geometry"]["shells"], "Shell mismatch " + key)
    links = [i for g in groups.values() for i in g]
    require(not keys and len(links) == len(set(links)) == len(refs)-1 and set(leaves) <= set(links),
            "Lost or repeated solid")
    print(len(leaves), "solids,", len(groups)-1, "assemblies,", total, "ordered triangles", flush=True)
    return total


def check_mesh(x, f, dimensions):
    report = stats(x, f)
    require(report["shells"] == 1 and report["genus"] == 0 and
            report["volume_mm3"] > 0 and report["degenerate_triangles"] == 0 and
            np.allclose(report["spans_mm"], dimensions, atol=.001, rtol=0), "Invalid print topology or scale")


def load_stl(path):
    pts = stl_points(path.read_bytes())
    return compact(pts.reshape(-1, 3), np.arange(pts.size // 3).reshape(-1, 3))


def verify_prints(root):
    doc = json.loads((root / "reports/prints.json").read_bytes())
    require(set(doc) == {"factory20", "square20", "study19", "study21"}, "Wheel sets")
    expected = {name+"-1to24.3mf" for name in doc}
    expected.update({"factory20-1to24.stl", "factory20-full-mm.stl", "factory20-full-mm.3mf"})
    require({p.name for p in (root / "print").iterdir() if p.suffix in (".stl", ".3mf")} == expected,
            "Unexpected print set")
    # Recompute the parked extents from the installed solids. These are
    # independent of the manufacturer's nominal measurement references.
    rows = json.loads((root / "reports/parts.json").read_bytes())["components"]
    boxes = [r["geometry"] for r in rows if r["individual_stl"]]
    lo = np.min([b["min_mm"] for b in boxes], axis=0)
    hi = np.max([b["max_mm"] for b in boxes], axis=0)
    envelope = root / "layers/base-envelope-mm.stl"
    x, f = load_stl(envelope)
    require(np.allclose(x.min(0)[:2], lo[:2], atol=.002, rtol=0) and
            np.allclose(x.max(0), hi, atol=.002, rtol=0) and x[:, 2].min() > 0, "Wrong body frame")
    check_mesh(x, f, np.ptp(x, axis=0))
    reports = json.loads((root / "reports/wheels.json").read_bytes())
    for profile in reports:
        name = profile["id"]
        record = doc[name]
        expected_min = lo.copy()
        expected_min[2] -= profile["front"]["nominal_radius_delta_mm"]
        require(record["scale_denominator"] == 24 and record["fit_verified"] is False and
                np.allclose(record["min_mm"], expected_min, atol=.002, rtol=0) and
                np.allclose(record["max_mm"], hi, atol=.002, rtol=0), "Unexpected wheel placement " + name)
        for scale in ([1, 24] if name == "factory20" else [24]):
            stem = root / "print" / (name + ("-full-mm" if scale == 1 else "-1to24"))
            principal, build = objects(stem.with_suffix(".3mf"))
            require(principal[0] == "mesh" and build[0] == "build" and
                    int(principal[1]["id"]) == build[2], "Unexpected 3MF print structure")
            x, f = principal[2]
            check_mesh(x, f, (hi - expected_min)/scale)
            require(len(f) == record["triangles"] and np.allclose(x.min(0), expected_min/scale, atol=.002, rtol=0)
                    and np.allclose(x.max(0), hi/scale, atol=.002, rtol=0), "Print registration")
            if name == "factory20":
                points = stl_points(stem.with_suffix(".stl").read_bytes())
                require(np.array_equal(x[f], points), "Display STL differs from 3MF")
                if scale == 1:
                    full = points.copy()
                else:
                    require(np.array_equal((full.astype("d")/24).astype("<f4"), points), "Print scale")
            print(stem.name, len(f), "closed triangles", np.ptp(x, axis=0), flush=True)
    for profile, mapping in json.loads((root / "reports/parts.json").read_bytes())["alternate_wheel_stl"].items():
        require(len(mapping) == 244, "Wheel inventory")
        for key, rec in mapping.items():
            path = root / rec["stl"]
            require(path.stem == key and zlib.crc32(path.read_bytes()) == rec["stl_crc32"], key)
        with ZipFile(root / "parts/wheels" / (profile+".3mf")) as z:
            require(z.testzip() is None, "Wheel package")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path, help="Parked GLB and map directory")
    parser.add_argument("output", type=Path, help="Directory containing generated parts, prints and reports")
    args = parser.parse_args()
    verify_assembly(args.output, args.project)
    verify_prints(args.output)
