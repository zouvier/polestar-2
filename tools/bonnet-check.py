"""Check the reconstructed bilateral hood locks in the installed GLB.
The fork is drawn released throughout. No holding force or physical fit is inferred.
"""

import argparse
import json
from pathlib import Path

import numpy as np
from scipy.spatial.transform import Rotation
from p2_geometry import common, glb, require, sha256
from p2_sweep import follow, radial, scan, stack

U = np.array([np.sqrt(1.0 - 0.16**2), 0.0, 0.16])
Y = np.array([0.0, 1.0, 0.0])
W = np.cross(U, Y)


def pose(angle):
    # Re-solve the four-bar from its joint coordinates, independently of
    # the browser and of any stored transform.
    a, b, c, d = np.array(
        [[1130.0, 0.0, 874.0], [1232.0, 0.0, 878.0], [1275.25, 0.0, 928.0], [1326.0, 0.0, 941.0]]
    )
    m = Rotation.from_euler("y", angle, degrees=True).as_matrix()
    direction = b - a - m @ (d - c)
    span = np.linalg.norm(direction)
    tangent = direction / span
    x = (np.dot(c - a, c - a) - np.dot(d - b, d - b) + span**2) / (2.0 * span)
    h = np.sqrt(np.dot(c - a, c - a) - x * x)
    offset = a + tangent * x + h * np.cross(tangent, Y) - m @ c
    return np.column_stack((m, offset))


def trace(keys, play):
    tracks = keys["tracks"]
    check = keys["checks"]
    short = check["hood_passage"]
    require(
        set(short) == {k for k in tracks if k.split("/")[0] == "hood"} and len(short) == 7, "Missing follower"
    )
    for k, rows in short.items():
        indexed = follow(tracks, play["tracks"], k)
        require(len(rows) == 351 and len(indexed) == 581, "Hood travel changed")
        p = np.array([key["q"] + key["mm"] for key in rows])
        require(np.max(np.abs(np.linalg.norm(p[:, :4], axis=1) - 1.0)) < 1e-11, k)
        exact = np.tile(np.eye(4), (len(p), 1, 1))
        exact[:, :3, :3] = Rotation.from_quat(p[:, :4]).as_matrix()
        exact[:, :3, 3] = p[:, 4:]
        require(np.max(np.abs(exact[::10] - indexed[:36])) < 1e-8, k + " disagrees with fine playback")
        if k == "hood":
            matrices = np.concatenate([exact, indexed[36:]])
    angles = np.r_[np.arange(351) * 0.01, np.arange(36, 581) * 0.1]
    err = float(np.max(np.abs(np.array([pose(t) for t in angles]) - matrices[:, :3])))
    require(err < 1e-8, "Hood pose residual")
    return matrices, angles, err


def inspect(root):
    glbfile = root / "vehicle.glb"
    control = root / "reports" / "motion.json"
    playback = root / "reports" / "playback.json"
    motion = json.loads(control.read_text())
    movie = json.loads(playback.read_text())
    require(
        not movie["fit_verified"] and movie["steps_per_unit"] == 10 and not motion["fit_verified"],
        "Motion metadata",
    )
    poses, angles, err = trace(motion, movie)
    marks = motion["checks"]["hood_locks"]
    require(marks["released"] and np.linalg.norm(W - marks["normal"]) < 1e-10, "Wrong deck normal")
    rows = {
        p.meta["component"]: p
        for p in glb(glbfile)
        if (
            p.meta["class"] == "Front compartment"
            and p.meta["component"].startswith(("Hood latch surround ", "Latch "))
        )
        or (p.meta["class"] == "Hood fittings" and p.meta["component"].startswith("Hood striker"))
    }
    require(len(rows) == 52, "Missing lock components")
    data = dict(
        scope=__doc__,
        fit_verified=False,
        glb_sha256=sha256(glbfile),
        motion_sha256=sha256(control),
        playback_sha256=sha256(playback),
        matrix_max_error=err,
        angles_deg=angles.round(2).tolist(),
        fields=["first", "last", "anchor", "gap_capped_mm", "max_displacement_mm", "target"],
        sides={},
    )
    for side, sign in (("L", -1.0), ("R", 1.0)):

        def pt(u, v, w):
            return np.array([366.75, sign * 425.0, 787.8]) + U * u + sign * Y * v + W * w

        items = {name[:-2]: m for name, m in rows.items() if name.endswith(" " + side)}
        fixed = {k: m for k, m in items.items() if not m.track}
        moving = {k: m for k, m in items.items() if m.track}
        require(len(moving) == 11 and len(fixed) == 15, "Lock split")
        require(
            all(m.track == "hood" and k.startswith("Hood striker") for k, m in moving.items()),
            "Striker assignment",
        )
        require(
            all(m.meta["assembly_id"] == "hood-lock-" + side.lower() for m in fixed.values()),
            "Lock assignment",
        )
        body = {k: m.solid() for k, m in items.items()}
        wire = body["Hood striker"]
        centre = pt(0.0, 0.0, -33.6)
        require(
            np.linalg.norm(centre - marks["left_mm" if sign < 0.0 else "right_mm"]) < 1e-8, "Wire reference"
        )
        # Check the actual lower bar around the point used by the UI.
        rays = []
        for a in np.linspace(0.012, 2 * np.pi + 0.012, 64, endpoint=False):
            ray = Y * np.cos(a) + W * np.sin(a)
            hits = wire.ray_cast(centre, centre + ray * 6.0)
            require(len(hits) == 1, "Missing or double wire surface")
            rays.append(np.linalg.norm(centre - hits[0].position))
        require(max(np.abs(np.array(rays) - 3.43)) < 0.012, (min(rays), max(rays)))
        sections = {}
        for tag, v, z, plate in (("outer", 22.0, -38.3, "Latch pawl"), ("inner", -22.0, -43.7, "Latch jaw")):
            shaft = body[f"Latch {tag} spindle"]
            for x, host in ((-11.0, "Latch case"), (0.0, plate), (11.0, "Latch case")):
                sections[f"{tag} {x:g}"] = radial(shaft, body[host], pt(x, v, z), Y, W, 3.75, 3.37)
        for tag, x, v in (("outer", -2.0, 49.0), ("aft", 24.0, -36.0), ("forward", -31.0, -43.0)):
            screw = body["Latch " + tag + " screw"]
            sections[tag + " carrier"] = radial(
                screw, body["Latch carrier"], pt(x, v, -8.0), U, Y, 3.42, 3.05
            )
            if tag != "forward":
                sections[tag + " ear"] = radial(screw, body["Latch case"], pt(x, v, -1.18), U, Y, 3.81, 3.05)
        # The forward ear is a slot across the car. Check both widths.
        edge = []
        mid = pt(-31.0, -43.0, -1.18)
        for axis in (U, -U, Y, -Y):
            edge.append(
                min(
                    np.linalg.norm(mid - hit.position)
                    for hit in body["Latch case"].ray_cast(mid, mid + axis * 8.0)
                )
            )
        require(max(abs(np.array(edge) - [3.81, 3.81, 5.06, 5.06])) < 0.02, edge)
        nominal = {
            host: wire.min_gap(body[host], 12.0) for host in ("Latch case", "Latch jaw", "Latch pocket")
        }
        require(np.max(np.abs(np.array(list(nominal.values())) - [3.87, 2.29, 3.69])) < 0.1, nominal)
        pos = poses[:, :3, :3] @ centre + poses[:, :3, 3]
        rise = (pos - centre) @ W
        require(np.all(np.diff(rise[:351]) > 0) and abs(rise[100] - 17.384) < 0.002, "Loop reference travel")
        misses = []
        for shaft, host, offset in (
            ("Hood striker", "Latch jaw", sign * Y * 4.0),
            ("Latch inner spindle", "Latch jaw", W * 0.9),
            ("Latch aft screw", "Latch carrier", U * 0.8),
            ("Hood striker", "Latch case", sign * Y * 6.0),
            ("Hood striker", "Latch jaw", None),
        ):
            trial = body[shaft].translate(offset) if offset is not None else wire.transform(pose(-0.25))
            result = common(trial, body[host])
            require(result and result["volume_mm3"] > 0.1, ("Control passed through", side, shaft, host))
            misses.append(
                dict(
                    shaft=shaft,
                    host=host,
                    shift_mm=offset.tolist() if offset is not None else None,
                    angle_deg=-0.25 if offset is None else 0.0,
                    intersection_mm3=result["volume_mm3"],
                )
            )
        study = scan(stack(moving.values()), poses, {k: body[k] for k in fixed}, "hood " + side)
        data["sides"][side] = dict(
            wire_radii_mm=[min(rays), max(rays)],
            sections=sections,
            slot_radii_mm=edge,
            wire_gap_mm=nominal,
            rise_mm=rise[:351].tolist(),
            motion=study,
            controls=misses,
        )
    return data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    out = args.out or args.root / "reports" / "bonnet-check.json"
    data = inspect(args.root)
    out.write_text(json.dumps(data, indent=2, allow_nan=False) + "\n")
    print("Hood locks, indexed paths, bore sections and shifted controls passed")
