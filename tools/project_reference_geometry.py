"""Shared, read-only geometry contract for the parked reference studies."""
from hashlib import sha256 as digest
import json
from pathlib import Path
import re
from zlib import crc32

import numpy as np
from scipy.spatial.transform import Rotation
import trimesh as tr

from p2_geometry import require, sha256, solid, weld
from project_solid_mesh import Scene, mm, stl_points


TRACK = "front-door-l"
PANEL = "panels-" + TRACK
ANGLE = 67 * 7 / 16
SEATS = {"front-seat-l": 55, "front-seat-r": 55}
EXAMPLES = ("door-sweep", "door-clear")
FILES = ("phone", "uk-towbar", "roof-carrier-study.json", *EXAMPLES,
         *(name + ".stl" for name in EXAMPLES))
DOOR_CHECK = "reports/tests/door-sweep.json"
REPORT = "reports/project-references.json"


def read(path):
    return json.loads(Path(path).read_bytes())


def shape_mesh(path):
    xyz = stl_points(path.read_bytes()).reshape(-1, 3)
    return weld(xyz, np.arange(len(xyz)).reshape(-1, 3))


def catalogue(rows, scene, tracks):
    by_id = {row["component_id"]: row for row in rows}
    require(len(rows) == len(by_id) == 5634 and by_id.keys() == scene.parts.keys(), "Catalogue IDs")
    owners = {}
    binding = []
    for key, row in by_id.items():
        part = scene.parts[key]
        node = scene.g["nodes"][part["node"]]["extras"]
        owner, = part["owners"]
        track = row["motion_track"]
        require(row["assembly_id"] == part["assembly_id"] == by_id[owner]["assembly_id"] and
                row["class"] == node["class"] and row["component"] == node["component"] and
                track == node["motion_track"] == by_id[owner]["motion_track"] and
                (not track or track in tracks) and row["fit_verified"] is False and
                row["solid_source"] == scene.source(key), "Wrong registration " + key)
        require(row["individual_stl"] is node["individual_stl"] is (owner == key), "Ownership " + key)
        shift = row.get("solid_detail", {}).get("translation_mm")
        if row["solid_source"] == "translated":
            require(shift == mm(part["translation"]).tolist(), "Different installed offset " + key)
        if owner == key:
            expect = f"parts/stl/{row['assembly_id']}/{key}.stl"
            require("shared_owner" not in row and row["stl"] == expect and
                    re.fullmatch(r"parts/stl/[a-z0-9_-]+/[a-z0-9_-]+\.stl", expect), "File " + key)
            owners[key] = row
        else:
            require(row["shared_owner"] == node["shared_owner"] == owner and
                    not row.keys() & {"geometry", "stl", "stl_crc32"}, "Alias " + key)
        binding.append([key, row["assembly_id"], row["class"], row["component"], track, owner,
                        row["solid_source"], shift, row.get("stl"), row.get("stl_crc32"), row.get("geometry")])
    require(len(owners) == 5396, "Incomplete owner set")
    ordered = "".join(f"{key}={row['stl_crc32']}\n" for key, row in owners.items())
    return owners, dict(catalogue_links=len(rows), installed_solid_count=len(owners),
                        shared_references=len(rows) - len(owners), catalogue_crc32=crc32(ordered.encode()),
                        owner_rows_sha256=digest(json.dumps(binding, sort_keys=True,
                                                            allow_nan=False).encode()).hexdigest())


class Model:
    def __init__(self, shape, solids, native):
        self.solids = solids
        self.scene = Scene(shape)
        self.parked = read(shape / "project-map.json")["parked"]
        self.motion = read(native / "reports/motion.json")
        self.playback = read(native / "reports/playback.json")
        doc = read(solids / "reports/parts.json")
        self.rows = doc["components"]
        self.owners, self.identity = catalogue(self.rows, self.scene, self.motion["tracks"])
        require(doc["units"] == "mm" and doc["wheel"] == "factory20" and doc["fit_verified"] is False
                and doc["component_count"] == len(self.rows)
                and doc["installed_solid_count"] == len(self.owners), "Wrong installed catalogue")
        require(set(self.parked) == set(self.motion["channels"]) and
                {k: v for k, v in self.parked.items() if v} == SEATS, "Wrong parked pose")
        self.identity.update(vehicle_sha256=sha256(shape / "vehicle.glb"),
                             project_map_sha256=sha256(shape / "project-map.json"),
                             motion_sha256=sha256(native / "reports/motion.json"),
                             playback_sha256=sha256(native / "reports/playback.json"))
        for key in ("vehicle_sha256", "project_map_sha256"):
            require(doc[key] == self.identity[key], "Solids and display differ " + key)
        joints = self.motion["checks"]["joints"]
        self.pivot = np.array(joints[TRACK + "-low"]["point_mm"])
        axis = joints[TRACK + "-high"]["point_mm"] - self.pivot
        self.axis = axis / np.linalg.norm(axis)
        require(self.motion["channels"][TRACK]["max"] == 67 and self.playback["steps_per_unit"] == 10,
                "Unexpected door range or resolution")
        poses = np.array(self.playback["tracks"][TRACK])
        q = Rotation.from_rotvec(-np.radians(np.arange(671) / 10)[:, None] * self.axis)
        require(poses.shape == (671, 7) and
                np.max(abs(q.as_quat() - poses[:, :4])) < 1e-10 and
                np.max(abs(self.pivot - q.apply(self.pivot) - poses[:, 4:])) < 1e-8 and
                np.array_equal(poses[::10], [r["q"] + r["mm"] for r in self.motion["tracks"][TRACK]]),
                "Playback no longer follows the door axis")
        self.panel_file = solids / self.owners[PANEL]["stl"]
        self.vertices, self.faces = shape_mesh(self.panel_file)
        self.panel = solid(self.vertices, self.faces)

    def swing(self, points, angle):
        q = Rotation.from_rotvec(-self.axis * np.radians(angle))
        return self.pivot + q.apply(points - self.pivot)

    def site(self):
        # Several skins share this ID. Select the first material interval
        # from outside and check it against the visible GLB before posing.
        start = [2310., -1100., 785.]
        hits = sorted(p.position[1] for p in self.panel.ray_cast(start, [2310., -650., 785.]))
        faces = []
        for surface in self.scene.items(PANEL):
            mesh = tr.Trimesh(*self.scene.read(surface), process=False)
            points, _, _ = mesh.ray.intersects_location([start], [[0, 1, 0]])
            faces.extend(points[:, 1])
        require(len(hits) >= 2 and len(hits) % 2 == 0 and .6 < hits[1] - hits[0] < 1.2
                and faces and abs(min(faces) - hits[0]) < .001, "Door witness misses visible face")
        centre = [start[0], (hits[0] + hits[1]) / 2, start[2]]
        return self.swing(centre, ANGLE), dict(ray_start_mm=start, solid_crossings_y_mm=hits,
                                              visible_crossings_y_mm=sorted(faces),
                                              outer_interval_centre_mm=centre)
