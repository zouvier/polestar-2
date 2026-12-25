"""Studio evidence from a C++ GLB or STL. Run inside Blender in background mode."""

import bpy
import math
import sys
from pathlib import Path
from mathutils import Vector
import argparse


def prepare_scene(scene):
    # Save a useful first view and keep renders relative to the delivered file.
    scene.render.filepath = "//renders/P2-front34.png"
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = None
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type != "VIEW_3D":
                continue
            space = area.spaces.active
            space.shading.type = "SOLID"
            space.shading.color_type = "MATERIAL"
            space.overlay.show_overlays = False
            space.region_3d.view_location = (2.303, 0, 0.73)
            space.region_3d.view_distance = 6
            space.region_3d.view_rotation = scene.camera.rotation_euler.to_quaternion()
            space.region_3d.view_perspective = "CAMERA"
            space.region_3d.view_camera_zoom = 8


cli = argparse.ArgumentParser()
cli.add_argument("model", type=Path)
cli.add_argument("directory", type=Path)
cli.add_argument("--width", type=int, default=1500)
cli.add_argument("--samples", type=int, default=16)
cli.add_argument("--views", default="front34,back34,side,nose,tail,above")
cli.add_argument("--studio", action="store_true")
cli.add_argument("--save", action="store_true")
cli.add_argument("--rig", action="store_true", help="Build an editable studio from a complete P2 bundle")
cli.add_argument("--threads", type=int, default=10)
args = cli.parse_args(sys.argv[sys.argv.index("--") + 1 :])
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
sc.unit_settings.system = "METRIC"
sc.unit_settings.length_unit = "MILLIMETERS"
group = None
if args.rig:
    sys.path.insert(0, str(Path(__file__).resolve().parent))
    import studio_mesh
    import studio

    studio_mesh.install(sc, args.model)
    group = studio.animate(sc, args.model)
elif args.model.suffix.lower() == ".glb":
    bpy.ops.import_scene.gltf(filepath=str(args.model.absolute()), merge_vertices=True)
else:
    bpy.ops.wm.stl_import(filepath=str(args.model.absolute()), global_scale=0.001)
    for obj in sc.objects:
        if obj.type != "MESH":
            continue
        m = bpy.data.materials.new("Print resin")
        m.diffuse_color = (0.44, 0.49, 0.53, 1)
        obj.data.materials.append(m)
        for p in obj.data.polygons:
            p.use_smooth = True
        try:
            obj.data.set_sharp_from_angle(angle=math.radians(33))
        except Exception:
            pass

for mat in bpy.data.materials:
    if mat.node_tree:
        p = mat.node_tree.nodes.get("Principled BSDF")
        if not p:
            continue
        if mat.name.startswith(("Magnesium", "Snow", "Jupiter", "Thunder", "Midnight", "Space")):
            p.inputs["Coat Weight"].default_value = 0.39
            p.inputs["Coat Roughness"].default_value = 0.167
        if mat.name.startswith(("Diamond cut", "Forged graphite", "Swedish gold")):
            p.inputs["Coat Weight"].default_value = 0.32
        if mat.name.startswith(("Smoked lens", "Headlamp lens")):
            p.inputs["Coat Weight"].default_value = 0.52
            p.inputs["Coat Roughness"].default_value = 0.1

        if mat.name.startswith(("Tinted glass", "Panoramic")):
            p.inputs["Coat Weight"].default_value = 0.16
            p.inputs["Specular IOR Level"].default_value = 0.14
            p.inputs["Coat Roughness"].default_value = 0.145
            p.inputs["Roughness"].default_value = 0.19

sc.render.engine = "CYCLES"
sc.cycles.samples = args.samples
sc.cycles.use_denoising = True
sc.cycles.max_bounces = 6
sc.cycles.diffuse_bounces = 2
sc.cycles.glossy_bounces = 4
sc.render.resolution_percentage = 100
sc.render.image_settings.file_format = "PNG"
sc.render.threads_mode = "FIXED"
sc.render.threads = args.threads
sc.view_settings.view_transform = "AgX"
sc.view_settings.look = "AgX - Medium High Contrast"
sc.view_settings.exposure = -0.91
world = bpy.data.worlds.new("Photometric studio")
sc.world = world
if bpy.app.version < (5, 0, 0):
    world.use_nodes = True
bg = world.node_tree.nodes.get("Background")
bg.inputs["Color"].default_value = (0.49, 0.54, 0.62, 1)
bg.inputs["Strength"].default_value = 1.0
target = Vector((2.303, 0, 0.73))
if args.studio:
    bpy.ops.mesh.primitive_plane_add(size=1000, location=(2, 0, -0.001))
    ground = bpy.context.object
    ground.name = "Studio floor"
    mat = bpy.data.materials.new("Ground")
    if bpy.app.version < (5, 0, 0):
        mat.use_nodes = True
    p = mat.node_tree.nodes.get("Principled BSDF")
    p.inputs["Base Color"].default_value = (0.38, 0.411, 0.438, 1)
    p.inputs["Roughness"].default_value = 0.4
    ground.data.materials.append(mat)
else:
    sc.render.film_transparent = True


def softbox(name, xyz, size, energy, tint, aim=target):
    lamp = bpy.data.lights.new(name, "AREA")
    lamp.energy = energy
    lamp.color = tint
    lamp.shape = "RECTANGLE"
    lamp.size = size[0]
    lamp.size_y = size[1]
    o = bpy.data.objects.new(name, lamp)
    sc.collection.objects.link(o)
    o.location = xyz
    o.rotation_euler = (Vector(aim) - o.location).to_track_quat("-Z", "Y").to_euler()
    return o


softbox("Long key", (-4.7, -1.4, 5.4), (6, 3), 530, (1, 0.96, 0.91), (1.7, 0, 0.7))
softbox("Roof strip", (3.2, 0.6, 5.8), (6, 1.35), 360, (1, 0.99, 1))
softbox("Far rim", (4.6, 3.9, 3.3), (5, 0.7), 760, (0.87, 0.92, 1))
softbox("Near strip", (2, -4.4, 3.2), (7, 0.55), 165, (0.85, 0.92, 1))
softbox("Tail", (7.4, -0.5, 3.2), (3, 3.5), 350, (1, 0.97, 0.9))
softbox("Front", (-3.2, 2.95, 2.3), (2.2, 2.9), 345, (1, 0.98, 0.95), (1.3, 0, 0.7))
# Small interior bounces help show the Nappa stitching, the phone stop and
# the dark dash at their installed positions. They are off in the saved scene.
fills = []
if group:
    fills = [
        softbox("Headliner bounce", (2.22, 0.22, 1.32), (0.46, 0.48), 10, (1, 0.99, 0.96), (1.66, 0, 0.64)),
        softbox("Driver bounce", (2.1, -0.38, 1.275), (0.32, 0.48), 7, (0.87, 0.91, 1), (1.66, -0.22, 0.75)),
        softbox("Rear fill", (2.76, 0.10, 1.31), (0.47, 0.55), 9, (1, 0.96, 0.90), (2.07, -0.25, 0.72)),
        softbox(
            "Console bounce", (1.873, -0.038, 0.926), (0.13, 0.162), 1.3, (0.92, 0.96, 1), (1.758, 0, 0.741)
        ),
        softbox("Load bay fill", (3.55, 0.16, 1.074), (0.40, 0.5), 2, (0.94, 0.95, 1), (3.71, 0, 0.64)),
    ]
    for item in fills:
        item.hide_viewport = True
        item.hide_render = True
bpy.ops.object.camera_add(location=(0, 0, 0))
cam = bpy.context.object
sc.camera = cam
cam.data.clip_end = 1000
cam.data.clip_start = 0.002
if group:
    studio.place_studio(sc, group)
views = {
    "front34": ((-6.6, -8.14, 2.57), 5.59, (2.16, 0, 0.779), 0.587),
    "back34": ((5.8, -7.9, 2.75), 5.70, (2.49, 0, 0.769), 0.588),
    "low": ((-8.42, -6.87, 2.05), 5.32, (2.04, 0, 0.77), 0.589),
    "open": ((-6.6, -8.14, 3.22), 6.54, (2.23, 0, 1.004), 0.627),
    "openRear": ((5.8, -7.9, 3.5), 6.38, (2.32, 0, 0.99), 0.62),
    "side": ((0, -10, 0), 5.07, (2.303, 0, 0.73), 0.418),
    "right": ((0, 10, 0), 5.07, (2.303, 0, 0.73), 0.418),
    "nose": ((-10, 0, 0), 2.34, (2.303, 0, 0.74), 0.76),
    "tail": ((10, 0, 0), 2.34, (2.303, 0, 0.74), 0.76),
    "above": ((0, 0, 10), 5.05, (2.303, 0, 0.73), 0.495),
    "wheel": ((0, -8, 0), 1.11, (0.86, 0, 0.425), 0.822),
    "arch": ((-1.8, -7.9, 0.8), 1.40, (0.86, -0.77, 0.45), 0.76),
    "cabin": ((-0.18, -1.175, 0.285), 1.33, (2.007, -0.187, 0.867), 0.78),
    "upholstery": ((-0.395, -0.185, 0.062), 0.557, (2.261, -0.377, 0.961), 1.11),
    "headrest": ((-0.368, -0.191, 0.033), 0.34, (2.336, -0.379, 1.133), 0.793),
    "nappa": ((-0.437, -0.93, 0.207), 1.18, (2.133, -0.182, 0.858), 0.775),
    "tray": ((0.401, -0.055, 0.467), 0.49, (1.88, 0, 0.785), 0.782),
    "mat": ((0.17, -0.035, 0.315), 0.265, (1.76, -0.002, 0.735), 0.828),
    "usb": ((0.182, -0.074, 0.20), 0.224, (1.793, 0.025, 0.758), 0.819),
    "cargo": ((1.55, -0.365, 0.51), 1.98, (3.885, 0, 0.829), 0.692),
    "battery": ((-2.51, -4.6, 4.88), 3.6, (2.29, 0, 0.234), 0.695),
    "modules": ((-2.51, -4.6, 4.88), 3.6, (2.29, 0, 0.234), 0.695),
    "disconnect": ((0.87, -0.156, 1.76), 0.914, (2.89, 0, 0.45), 0.56),
    "pocket": ((0.283, 0.211, 0.41), 0.315, (2.509, 0.38, 0.267), 0.766),
    "inlet": ((1.15, -1.85, 0.79), 0.559, (3.707, -0.95, 0.875), 0.77),
    "dash": ((0.715, -0.165, 0.39), 1.62, (1.65, -0.082, 0.91), 0.625),
    "aerial": ((-4.8, -5.9, 6.6), 5.65, (2.22, 0, 0.7), 0.73),
}
poses = {
    "open": "Hood and liftback",
    "openRear": "Hood and liftback",
    "cabin": "Four doors",
    "nappa": "Four doors",
    "upholstery": "Four doors",
    "headrest": "Four doors",
    "usb": "Power cover up",
    "cargo": "Hood and liftback",
    "inlet": "Charge flap open",
}
inside = ("cabin", "dash", "tray", "mat", "usb", "nappa", "cargo", "upholstery", "headrest")
pack_views = ("battery", "modules", "disconnect", "pocket")
pack_base = ("battery-battery-tray", "battery-perimeter-seal", "battery-aft-return")
base_parts = (
    "forward-side-extrusion",
    "forward-outer-lip",
    "shoulder-extrusion",
    "footwell-side-channel",
    "aft-side-extrusion",
    "leading-return",
)
parts = [o for o in sc.objects if "component_id" in o]


def pack_base_piece(key):
    return key in pack_base or any(key.startswith("battery-" + name + "-") for name in base_parts)


def battery_view(state, obj):
    kind = obj["class"]
    key = obj["component_id"]
    if kind != "Battery" and not kind.startswith("Battery "):
        return False
    if state == "modules":
        return kind in {"Battery modules", "Battery thermal"} or pack_base_piece(key)
    if state == "disconnect":
        return (
            kind == "Battery disconnect" and not key.startswith("battery-disconnect-pocket-")
        ) or key.startswith(("battery-aft-saddle-", "battery-aft-upper-seam-"))
    if state == "pocket":
        return key.startswith("battery-disconnect-pocket-") or key in {
            "battery-footwell-cover-r",
            "battery-pocket-collar-r",
            "battery-pocket-strip-r",
            "battery-pocket-top-relief-r",
        }
    return True


args.directory.mkdir(parents=True, exist_ok=True)
for name in args.views.split(","):
    vec, width, aim, ratio = views[name]
    if name in poses or name in pack_views:
        if not args.rig:
            raise ValueError("Articulated and pack views require a rig")
    sc.frame_set(sc.timeline_markers[poses[name]].frame if name in poses else 1)
    for item in fills:
        item.hide_render = name not in (("tray", "mat", "usb") if item.name == "Console bounce" else inside)
    sc.view_settings.exposure = -0.57 if name in inside else -0.91
    for obj in parts:
        obj.hide_render = name in pack_views and not battery_view(name, obj)
    if name in pack_views:
        print(name, "visible solids", sum(not o.hide_render for o in parts), flush=True)
    sc.render.resolution_x = args.width
    sc.render.resolution_y = int(ratio * args.width)
    cam.location = Vector(aim) + Vector(vec)
    cam.rotation_euler = (-Vector(vec)).to_track_quat("-Z", "Y").to_euler()
    if name == "above":
        cam.rotation_euler = (0, 0, 0)
    if name in (
        "front34",
        "back34",
        "arch",
        "aerial",
        "low",
        "open",
        "openRear",
        "inlet",
        *inside,
        *pack_views,
    ):
        cam.data.type = "PERSP"
        cam.data.lens = cam.data.sensor_width * Vector(vec).length / width
    else:
        cam.data.type = "ORTHO"
        cam.data.ortho_scale = width
    sc.render.filepath = str((args.directory / (name + ".png")).absolute())
    bpy.ops.render.render(write_still=True)
    if args.save and name == "front34":
        prepare_scene(sc)
        bpy.ops.wm.save_as_mainfile(
            filepath=str((args.directory / "P2-reference.blend").absolute()), compress=True
        )
