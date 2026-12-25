"""Read the saved Blender geometry and motion against the installed C++ bundle.

Usage after opening P2-reference.blend in background mode
    --python tools/blender-check.py -- BUNDLE [REPORT.json]
"""

import hashlib
import json
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Matrix, Quaternion, Vector
import numpy as np


def require(test, message):
    if not test:
        raise ValueError(message)


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def readback(mesh, raw, tree, offset):
    """Match every indexed corner in export order. Rebuild edge incidence from saved loops."""
    key = mesh["component_id"]
    m = mesh.data
    p = tree["meshes"][index[key]["mesh"]]["primitives"][0]

    def accessor(id, dtype, columns):
        a = tree["accessors"][id]
        buf = tree["bufferViews"][a["bufferView"]]
        require(a["count"] * columns * np.dtype(dtype).itemsize == buf["byteLength"], key)
        return np.frombuffer(raw, dtype=dtype, offset=offset + buf["byteOffset"], count=a["count"] * columns)

    tag = records[key]["geometry"]
    nv, nf, ne = len(m.vertices), len(m.polygons), len(m.edges)
    require((nv, nf) == (tag["vertices"], tag["triangles"]), key + " unexpected vertex or face count")
    require(nv + nf - ne == 2 - 2 * tag["genus"] and len(m.loops) == nf * 3, key + " topology")
    positions = np.empty(nv * 3, dtype=np.float32)
    m.vertices.foreach_get("co", positions)
    source = accessor(p["attributes"]["POSITION"], "<f4", 3).reshape(-1, 3)
    tris = accessor(p["indices"], "<u4", 1)
    placed = positions.reshape(-1, 3)
    ids = np.empty(len(m.loops), dtype=np.int32)
    m.loops.foreach_get("vertex_index", ids)
    vehicle = placed[ids]
    vehicle[:, 1], vehicle[:, 2] = vehicle[:, 2].copy(), -vehicle[:, 1].copy()
    require(np.array_equal(source[tris], vehicle), key + " triangle mismatch")
    if "TEXCOORD_0" in p["attributes"]:
        expected = accessor(p["attributes"]["TEXCOORD_0"], "<f4", 2).reshape(-1, 2)[tris]
        expected[:, 1] = 1.0 - expected[:, 1]
        uv = m.uv_layers.get("Zinc")
        require(uv is not None, key + " missing seat repeat")
        values = np.empty(2 * len(ids), dtype=np.float32)
        uv.uv.foreach_get("vector", values)
        require(np.array_equal(expected, values.reshape(-1, 2)), key + " corner UV mismatch")
        mat = tree["materials"][p["material"]]
        tex = mat["pbrMetallicRoughness"].get("baseColorTexture")
        nodes = mesh.active_material.node_tree.nodes
        images = [n for n in nodes if n.type == "TEX_IMAGE"]
        require(len(images) == int(tex is not None), key + " image assignment")
        if tex:
            image = images[0].image
            source_image = tree["images"][tree["textures"][tex["index"]]["source"]]
            slot = source_image["name"]
            require(
                image and image.packed_file and image.colorspace_settings.name == "sRGB", key + " unpacked"
            )
            require(
                image.packed_file.data == (root / "layers" / "trim" / (slot + ".png")).read_bytes(),
                key + " wrong repeat",
            )
            require(
                images[0].outputs["Color"].is_linked and images[0].inputs["Vector"].is_linked,
                key + " dangling UV",
            )
            require(
                next(n for n in nodes if n.type == "BSDF_PRINCIPLED").inputs["Normal"].is_linked,
                key + " relief",
            )
            mapped[slot] = mapped.get(slot, 0) + 1
    if "COLOR_0" in p["attributes"]:
        raw_color = accessor(p["attributes"]["COLOR_0"], "u1", 4).reshape(-1, 4)
        layer = m.color_attributes.get("Tone")
        require(layer is not None and layer.domain == "CORNER", key + " corner colors")
        values = np.empty(4 * len(ids), dtype=np.float32)
        layer.data.foreach_get("color", values)
        require(
            np.array_equal(np.rint(values.reshape(-1, 4) * 255).astype(np.uint8), raw_color[tris]),
            key + " color mismatch",
        )
    ei = np.empty_like(ids)
    m.loops.foreach_get("edge_index", ei)
    sign = (ids.reshape(-1, 3) < ids.reshape(-1, 3)[:, [1, 2, 0]]).ravel()
    for edges in (ei[sign], ei[~sign]):
        counts = np.bincount(edges, minlength=ne)
        require(len(counts) == ne and np.all(counts == 1), key + " missing or repeated oriented edge")
    return nv, ne, nf


def expected_pose(row):
    x, y, z, w = row["q"]
    q = Quaternion((w, x, y, z))
    return Matrix.LocRotScale(Vector(row["mm"]) * 0.001, q, None)


def curves_for(obj):
    action = obj.animation_data.action
    return {
        (c.data_path, c.array_index): c
        for layer in action.layers
        for strip in layer.strips
        for bag in strip.channelbags
        for c in bag.fcurves
    }


def error(actual, expected):
    v = np.array(actual) - np.array(expected)
    # Also bound point displacement for an object with a 5.25 m radius.
    return 1000.0 * (np.linalg.norm(v[:3, 3]) + 5.25 * np.linalg.norm(v[:3, :3]))


def read_motion(scene, tracks, objects, doc):
    channels = doc["channels"]
    require(set(tracks) == set(doc["tracks"]), "Track identities changed")
    lids = {"usb-inner", "usb-outer"} & set(channels)
    if lids:
        require(len(lids) == 2, "Incomplete pair of USB covers")
        events = [
            scene.timeline_markers[n].frame for n in ("Media cover up", "Power cover up", "USB covers down")
        ]
        require(events[0] < events[1] < events[2], "USB cover order")
    shades = "visor-l" in channels
    if shades:
        titles = ["Sun visors down", "Vanity mirrors open", "Vanity mirrors closed",
                  "Sun visors to side", "Sun visors home"]
        roof_frames = [scene.timeline_markers[n].frame for n in titles]
        require(roof_frames == sorted(set(roof_frames)), "Visor order")
    divider = "divider" in channels
    if divider:
        require(all(k in tracks for k in ["divider", "divider/base", "divider/upper"]), "Divider tracks")
        names = ["Hood and liftback", "Grocery divider up", "Grocery divider closed", "Upper panels closed"]
        frames = [scene.timeline_markers[n].frame for n in names]
        require(frames == sorted(set(frames)), "Grocery divider event order")
    require(
        len(scene.timeline_markers) == (28 if lids else 25) + 2 * int(divider) + 5 * int(shades) and scene.frame_current == 1,
        "Initial scene or timeline",
    )
    local_max = 0.0
    world_max = 0.0
    sampled = {}
    stored = 0

    def get_parent(k):
        return channels[k.split("/")[0]]["parent"]

    for k, ctrl in tracks.items():
        axis = k.split("/")[0]
        parent = get_parent(k)
        require(ctrl.parent == tracks.get(parent), k + " hierarchy")
        curves = curves_for(ctrl)
        require(len(curves) == 7, k + " FCurves")
        times = [int(p.co[0]) for p in curves["location", 0].keyframe_points]
        count = len(doc["tracks"][k])
        shade = axis in {"visor-l", "visor-r"}
        first = count + int(shade)
        require(
            len(times) == first + count
            and all([int(p.co[0]) for p in c.keyframe_points] == times for c in curves.values()),
            k + " times",
        )
        require(
            all(p.interpolation == "LINEAR" for c in curves.values() for p in c.keyframe_points),
            k + " overshoot",
        )
        require(
            all(times[i + 1] == times[i] + 1 for i in range(len(times) - 1)
                if i != first - 1 and not (shade and i == 50)),
            k + " missing pose",
        )
        if shade:
            require(times[50] == roof_frames[0] and times[51] > roof_frames[2]
                    and times[first-1] == roof_frames[3] and times[-1] == roof_frames[4], k+" visor dwell")
        require(times[:first] == sampled.setdefault(axis, times[:first]), k + " isolated subtrack")
        for i, frame in enumerate(times):
            ref = i - int(shade and i>50) if i < first else len(times) - 1 - i
            pos = Vector(tuple(curves["location", j].evaluate(frame) for j in range(3)))
            quat = Quaternion(tuple(curves["rotation_quaternion", j].evaluate(frame) for j in range(4)))
            expected = expected_pose(doc["tracks"][k][ref])
            local_max = max(local_max, error(Matrix.LocRotScale(pos, quat, None), expected))
        stored += len(times)
    hits = {key: set() for key in channels}
    for marker in scene.timeline_markers:
        scene.frame_set(marker.frame)
        # Infer the installed/full state independently from each controller.
        # Check endpoints for all linked members, including stay subtracks.
        poses = {}

        def world(k):
            if not k:
                return Matrix.Identity(4)
            if k in poses:
                return poses[k]
            axis = k.split("/")[0]
            seq = sampled[axis]
            frames = [int(p.co[0]) for p in curves_for(tracks[axis])["location", 0].keyframe_points]
            paused = axis in {"visor-l","visor-r"} and roof_frames[0] <= marker.frame <= roof_frames[2]
            require(paused or marker.frame <= seq[0] or marker.frame >= seq[-1], k + " marker during movement")
            idx = 50 if paused else int(channels[axis]["max"]) if seq[-1] <= marker.frame <= frames[len(seq)] else 0
            hits[axis].add(idx)
            poses[k] = world(get_parent(k)) @ expected_pose(doc["tracks"][k][idx])
            return poses[k]

        for k, ctrl in tracks.items():
            world_max = max(world_max, error(ctrl.matrix_world, world(k)))
        for obj in objects:
            k = obj["motion_track"]
            # Equality checks every mesh, including the fixed meshes.
            if obj.matrix_world != world(k):
                world_max = max(world_max, error(obj.matrix_world, world(k)))
    require(
        all(values == ({0,50,100} if k.startswith("visor-") else {0, int(channels[k]["max"])}) for k, values in hits.items()), "Missing opening marker"
    )
    require(max(local_max, world_max) < 0.01, (local_max, world_max))
    scene.frame_set(1)
    return {
        "markers": {m.name: m.frame for m in scene.timeline_markers},
        "channels": len(channels),
        "tracks": len(tracks),
        "poses_read": stored,
        "world_matrices_read": len(scene.timeline_markers) * len(objects),
        "bound_at_markers_mm": float(world_max),
        "bound_at_local_keys_mm": float(local_max),
        "scope": "Local key positions and world pose matrices. Conservative 5250 mm radius. No physical calibration.",
    }


args = sys.argv[sys.argv.index("--") + 1 :]
root = Path(args[0])
out = Path(args[1]) if len(args) > 1 else root / "reports/blender-check.json"
scene = bpy.context.scene
glb = root / "vehicle.glb"
motion = root / "reports/motion.json"
records = {
    row["component_id"]: row for row in json.loads((root / "reports/parts.json").read_bytes())["components"]
}
objects = [o for o in scene.objects if o.type == "MESH" and o.name != "Studio floor"]
lights = [o for o in scene.objects if o.type == "LIGHT" and o.data.type == "AREA"]
tracks = {o["p2_track"]: o for o in scene.objects if "p2_track" in o}
require(
    len(objects) == len(records) and set(records) == {o["component_id"] for o in objects},
    "Component mismatch",
)
require(
    scene["p2_source_sha256"] == digest(glb) and scene["p2_motion_sha256"] == digest(motion), "Stale bundle"
)
require(
    scene.unit_settings.system == "METRIC"
    and scene.unit_settings.length_unit == "MILLIMETERS"
    and scene.unit_settings.scale_length == 1,
    "Units",
)
require(
    scene.camera
    and sum(not o.hide_render for o in lights) == 6
    and all(o.hide_render == o.hide_viewport for o in lights)
    and scene.render.filepath.startswith("//")
    and not bpy.utils.blend_paths(absolute=False, packed=False),
    "Studio assets",
)
require(
    not scene["fit_verified"] and not any(t.use_module for t in bpy.data.texts), "Scope or registered script"
)
raw = glb.read_bytes()
offset = struct.unpack_from("<I", raw, 12)[0] + 28
tree = json.loads(raw[20 : offset - 8])
index = {row["extras"]["component_id"]: row for row in tree["nodes"] if "mesh" in row}
require(set(index) == set(records), "GLB inventory")
mapped = {}
totals = np.zeros(3, dtype=np.int64)
extent = []
for i, o in enumerate(objects):
    key = o["component_id"]
    part = records[key]
    require(
        o["assembly_id"] == part["assembly_id"]
        and o["motion_track"] == part["motion_track"]
        and o.parent == tracks.get(part["motion_track"]),
        key + " object identity",
    )
    require(
        len(o.users_collection) == 1 and o.users_collection[0]["assembly_id"] == part["assembly_id"],
        key + " collection",
    )
    require(
        o.matrix_world == Matrix.Identity(4) and not o.modifiers and o.data.users == 1,
        key + " static transform",
    )
    totals += readback(o, raw, tree, offset)
    extent.extend(o.bound_box)
    if (i + 1) % 1000 == 0:
        print(i + 1, "verified component solids", flush=True)
del raw
size = np.ptp(np.array(extent), axis=0) * 1000.0
require(np.max(np.abs(size - [4606, 1985, 1473])) < 0.001, size)
results = {
    "fit_verified": False,
    "version": bpy.app.version_string,
    "scope": "Reference assembly and stored motion. Car coordinates X rearward, Y right, Z up.",
    "source_sha256": scene["p2_source_sha256"],
    "motion_sha256": scene["p2_motion_sha256"],
    "scene_sha256": digest(Path(bpy.data.filepath)),
    "meshes": len(objects),
    "assemblies": len({o["assembly_id"] for o in objects}),
    "vertices": int(totals[0]),
    "edges": int(totals[1]),
    "triangles": int(totals[2]),
    "dimensions_mm": size.tolist(),
    "camera": scene.camera.name,
    "lights": len(lights),
    "textured_meshes": mapped,
    "units": scene.unit_settings.length_unit,
    "motion": read_motion(scene, tracks, objects, json.loads(motion.read_bytes())),
}
out.write_text(json.dumps(results, indent=2, allow_nan=False) + "\n")
print("Blender readback passed", totals, "max pose bound mm", results["motion"]["bound_at_markers_mm"])
