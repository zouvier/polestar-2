"""Read the parked project GLB, cut true plane intersections and measure travel.

All computations use source millimetres. An alias is a selection record, never
an additional primitive. Keep the distinct primitives of a single owner.
"""
from collections import defaultdict
from dataclasses import dataclass
from io import BytesIO
import json
import re
import struct
import subprocess

import numpy as np
from PIL import Image
from scipy.spatial import ConvexHull
from scipy.spatial.transform import Rotation
import shapely

from p2_geometry import require, sha256


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def save(path, value):
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("x", encoding="utf-8") as stream:
        json.dump(value, stream, indent=2, ensure_ascii=False, allow_nan=False)
        stream.write("\n")


@dataclass
class Surface:
    entry: dict
    meta: dict
    layer: str
    vertices: np.ndarray
    faces: np.ndarray
    colour: np.ndarray | None
    field: np.ndarray | None = None

    @property
    def id(self):
        return self.entry["id"]

    @property
    def track(self):
        return self.meta["motion_track"]

    @property
    def bounds(self):
        return np.array([self.vertices.min(axis=0), self.vertices.max(axis=0)])


def millimetres(xyz):
    return np.ascontiguousarray(np.asarray(xyz)[..., [0, 2, 1]] * [1000., -1000., 1000.])


def check_owners(parts, meta, module):
    shared = [k for k, p in parts.items() if p["geometry"] == "shared"]
    script = """import fs from 'node:fs';
        const {sharedOwner} = await import(process.argv[1]);
        const ids = JSON.parse(fs.readFileSync(0, 'utf8'));
        process.stdout.write(JSON.stringify(ids.map(sharedOwner)));"""
    result = subprocess.run(["node", "--input-type=module", "-e", script, module.resolve().as_uri()],
                            input=json.dumps(shared), text=True, capture_output=True, check=True)
    owners = dict(zip(shared, json.loads(result.stdout), strict=True))
    for key, part in parts.items():
        owner = owners.get(key, key)
        target = parts[owner]
        require(part["owners"] == [owner] and meta[key]["project_owner"] == owner and
                target["geometry"] != "shared" and part["surfaces"] == target["surfaces"] and
                part["assembly_id"] == target["assembly_id"] == meta[key]["assembly_id"] and
                meta[key]["motion_track"] == meta[owner]["motion_track"], "Binding mismatch " + key)
    return owners


class Car:
    """Fail closed on unsupported glTF layouts, transforms or stale bindings."""

    def __init__(self, project, owner_module):
        file = project / "vehicle.glb"
        mapping = project / "project-map.json"
        self.map = m = read(mapping)
        self.hashes = {"vehicle_sha256": sha256(file), "project_map_sha256": sha256(mapping),
                       "descriptor_sha256": m["descriptor_sha256"]}
        data = np.memmap(file, mode="r", dtype="u1")
        magic, version, length, n, tag = struct.unpack_from("<4sIII4s", data)
        require((magic, version, length, tag) == (b"glTF", 2, len(data), b"JSON"), "Bad GLB")
        tree = json.loads(data[20:20+n].tobytes())
        size, tag = struct.unpack_from("<I4s", data, 20+n)
        start = 28+n
        require(tag == b"BIN\0" and start + size == length and tree["buffers"] == [{"byteLength": size}],
                "Bad binary buffer")
        extra = tree["extras"]
        require(m["version"] == 1 and m["units"] == "m" and m["axes"] == "glTF" and
                m["file"] == file.name and extra["axes"] == "source(X,Y,Z) to glTF(X,Z,-Y)" and
                extra["units"] == "metre" and extra["fit_verified"] is False and
                extra["project_exterior_sha256"] == m["descriptor_sha256"] and
                extra["wheel"] == m["wheel"] == "factory20" and extra["parked"] == m["parked"] and
                all(x == (55 if k.startswith("front-seat-") else 0) for k, x in m["parked"].items()),
                "Wrong project or pose")
        self.notice = extra["model_use"]
        nodes = tree["nodes"]
        roots = tree["scenes"][tree["scene"]]["nodes"]
        leaves = [i for root in roots for i in nodes[root]["children"]]
        self.parts = parts = m["parts"]
        require(sorted(roots + leaves) == list(range(len(nodes))) and
                sorted(p["node"] for p in parts.values()) == sorted(leaves) and
                all(not ({"matrix", "rotation", "scale", "skin"} & node.keys()) for node in nodes) and
                all("translation" not in nodes[i] and "mesh" not in nodes[i] for i in roots) and
                all("children" not in nodes[i] for i in leaves), "Unsupported scene graph")
        self.meta = {k: nodes[p["node"]]["extras"] for k, p in parts.items()}
        self.shared = check_owners(parts, self.meta, owner_module)
        entries = m["surfaces"]
        seen = []
        for key, p in parts.items():
            node = nodes[p["node"]]
            require(self.meta[key]["component_id"] == key and self.meta[key]["fit_verified"] is False and
                    node.get("translation", [0, 0, 0]) == p["translation"], "Part mismatch " + key)
            if key in self.shared:
                require(not p["retained"] and "mesh" not in node, key)
                continue
            mesh = node["mesh"]
            require(len(p["surfaces"]) == len(tree["meshes"][mesh]["primitives"]) > 0, key)
            for j, idx in enumerate(p["surfaces"]):
                e = entries[idx]
                require((e["id"], e["node"], e["mesh"], e["primitive"], e["translation"]) ==
                        (key, p["node"], mesh, j, p["translation"]), "Misregistered surface " + key)
                seen.append(idx)
        require(sorted(seen) == list(range(len(entries))), "Duplicate or missing surface")

        def array(i, shape, components):
            a = tree["accessors"][i]
            view = tree["bufferViews"][a["bufferView"]]
            width = {"VEC2": 2, "VEC3": 3, "SCALAR": 1, "VEC4": 4}[shape]
            dtype = np.dtype({5121: "u1", 5123: "<u2", 5125: "<u4", 5126: "<f4"}[a["componentType"]])
            pos = view.get("byteOffset", 0)
            count = a["count"] * width
            require(a["componentType"] in components and a["type"] == shape and
                    not a.get("byteOffset") and "sparse" not in a and "byteStride" not in view and
                    view["buffer"] == 0 and view["byteLength"] == count * dtype.itemsize and
                    0 <= pos < pos + view["byteLength"] <= size, "Invalid accessor")
            return np.frombuffer(data, dtype=dtype, count=count, offset=start + pos)

        self.surfaces = []
        self.by_id = defaultdict(list)
        for e in entries:
            prim = tree["meshes"][e["mesh"]]["primitives"][e["primitive"]]
            attrs = prim["attributes"]
            require(prim.get("mode", 4) == 4 and prim["extras"]["source"] == e["source"] and
                    prim["material"] == e["materialIndex"] and "targets" not in prim, e["id"])
            local = array(attrs["POSITION"], "VEC3", {5126}).reshape(-1, 3)
            xyz = millimetres(local + e["translation"])
            faces = array(prim["indices"], "SCALAR", {5123, 5125}).astype("uint32").reshape(-1, 3)
            colour = None
            if "COLOR_0" in attrs:
                attribute = attrs["COLOR_0"]
                if tree["accessors"][attribute]["type"] == "VEC3":
                    rgb = array(attribute, "VEC3", {5126}).reshape(-1, 3)
                    colour = np.full((len(rgb), 4), 255, dtype="u1")
                    colour[:, :3] = np.clip(rgb * 255, 0, 255).round()
                else:
                    colour = array(attribute, "VEC4", {5121}).reshape(-1, 4)
            require(len(faces) == e["triangles"] > 0 and faces.max() < len(xyz) and
                    np.isfinite(xyz).all() and (colour is None or len(colour) == len(xyz)), e["id"])
            used = np.zeros(len(xyz), dtype=bool)
            used[faces] = True
            if not used.all():
                xyz = xyz[used]
                faces = (np.cumsum(used, dtype="uint32") - 1)[faces]
                if colour is not None:
                    colour = colour[used]
            field = None
            if e.get("skin") == "paint":
                normals = array(attrs["NORMAL"], "VEC3", {5126}).reshape(-1, 3)
                # glTF Y is the vertical component of the shading normal.
                field = normals[:, 1:2]
            elif e["id"] == "rear-bumper-plate-insert":
                texture = tree["materials"][prim["material"]]["pbrMetallicRoughness"]["baseColorTexture"]
                image = tree["images"][tree["textures"][texture["index"]]["source"]]
                view = tree["bufferViews"][image["bufferView"]]
                i = start + view.get("byteOffset", 0)
                with Image.open(BytesIO(data[i:i+view["byteLength"]].tobytes())) as img:
                    self.plate = np.array(img.convert("L"))
                field = array(attrs["TEXCOORD_0"], "VEC2", {5126}).reshape(-1, 2)
            if field is not None:
                require(len(field) == len(used) and np.isfinite(field).all(), "Invalid material field")
                field = np.ascontiguousarray(field[used])
            s = Surface(e, self.meta[e["id"]], parts[e["id"]]["layer"], xyz, faces, colour, field)
            self.surfaces.append(s)
            self.by_id[s.id].append(s)
        self.bounds = np.array([s.bounds for s in self.surfaces])
        self.triangles = sum(len(s.faces) for s in self.surfaces)
        require(len(parts) == 5634 and len(self.shared) == 238 and len(entries) == 5534 and
                self.triangles == 18656144 and len({p["assembly_id"] for p in parts.values()}) == 129,
                "Wrong project assembly")


def intersect(xyz, faces, axis, level):
    """Half-open plane convention. Canonical low-to-high edge interpolation
    gives the same endpoint for neighbours, independent of winding.
    """
    low = xyz[:, axis] < level
    flags = low[faces]
    selected = faces[flags.any(axis=1) & ~flags.all(axis=1)]
    if not len(selected):
        return np.empty((0, 2, 2))
    a = selected.ravel()
    b = selected[:, [1, 2, 0]].ravel()
    cut = low[a] != low[b]
    a, b = a[cut], b[cut]
    lo, hi = xyz[np.where(low[a], a, b)], xyz[np.where(low[a], b, a)]
    t = (level - lo[:, axis]) / (hi[:, axis] - lo[:, axis])
    pts = lo + (hi - lo) * t[:, None]
    pts[t == 1] = hi[t == 1]
    lines = np.delete(pts, axis, axis=1).reshape(-1, 2, 2).round(8)
    return lines[np.any(lines[:, 0] != lines[:, 1], axis=1)]


def chains(segments):
    """Join only identical endpoints at DXF precision. Do not cap open skins."""
    if not len(segments):
        return []
    a, b = segments[:, 0], segments[:, 1]
    flip = (a[:, 0] > b[:, 0]) | ((a[:, 0] == b[:, 0]) & (a[:, 1] > b[:, 1]))
    segments[flip] = segments[flip, ::-1]
    unique = np.unique(segments.reshape(-1, 4), axis=0).reshape(-1, 2, 2)
    merged = shapely.line_merge(shapely.multilinestrings(unique))
    return [np.asarray(line.coords) for line in shapely.get_parts(merged)]


def dxf(path, title, layers):
    """Deterministic AC1015 LWPOLYLINEs. Closed paths repeat their first point on input."""
    require(layers and "0" not in layers, "Empty section")
    lines = ["999", title, "0", "SECTION", "2", "HEADER", "9", "$ACADVER", "1", "AC1015",
             "9", "$INSUNITS", "70", "4", "0", "ENDSEC", "0", "SECTION", "2", "TABLES",
             "0", "TABLE", "2", "LAYER", "5", "2", "330", "0", "100", "AcDbSymbolTable",
             "70", str(len(layers)+1)]
    for i, layer in enumerate(["0", *layers]):
        require(re.fullmatch("[a-zA-Z0-9_-]+", layer), layer)
        lines.extend(["0", "LAYER", "100", "AcDbSymbolTableRecord", "100", "AcDbLayerTableRecord",
                      "2", layer, "70", "0", "62", str((i-1) % 7 + 1), "6", "CONTINUOUS"])
    lines.extend(["0", "ENDTAB", "0", "ENDSEC", "0", "SECTION", "2", "ENTITIES"])
    counts = {"layers": len(layers), "closed": 0, "open": 0, "segments": 0}
    for layer, paths in layers.items():
        require(len(paths), layer)
        for points in paths:
            points = np.round(points, 8)
            closed = np.array_equal(points[0], points[-1])
            require(len(points) >= (4 if closed else 2) and np.isfinite(points).all() and
                    np.all(np.any(points[1:] != points[:-1], axis=1)), "Degenerate path " + layer)
            counts["closed" if closed else "open"] += 1
            counts["segments"] += len(points) - 1
            if closed:
                points = points[:-1]
            lines.extend(["0", "LWPOLYLINE", "100", "AcDbEntity", "8", layer, "100",
                          "AcDbPolyline", "90", str(len(points)), "70", str(int(closed))])
            lines.extend(f"10\n{x:.8f}\n20\n{y:.8f}" for x, y in points)
    path.parent.mkdir(parents=True, exist_ok=True)
    with path.open("x", encoding="ascii") as stream:
        stream.write("\n".join(lines) + "\n0\nENDSEC\n0\nEOF\n")
    return counts


STATIONS = ((250, 500, 860, 875, 1160, 1600, 1810, 2000, 2450, 2800, 2860,
             3200, 3595, 4100, 4400), (0, 425, 700), (300, 500, 725, 740, 930, 1150, 1350))


def section_sets(car, output):
    report = {}
    for axis, stations in enumerate(STATIONS):
        letter = "XYZ"[axis]
        for level in stations:
            groups = {"assembly": defaultdict(list)}
            if level not in (875, 1810, 2860, 725):
                groups["envelope"] = defaultdict(list)
            mask = (car.bounds[:, 0, axis] <= level) & (car.bounds[:, 1, axis] >= level)
            for idx in np.flatnonzero(mask):
                s = car.surfaces[idx]
                cut = intersect(s.vertices, s.faces, axis, level)
                if not len(cut):
                    continue
                groups["assembly"][s.id].append(cut)
                if "envelope" in groups and s.entry["source"] in ("project", "screen"):
                    groups["envelope"][s.id].append(cut)
            for group, layers in groups.items():
                name = f"{group}/{letter}{level}.dxf"
                title = "P2 component sections in mm" if group == "assembly" else "P2 project skin sections in mm"
                report[name] = dxf(output / "sections" / name,
                                   f"{title} at {letter.lower()}={level:.8f}. Open edges retained. Fit unverified.",
                                   {k: chains(np.concatenate(v)) for k, v in sorted(layers.items())})
    for side, level in [("front", 860.021), ("rear", 3595.021)]:
        name = f"wheels/factory20-{side}-r.dxf"
        layers = {}
        for s in car.surfaces:
            if s.meta["class"] == side.title() + " wheels" and s.id.endswith("-r"):
                paths = chains(intersect(s.vertices, s.faces, 0, level))
                if paths:
                    layers[s.id] = paths
        report[name] = dxf(output / "sections" / name,
                           f"P2 component sections in mm at x={level:.8f}. Fit unverified.", dict(sorted(layers.items())))
    return report


def linkage(s):
    # viewer/interior-fit.js applies linkage offsets after motion, not before.
    group = s.meta["class"]
    return group in ("Hatch linkage", "Bonnet hardware", "Charging", "Flap carrier") or (
        group in ("Door hardware", "Pillar hardware") and re.search("-hinge-|-check-|-latch-", s.id))


def poses(motion, playback, track, control):
    """Same parent, release and fractional samples as viewer/geometry.js."""
    channel = track.split("/")[0]
    if motion["channels"][channel]["parent"] == control:
        track = control   # child is at zero, its rest matrix is identity
    else:
        require(control == channel, track)
    rows = np.asarray(playback["tracks"][track], dtype=float)
    fine = motion["checks"]
    for source in ("release", "release_followers", "gate_passage", "hood_passage"):
        for i, row in enumerate(fine[source].get(track, [])[::10]):
            rows[i] = [*row["q"], *row["mm"]]
    rows[::10] = [[*r["q"], *r["mm"]] for r in motion["tracks"][track]]
    return Rotation.from_quat(rows[:, :4]).as_matrix(), rows[:, 4:]


def hull(points):
    # Round only the exported projections, never the measured points.
    points = points.round(8)
    out = points[ConvexHull(points).vertices]
    return np.roll(out, -np.lexsort((out[:, 1], out[:, 0]))[0], axis=0)


def opening(root, car, motion, playback, key):
    plan = "door" in key
    groups = defaultdict(list)
    ids = []
    for name, meta in car.meta.items():
        track = meta["motion_track"]
        if not track:
            continue
        ch = track.split("/")[0]
        if (motion["channels"][ch]["parent"] or ch) != key:
            continue
        ids.append(name)
        for s in car.by_id.get(name, ()):
            offset = tuple(millimetres(s.entry["translation"])) if linkage(s) else (0., 0., 0.)
            groups[track, offset].append(s.vertices)
    count = int(motion["channels"][key]["max"] * 10) + 1
    dest = {"file": key+".dxf", "components": ids, "plane": "XY" if plan else "XZ",
            "limit_deg": (count-1)/10, "tracks": sorted({k for k, _ in groups}), "samples": [], "guides": []}
    supports = []
    # Only parts with exactly the same rigid transform share a support hull.
    for (track, offset), arrays in sorted(groups.items()):
        xyz = np.concatenate(arrays)
        xyz = xyz[ConvexHull(xyz).vertices]
        rot, shift = poses(motion, playback, track, key)
        supports.append((track, xyz, rot, shift, np.asarray(offset)))
    original = np.concatenate([q[1] for q in supports])
    labels = [q[0] for q in supports for _ in q[1]]
    peaks, layers, outlines = {}, {}, []
    axes = [0, 1 if plan else 2]
    for i in range(count):
        angle = i / 10
        points = np.concatenate([(v-o) @ r[i].T + t[i] + o for _, v, r, t, o in supports])
        lo, hi = points.min(axis=0), points.max(axis=0)
        dest["samples"].append([angle, *lo, *hi])
        for title, axis, sign in [("highest", 2, 1), ("rearward", 0, 1), ("foremost", 0, -1),
                                  ("outboard", 1, -1 if key.endswith("-l") else 1)]:
            if title == "outboard" and not plan:
                continue
            idx = points[:, axis].argmax() if sign > 0 else points[:, axis].argmin()
            val = sign * points[idx, axis]
            if title not in peaks or val > peaks[title]:
                peaks[title] = val
                dest[title] = dict(mm=-val if title == "foremost" else val, degrees=angle,
                                   point_mm=points[idx].tolist(), source_mm=original[idx].tolist(), track=labels[idx])
        ring = hull(points[:, axes])
        outlines.append(ring)
        if i % 100 == 0 or i == count-1:
            layer = "CLOSED" if not i else "OPEN" if i == count-1 else f"ANGLE_{i//10}"
            dest["guides"].append(dict(degrees=angle, layer=layer, outline=ring.tolist()))
            layers[layer] = [np.vstack([ring, ring[0]])]
    ring = hull(np.concatenate(outlines))
    dest["envelope"] = ring.tolist()
    layers["SAMPLED_HULL"] = [np.vstack([ring, ring[0]])]
    dxf(root / dest["file"], f"{key} | mm | {dest['plane']} | sampled convex projections. Fit unverified.", layers)
    return dest


def openings(model, car, output, report):
    root = output / "references/openings"
    motion = read(model / "reports/motion.json")
    playback = read(model / "reports/playback.json")
    require(playback["steps_per_unit"] == 10 and motion["fit_verified"] is False, "Invalid motion")
    table = dict(units="mm", sample_interval_deg=.1, fit_verified=False,
                 frame="X rearward from nominal nose, Y vehicle right from centre, Z up from nominal ground",
                 projection="Convex projections of the moving surfaces with windows up and mirrors extended. "
                            "Voids filled. SAMPLED_HULL combines all samples. Estimated hinges and travel. "
                            "No between-sample bound or clearance guarantee.",
                 columns=["degrees", "min_x", "min_y", "min_z", "max_x", "max_y", "max_z"],
                 nominal=dict(length=4606., width=1859., mirror_span=1985., height=1473.),
                 model_bounds_mm=report["exterior_including_wheels"],
                 model_body_mm=report["without_mirrors_or_wheels"], openings={})
    for k in ("front-door-l", "front-door-r", "hood", "liftback", "rear-door-l", "rear-door-r"):
        table["openings"][k] = opening(root, car, motion, playback, k)
    save(root / "index.json", table)
