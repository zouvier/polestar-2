"""Round-trip the independent meshes, their placement and all wheel combinations.

Usage: python tools/parts-check.py output-directory [--only-glb]
These are digital checks for this exporter, not physical tolerance tests.
"""
import argparse
import csv
import json
from pathlib import Path
import struct
from time import monotonic
import zipfile
import zlib

from xml.etree import ElementTree as etree
import numpy as np
import pymeshlab as ml
import trimesh as tr

from p2_geometry import broad_pairs, common, glb, require, sha256, solid, weld


def check_edges(label, obj):
    """A watertight edge can still be folded back in the same plane.

    Pair opposite directed edge uses before checking their face normals.
    The two faces must remain on opposite sides of a flat common edge.
    """
    triangles = obj.faces.astype(np.int64, copy=False)
    start = triangles.ravel()
    end = np.roll(triangles, -1, axis=1).ravel()
    key = np.minimum(start,end)*len(obj.vertices)+np.maximum(start,end)
    order = np.argsort(key).reshape((-1,2))
    pairs = key[order]
    require(np.array_equal(pairs[:,0],pairs[:,1]) and np.all(np.diff(pairs[:,0])>0)
            and np.array_equal(start[order[:,0]],end[order[:,1]]),f"Edge pairing {label}")
    normals = obj.face_normals
    dot = np.einsum('ij,ij->i',normals[order[:,0]//3],normals[order[:,1]//3])
    bad = int(np.count_nonzero(dot < -1.+1.e-10))
    require(bad==0,f"{bad} reversed coplanar edge pairs on {label}")


def assess(label, vertices, faces):
    """Check manifoldness and the embedding independently after export."""
    obj = tr.Trimesh(vertices, faces, process=False)
    require(obj.is_volume and np.all(obj.area_faces > 0), f"Invalid boundary of {label}")
    check_edges(label, obj)
    tests = ml.MeshSet()
    tests.add_mesh(ml.Mesh(vertex_matrix=np.ascontiguousarray(vertices, dtype=np.float64),
                           face_matrix=np.ascontiguousarray(faces, dtype=np.int32)))
    tests.compute_selection_by_self_intersections_per_face()
    count = tests.current_mesh().selected_face_number()
    require(count == 0, f"Self-intersection on {count} faces of {label}")
    shape = solid(vertices, faces)
    require(shape.num_tri() == len(faces), f"Unexpected repairs in {label}")
    require(len(shape.decompose()) == 1, f"Loose pieces in {label}")
    return shape


def bounds(bodies):
    return np.array([obj.bounding_box() for obj in bodies.values()], dtype=float)


def check_pairs(scene, wheels=None):
    """Axis-aligned bounding boxes only discard disjoint pairs.

    When replacing wheels, repeat wheel-to-wheel and wheel-to-body checks.
    The unchanged body-to-body pairs have already been checked.
    """
    begin = monotonic()
    rest = list(scene.values())
    names = list(scene)
    a = bounds(scene)
    if wheels is None:
        sets = [(broad_pairs(a, a, same=True), rest, rest, names, names)]
        total = len(scene) * (len(scene)-1) // 2
    else:
        b = bounds(wheels)
        moving = list(wheels.values())
        ids = list(wheels)
        sets = [(broad_pairs(a, b), rest, moving, names, ids),
                (broad_pairs(b, b, same=True), moving, moving, ids, ids)]
        total = len(scene)*len(wheels) + len(wheels)*(len(wheels)-1)//2
    overlaps, n = [], 0
    for pairs, one, two, left, right in sets:
        n += len(pairs)
        for i, j in pairs:
            hit = common(one[i], two[j])
            if hit is not None:
                overlaps.append({"parts":[left[i], right[j]], **hit})
    print(f"{total} pairs, {n} solid booleans, {len(overlaps)} intersections, "
          f"{monotonic()-begin:.1f} s",flush=True)
    return dict(pairs=total, disjoint_boxes=total-n, booleans=n, overlaps=overlaps)


def glb_checks(root, stock, wheel_ids):
    start = monotonic()
    full = {}
    scene = {}
    checks = {"layers":{}, "static":{}}
    for item in glb(root/"vehicle.glb"):
        full[item.id] = item
        scene[item.id] = assess(item.id, item.vertices, item.faces)
    checks["vehicle"] = dict(objects=len(full), triangles=sum(len(m.faces) for m in full.values()),
                             sha256=sha256(root/"vehicle.glb"))
    print("Inspected full vehicle",checks["vehicle"],round(monotonic()-start,1),flush=True)
    bundles = {}
    ids = set()
    for layer in ["exterior", "cabin", *wheel_ids]:
        path = root/"layers"/f"{layer}.glb"
        parts = {m.id:m for m in glb(path)}
        if layer in wheel_ids:
            bundles[layer] = parts
        if layer in ("exterior", "cabin", stock):
            require(parts.keys().isdisjoint(ids), f"Duplicate layer parts in {layer}")
            for key, obj in parts.items():
                vehicle = full[key]
                require(obj.meta == vehicle.meta and obj.finish==vehicle.finish and np.array_equal(obj.vertices, vehicle.vertices)
                        and np.array_equal(obj.faces, vehicle.faces), f"Layer mismatch {key}")
            ids.update(parts)
        checks["layers"][layer] = dict(objects=len(parts), triangles=sum(len(m.faces) for m in parts.values()),
                                       sha256=sha256(path))
    require(ids == full.keys(), "Layer set does not reconstruct the vehicle")
    checks["static"][stock] = check_pairs(scene)
    fixed = {k:v for k,v in scene.items() if k not in bundles[stock]}
    for profile, parts in bundles.items():
        if profile != stock:
            require(parts.keys().isdisjoint(fixed), f"Conflicting wheel ids in {profile}")
            other = {k:assess(profile+"/"+k,v.vertices,v.faces) for k,v in parts.items()}
            checks["static"][profile] = check_pairs(fixed, other)
    return full, bundles, checks


def stl(path):
    data = path.read_bytes()
    qty, = struct.unpack_from("<I", data, 80)
    require(len(data)==84+50*qty, f"STL length {path}")
    block = np.dtype([("normal","<f4",(3,)), ("xyz","<f4",(3,3)), ("attr","<u2")])
    records = np.frombuffer(data, offset=84, dtype=block)
    require(not records["attr"].any() and np.allclose(np.linalg.norm(records["normal"],axis=1),1.,atol=1e-6),
            f"Invalid STL normal or attributes {path}")
    return records["xyz"]


def compare_tris(mesh, tri):
    # This writer preserves triangle winding, order and start corner.
    # Check every coordinate in physical mm after both float32 encodings.
    other = mesh.vertices[mesh.faces]
    require(tri.shape == other.shape, f"Triangle count changed {mesh.id}")
    worst = float(np.max(np.abs(tri-other)))
    require(worst <= .00055, f"Triangle coordinates differ by {worst} mm in {mesh.id}")
    return worst


def inspect_stl(root, full, catalog, profile=None):
    registered, peak = set(), 0.
    for key, m in full.items():
        record = catalog[key]
        path = root/record["stl"]
        require(path.stem == key and path not in registered, f"Wrong or duplicate STL {key}")
        registered.add(path)
        if "stl_crc32" in record:
            require(zlib.crc32(path.read_bytes())==record["stl_crc32"],f"Changed component STL {key}")
        points = stl(path)
        peak = max(peak,compare_tris(m,points))
        verts, faces = weld(points.reshape(-1,3), np.arange(points.size//3).reshape(-1,3))
        assess(key+".stl", verts, faces)
    directory=root/"parts"/"wheels"/profile if profile else root/"parts"/"stl"
    require(registered == set(directory.glob("**/*.stl")), "Missing or extra part files")
    print(len(registered),"STL files. Peak coordinate difference in mm",peak,flush=True)
    return dict(files=len(registered), max_glb_delta_mm=peak)


def inspect_3mf(path, meshes, catalog=None, root=None):
    # Inspect each object and clear it before reading the next. In this
    # exporter every vertex is already in the car frame. Reject transforms
    # and verify every mesh is reached exactly once from one build item.
    core = "{http://schemas.microsoft.com/3dmanufacturing/core/2015/02}"
    tags = tuple(core + t for t in ("model","basematerials","object","item"))
    seen, resources, groups, leaves, materials = set(), set(), {}, {}, []
    peak = 0.
    principal = None
    unit = None
    with zipfile.ZipFile(path) as package:
        require(set(package.namelist())=={"[Content_Types].xml","_rels/.rels","3D/3dmodel.model"},
                f"Unexpected package entries {path}")
        with package.open("3D/3dmodel.model") as stream:
            for _, elem in etree.iterparse(stream, events=("end",)):
                if elem.tag not in tags:
                    continue
                if elem.tag==core+"model":
                    unit = elem.get("unit")
                    continue
                if elem.tag==core+"item":
                    require(principal is None and "transform" not in elem.attrib,"Wrong build item")
                    principal = int(elem.get("objectid"))
                    continue
                idx = int(elem.get("id"))
                require(idx>0 and idx not in resources, "Duplicate resource")
                resources.add(idx)
                if elem.tag==core+"basematerials":
                    require(idx==1 and not materials, "Missing materials")
                    materials = [m.get("name") for m in elem]
                elif elem.find(core+"components") is not None:
                    links = elem.find(core+"components")
                    require(len(links) and len(elem)==1 and all(
                        node.tag==core+"component" and "transform" not in node.attrib for node in links),
                        "Bad 3MF subassembly")
                    groups[idx] = (elem.get("name"), [int(child.get("objectid")) for child in links])
                else:
                    key = elem.get("partnumber")
                    require(key in meshes and key not in seen, f"Bad part number in {path} {key}")
                    seen.add(key)
                    mesh = meshes[key]
                    require(elem.get("name")==mesh.meta["component"] and elem.get("pid")=="1",
                            f"3MF identity {key}")
                    index = int(elem.get("pindex"))
                    require(0<=index<len(materials), f"Material index {key}")
                    require(mesh.finish==materials[index], f"GLB and 3MF material mismatch {key}")
                    if catalog is not None and "finish" in catalog[key]:
                        require(catalog[key]["finish"]==materials[index], f"Material mismatch {key}")
                    leaves[idx] = mesh.meta["assembly"]
                    body = elem.find(core+"mesh")
                    require(len(elem)==1 and body is not None and len(body)==2,"Expected one mesh")
                    verts, tris = body
                    require(verts.tag == core+"vertices" and tris.tag==core+"triangles"
                            and len(tris)==len(mesh.faces), f"Topology changed on {key}")
                    def matrix(parent, cols, dtype):
                        return np.fromiter((p.get(c) for p in parent for c in cols),
                                           dtype=dtype, count=len(parent)*3).reshape((-1,3))
                    v = matrix(verts, ("x","y","z"), np.float64)
                    f = matrix(tris, ("v1","v2","v3"), np.int64)
                    require(np.isfinite(v).all() and f.min()>=0 and f.max()<len(v) and
                            len(np.unique(f))==len(v), f"3MF indexing error {key}")
                    tri = v[f]
                    peak = max(peak,compare_tris(mesh,tri))
                    if catalog is not None:
                        require(np.array_equal(tri,stl(root/catalog[key]["stl"])), f"STL / 3MF mismatch {key}")
                    else:
                        assess(key+".3mf",v,f)
                    if len(seen)%200==0:
                        print(f"3MF {len(seen)}/{len(meshes)}", flush=True)
                    del verts, tris, body
                elem.clear()
    require(unit=="millimeter" and principal in groups and seen==meshes.keys(), f"3MF coverage {path}")
    reached = {principal}
    for assembly in groups[principal][1]:
        require(assembly in groups and assembly not in reached, "Bad assembly reference")
        reached.add(assembly)
        group, refs = groups[assembly]
        for child in refs:
            require(child not in reached and leaves[child]==group,"Bad part / assembly association")
            reached.add(child)
    require(reached|{1}==resources, f"Unreachable 3MF items {path}")
    print(path, len(seen),"parts",len(groups)-1,"subassemblies",flush=True)
    return dict(parts=len(seen), subassemblies=len(groups)-1, finishes=len(materials),
                max_glb_delta_mm=peak, sha256=sha256(path))


def inspect_catalog(root, full):
    info = json.loads((root/"reports"/"parts.json").read_text())
    by_id = {p["component_id"]:p for p in info["components"]}
    require(info["units"]=="mm" and info["fit_verified"] is False and len(by_id)==len(info["components"])
            and by_id.keys()==full.keys(),"Catalogue mismatch")
    with (root/"parts"/"parts.csv").open(newline="") as csvfile:
        rows = list(csv.DictReader(csvfile))
    require(len(rows)==len(by_id) and {r["component_id"] for r in rows}==by_id.keys(),"CSV mismatch")
    for row in rows:
        key = row["component_id"]
        item = by_id[key]
        model = full[key]
        native = item.get("native_step",{})
        for field in ("component_id", "assembly_id", "assembly", "component", "class", "role", "evidence"):
            require(row[field]==item[field]==model.meta[field],f"{key} {field} metadata discrepancy")
        require(item["fit_verified"] is False and row["fit_verified"]=="false" and
                row["finish"]==item["finish"] and row["stl"]==item["stl"] and
                row["step_product"]==native.get("product","") and row["step_file"]==native.get("file","") and
                row["step_scope"]==native.get("scope","") and int(row["triangles"])==len(model.faces),
                f"Bad metadata {key}")
    return by_id


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    parser.add_argument("--out",type=Path)
    parser.add_argument("--only-glb",action="store_true",help="Check meshes, layers and interference only")
    args = parser.parse_args()
    root = args.root
    stock = json.loads((root/"reports"/"parts.json").read_text())["wheel"]
    ids = [item["id"] for item in json.loads((root/"reports"/"wheels.json").read_text())]
    full, bundles, result = glb_checks(root,stock,ids)
    result["stock"] = stock
    result["scope"] = "Static exported solids. No claim about physical fit, compliance or strength."
    if not args.only_glb:
        catalog = inspect_catalog(root,full)
        result["stl"] = inspect_stl(root,full,catalog)
        result["3mf"] = {stock:inspect_3mf(root/"parts"/"P2-assembled-mm.3mf",full,catalog,root)}
        alternate=json.loads((root/"reports"/"parts.json").read_text()).get("alternate_wheel_stl")
        if alternate is not None:
            require(alternate.keys()==set(bundles)-{stock},"Wrong alternate wheel catalogue")
            result["alternate_stl"]={}
        for key, parts in bundles.items():
            if key!=stock:
                files=alternate[key] if alternate is not None else None
                if files is not None:
                    require(files.keys()==parts.keys(),f"Wrong wheel components {key}")
                    result["alternate_stl"][key]=inspect_stl(root,parts,files,key)
                result["3mf"][key] = inspect_3mf(root/"parts"/"wheels"/f"{key}.3mf",parts,files,root)
    out = args.out or root/"reports"/"parts-check.json"
    out.write_text(json.dumps(result,indent=2)+"\n")
    require(all(not v["overlaps"] for v in result["static"].values()), f"Interference. Inspect {out}")


if __name__=="__main__":
    main()
