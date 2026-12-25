"""Organize and key the C++ assembly inside an offline Blender scene.

Runs only when creating the studio file. Saved motion is plain object animation.
No scripts, expressions or external data run when a user opens the file.
"""

import hashlib
import json
from pathlib import Path
import re

import bpy
from mathutils import Matrix, Quaternion, Vector

GROUPS = (
    ("01  •  Doors, glass and mirrors", r"(?:front|rear)-door-|(?:front|rear)-opening-|rearview-mirror"),
    ("02  •  Hood and liftback", r"hood|front-latch|liftback|hatch-drive-"),
    ("03  •  Battery and charging", r"battery-|charge-"),
    (
        "04  •  Interior",
        r"cabin-|front-seat-|front-belt-|rear-seats|backrest-|centre-|rear-armrest|ski-hatch|cockpit|cargo$|sun-visor-|steering-column|overhead-fittings",
    ),
    ("05  •  Wheels and brakes", r"(?:front|rear)-(?:wheel-|brake-)|brake-unit"),
    (
        "06  •  Axles and powertrain",
        r"(?:front|rear)-(?:drive|suspension|subframe)|cooling-module|heater-case",
    ),
    ("07  •  Lighting and sensors", r"smartzone|headlamp-|rear-lamp-|lamp-carrier-"),
    (
        "08  •  Outer body",
        r"(?:front|rear)-(?:bumper|fender-|arch-|liner-|quarter-)|rocker-|panoramic-roof|nose-header|roof-|windscreen|wiper-system",
    ),
    ("09  •  Structure", r".*"),
)


# Positions are exact integer indices in reports/motion.json. Durations
# and the order of the demonstration are illustrative.
def sequence(channels):
    both = lambda base: [base + "-" + side for side in "lr"]
    doors = both("front-door") + both("rear-door")
    windows = both("front-window") + both("rear-window")
    pattern = [
        ("Four doors", doors, True),
        ("Hood and liftback", ["hood", "liftback"], True),
        ("Upper panels closed", ["hood", "liftback"], False),
        ("Doors closed", doors, False),
        ("Windows down", windows, True),
        ("Windows up", windows, False),
        ("Mirrors folded", both("mirror"), True),
        ("Mirrors out", both("mirror"), False),
        ("Charge flap open", ["charge-flap"], True),
        ("Charge flap closed", ["charge-flap"], False),
        ("Front seats back", both("front-seat"), True),
        ("Thigh supports out", both("thigh"), True),
        ("Thigh supports in", both("thigh"), False),
        ("Front seats home", both("front-seat"), False),
        ("Armrest forward", ["armrest-slide"], True),
        ("Armrest home", ["armrest-slide"], False),
        ("Console open", ["armrest"], True),
        ("Cup insert out", ["cup-insert"], True),
        ("Cup insert seated", ["cup-insert"], False),
        ("Console closed", ["armrest"], False),
        ("Ski passage open", ["passage"], True),
        ("Passage closed", ["passage"], False),
        ("Rear seats folded", both("backrest"), True),
        ("All home", both("backrest"), False),
    ]
    if "divider" in channels:
        index = next(i for i, row in enumerate(pattern) if row[0] == "Upper panels closed")
        pattern[index:index] = [
            ("Grocery divider up", ["divider"], True),
            ("Grocery divider closed", ["divider"], False),
        ]
    if "usb-inner" in channels:
        index = next(i for i, row in enumerate(pattern) if row[0] == "Armrest forward")
        pattern[index:index] = [
            ("Media cover up", ["usb-inner"], True),
            ("Power cover up", ["usb-outer"], True),
            ("USB covers down", ["usb-inner", "usb-outer"], False),
        ]
    if "visor-l" in channels:
        index = next(i for i,row in enumerate(pattern) if row[0]=="Armrest forward")
        pattern[index:index] = [
            ("Sun visors down", both("visor"), 50),
            ("Vanity mirrors open", both("vanity"), True),
            ("Vanity mirrors closed", both("vanity"), False),
            ("Sun visors to side", both("visor"), True),
            ("Sun visors home", both("visor"), False),
        ]
    total = 1
    events = [(1, "Installed", {})]
    span = {}
    for title, keys, opening in pattern:
        start = total + 12
        total = start
        goals = {}
        for k in keys:
            maximum = int(channels[k]["max"])
            track = span.setdefault(k, [])
            a = track[-1][1] if track else 0
            b = int(opening) if type(opening) is int else maximum if opening else 0
            total = max(total, start+abs(b-a))
            if a == b or not 0 <= b <= maximum:
                raise ValueError(k)
            # One key per exported pose eliminates spline overshoot at
            # integer frames and retains nonlinear hinge and stay motion.
            track.extend((start + i, a + i if b>a else a-i) for i in range(abs(b-a)+1))
            goals[k] = b
        events.append((total, title, goals))
    if set(span) != set(channels):
        raise ValueError("Unscheduled control")
    return span, events


def collection(owner, name):
    group = bpy.data.collections.new(name)
    owner.children.link(group)
    return group


def move(obj, target):
    if target not in obj.users_collection:
        target.objects.link(obj)
    for old in list(obj.users_collection):
        if old != target:
            old.objects.unlink(obj)


def animate(scene, model):
    root = Path(model).parent
    doc = json.loads((root / "reports/motion.json").read_bytes())
    items = json.loads((root / "reports/parts.json").read_bytes())["components"]
    source = {item["component_id"]: item for item in items}
    members = [o for o in scene.objects if o.type == "MESH"]
    empties = [o for o in scene.objects if o.type == "EMPTY"]
    if len(members) != len(source) or {o.get("component_id") for o in members} != set(source):
        raise ValueError("Unexpected component set")
    if any(o.matrix_world != Matrix.Identity(4) for o in members):
        raise ValueError("Expected unposed world triangles")
    channels = doc["channels"]
    span, events = sequence(channels)
    with model.open("rb") as f:
        scene["p2_source_sha256"] = hashlib.file_digest(f, "sha256").hexdigest()
    scene["p2_motion_sha256"] = hashlib.sha256((root / "reports/motion.json").read_bytes()).hexdigest()
    scene["fit_verified"] = False
    scene["p2_scope"] = (
        "MY24 Polestar 2 • reference only • origins and travel estimated • dimensions displayed in mm"
    )
    groups = {title: collection(scene.collection, title) for title, _ in GROUPS}
    rig = collection(scene.collection, "10  •  Motion tracks")
    # Lights and cameras keep separate visibility from the vehicle.
    collection(scene.collection, "11  •  Photographic studio")
    controls = {}
    for key, frames in doc["tracks"].items():
        axis = key.split("/")[0]
        if len(frames) != int(channels[axis]["max"]) + 1:
            raise ValueError("Short track " + key)
        ctrl = bpy.data.objects.new("P2 · " + key, None)
        rig.objects.link(ctrl)
        ctrl.empty_display_type = "PLAIN_AXES"
        ctrl.empty_display_size = 0.012
        ctrl.rotation_mode = "QUATERNION"
        ctrl["p2_track"] = key
        ctrl["control"] = channels[axis]["title"]
        ctrl["scope"] = channels[axis]["basis"]
        ctrl.hide_render = True
        ctrl.hide_select = True
        controls[key] = ctrl
    for key, ctrl in controls.items():
        axis = key.split("/")[0]
        parent = channels[axis]["parent"]
        if parent:
            ctrl.parent = controls[parent]
        previous = None
        for frame, index in span[axis]:
            pose = doc["tracks"][key][index]
            x, y, z, w = pose["q"]
            q = Quaternion((w, x, y, z))
            if previous and q.dot(previous) < 0:
                q.negate()
            previous = q
            ctrl.location = Vector(pose["mm"]) * 0.001
            ctrl.rotation_quaternion = q
            ctrl.keyframe_insert(data_path="location", frame=frame)
            ctrl.keyframe_insert(data_path="rotation_quaternion", frame=frame)
        action = ctrl.animation_data.action
        action.name = "P2 · " + key
        for layer in action.layers:
            for strip in layer.strips:
                for bag in strip.channelbags:
                    for curve in bag.fcurves:
                        for point in curve.keyframe_points:
                            point.interpolation = "LINEAR"
                        curve.update()
    assemblies = {}
    for obj in members:
        item = source[obj["component_id"]]
        key = item["assembly_id"]
        if key not in assemblies:
            category = next(title for title, pattern in GROUPS if re.match(pattern, key))
            group = collection(groups[category], item["assembly"])
            group["assembly_id"] = key
            assemblies[key] = group
        move(obj, assemblies[key])
        obj.parent = controls.get(item["motion_track"])
        if (obj.parent is None) != (not item["motion_track"]):
            raise ValueError("Missing motion track")
        obj.matrix_parent_inverse = Matrix.Identity(4)
        obj["component_id"] = item["component_id"]
        obj["assembly_id"] = key
        obj["motion_track"] = item["motion_track"]
        obj["stl"] = item.get("stl", "")
        obj["fit_verified"] = False
    bpy.data.batch_remove(empties)
    for group in list(bpy.data.collections):
        if not group.children and not group.objects and group.name != "11  •  Photographic studio":
            bpy.data.collections.remove(group)
    scene.frame_start = 1
    scene.frame_end = events[-1][0] + 12
    scene.render.fps = 30
    for frame, title, _ in events:
        scene.timeline_markers.new(title, frame=frame)
    scene.frame_set(1)
    scene.use_preview_range = False
    scene.render.use_motion_blur = False
    text = bpy.data.texts.new("Start here.txt")
    text.write(
        "POLESTAR 2    /    2024    /    LRDM    /    PILOT + PLUS + PERFORMANCE\n\n"
        "Reference reconstruction. Fit and exact pivots remain unverified.\n"
        "X points toward the rear, Y toward vehicle right, Z up. One Blender unit equals one metre.\n"
        "Return to frame 1 before extracting a part in vehicle coordinates. Display units are mm.\n\n"
        "The Outliner groups the individual meshes into assemblies. Inspect Custom Properties for\n"
        "component_id, assembly_id, evidence and each local STL path. Isolate a selection with\n"
        "Numpad / in a 3D viewport. Use the packaged mm STL or STEP files for interchange.\n\n"
        "Scrub to these frames to inspect the estimated motions. Timing is illustrative. Each\n"
        "integer frame uses the exported pose keys. Continuous clearance is unverified.\n\n"
        + "".join(f"{frame:4d}   {name}\n" for frame, name, _ in events)
    )
    text.use_fake_user = True
    print(
        f"Installed {len(members)} meshes in {len(assemblies)} assemblies, {len(controls)} motion tracks, {len(events)} markers",
        flush=True,
    )
    return bpy.data.collections["11  •  Photographic studio"]


def place_studio(scene, group):
    for obj in list(scene.objects):
        if obj.type in {"LIGHT", "CAMERA"} or obj.name == "Studio floor":
            move(obj, group)
