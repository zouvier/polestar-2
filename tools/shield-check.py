"""Inspect the removable air guide, its screw receivers and the rear bumper return."""

import argparse
import json
from pathlib import Path

import numpy as np
from p2_geometry import glb, require, sha256


def crossings(solid, at, direction, low=-12.0, high=27.0):
    return np.array(
        [
            low + (high - low) * h.distance
            for h in solid.ray_cast(at + low * direction, at + high * direction)
        ]
    )


def front(parts):
    z = np.array([0.0, 0.0, 1.0])
    lip, guard = (
        parts[k] for k in ("cladding-lower-front-lip", "underbody-front-splash-shield")
    )
    require(lip.genus() == 18, "Expected eight through-bores and ten returns")
    rows = []
    for x, y, seat, back in [
        (63, 131, 201.56, 203.8),
        (85, 388, 201.72, 203.8),
        (184, 607, 197.28, 199.03),
        (337, 762, 190.07, 192.28),
    ]:
        for hand in (1, -1):
            key = "underbody-chin-screw-" + str(len(rows) + 1)
            screw = parts[key]
            centre = np.array([x, y * hand, seat])
            require(abs(screw.bounding_box()[5] - seat + 0.12 - 20.0) < 0.001, key)
            require(
                0.118 < screw.min_gap(lip, 0.5) < 0.122
                and 0.13 < screw.min_gap(guard, 0.5) < 0.15,
                key,
            )
            for angle in np.arange(36) * np.pi / 18.0:
                r = np.array([np.cos(angle), np.sin(angle), 0.0])
                axis = centre + 4.7 * r
                face = crossings(lip, axis, z)
                grip = crossings(screw, axis, z)
                post = crossings(guard, axis, z)
                require(
                    len(face) == 2 and len(grip) == 2 and len(post) == 2,
                    (key, angle, face, grip, post),
                )
                require(
                    np.allclose(face, [0.0, back - seat], rtol=0, atol=0.001)
                    and abs(grip[-1] + 0.12) < 0.001
                    and abs(post[0] - face[-1] - 0.12) < 0.001,
                    (key, angle, face, grip, post),
                )
                # Sideways inspection at the screw shank avoids mistaking a
                # blind seat for a through bore or a loose cosmetic washer.
                bare = centre + 0.85 * z
                shaft = crossings(screw, bare, r, 0.0, 6.0)
                inside = crossings(lip, bare, r, 0.0, 4.0)
                top = crossings(guard, centre + 11.0 * z, r, 0.0, 5.0)
                require(
                    len(shaft) == len(inside) == len(top) == 1
                    and abs(shaft[0] - 2.5) < 0.01
                    and abs(inside[0] - 3.18) < 0.01
                    and abs(top[0] - 2.64) < 0.01,
                    (key, angle, shaft, inside, top),
                )
            require(
                not len(crossings(lip, centre, z))
                and not len(crossings(guard, centre, z)),
                key,
            )
            rows.append(
                {
                    "id": key,
                    "axis_at_lip_mm": centre.tolist(),
                    "lip_land_mm": back - seat,
                    "screw_to_land_mm": screw.min_gap(lip, 0.5),
                    "screw_to_guide_mm": screw.min_gap(guard, 0.5),
                }
            )
    return rows


def rear(parts):
    host = parts["cladding-lower-rear-valance"]
    rail = parts["rear-bumper-kick-sensor-frame"]
    tangent = np.array([1.0, 0.0, 0.287])
    u = tangent / np.linalg.norm(tangent)
    v = np.array([0.0, 1.0, 0.0])
    n = np.cross(u, v)
    centre = np.array([4457.0, 0.0, 353.22 - 0.287 * 104])
    result = []
    for x, y in [
        (4503, -360),
        (4503, -205),
        (4447, -205),
        (4402, 89),
        (4447, 330),
        (4503, 330),
    ]:
        p = centre + (x - 4457.0) * u + y * v
        for sign in (-1, 1):
            axis = p + sign * 4.1 * u
            tab = crossings(rail, axis, n, -7.0, 11.0)
            require(len(tab) >= 2 and tab[0] < -2.0 and tab[-1] > 5.0, (x, y, tab))
            require(not len(crossings(host, axis, n, -7.0, 10.0)), (x, y))
            for d in [9.7 * u, 17.6 * v]:
                edge = p + sign * d
                land = crossings(host, edge, n, -6.0, 10.0)
                require(
                    len(land) == 2
                    and abs(land[0]) < 0.47
                    and 3.35 < land[1] - land[0] < 4.4,
                    (x, y, land),
                )
        result.append(p.tolist())
    gaps = {}
    for key in (
        "rear-bumper-kick-sensor-frame",
        "rear-bumper-rear-parking-harness-r",
        "rear-bumper-rear-parking-harness-l",
    ):
        gap = host.min_gap(parts[key], 20.0)
        require(0.03 < gap < 20.0, (key, gap))
        gaps[key] = gap
    return {"slot_centres_mm": result, "minimum_gaps_mm": gaps}


def inspect(root):
    file = root / "vehicle.glb"
    keep = (
        "cladding-lower-front-lip",
        "cladding-lower-rear-valance",
        "underbody-front-splash-shield",
        "underbody-chin-screw-",
        "rear-bumper-kick-sensor-frame",
        "rear-bumper-rear-parking-harness-",
    )
    selected = {p.id: p.solid() for p in glb(file) if p.id.startswith(keep)}
    return {
        "vehicle_sha256": sha256(file),
        "fit_verified": False,
        "scope": "Digital seats only. No thread form, clamp, stiffness or vehicle fit validation.",
        "front": front(selected),
        "rear": rear(selected),
        "front_sections_per_joint": 36,
    }


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("root", type=Path)
    root = ap.parse_args().root
    data = inspect(root)
    (root / "reports").mkdir(exist_ok=True)
    (root / "reports" / "shield-check.json").write_text(
        json.dumps(data, indent=2) + "\n"
    )
    print(
        len(data["front"]),
        "screws,",
        len(data["rear"]["slot_centres_mm"]),
        "slots",
        data["rear"]["minimum_gaps_mm"],
    )
