"""Inspect every installed wheel bolt and loose collar on each generated wheel set.

The fixtures check model construction. None of the clearances represents a
machining tolerance, thread engagement, torque requirement or socket approval.
"""

import argparse
import json
from pathlib import Path

import numpy as np
from p2_geometry import glb, require, sha256


def cross(part, point, v, span=15.0):
    return [span * x.distance for x in part.ray_cast(point, point + span * v)]


def check_corner(case, layer, fixed, axle, hand):
    spec = case[axle]
    y = np.array([0.0, 1.0 if hand == "r" else -1.0, 0.0])
    centre = (
        np.array([spec["x_mm"], 0.0, 345.0]) + y * spec["hub_plane_abs_y_mm_inferred"]
    )
    prefix = f"{axle}-wheels-{axle}-"

    def piece(k):
        return layer[prefix + k + "-" + hand].solid()

    rim = piece("performance-rim" if case["id"] == "factory20" else "study-rim")
    cap = piece("centre-cap")
    hub = fixed["suspension-" + axle + "-wheel-hub-proxy-" + hand]
    disc = layer[f"brakes-{axle}-replacement-disc-{hand}"].solid()
    angles = np.arange(24) * np.pi / 12 + 0.01421
    rays = np.stack((np.cos(angles), np.zeros_like(angles), np.sin(angles)), axis=1)
    levels = np.array([9.7, 11.0, 12.75, 14.26, 15.98])
    reports = []
    for k in range(5):
        pin = piece("lug-bolt-" + str(k + 1))
        ring = piece("lug-collar-" + str(k + 1))
        label = f"{case['id']}/{axle}-{hand}/{k + 1}"
        a = np.pi / 2.0 + k * np.pi * 2 / 5.0
        origin = centre + 54.0 * np.array([np.cos(a), 0.0, np.sin(a)])
        require(ring.genus() == 1 and pin.genus() == 0, label)
        cone = []
        seat = []
        head = []
        bores = []
        gaps = []
        sockets = []
        for d in rays:
            for z in levels:
                p = origin + z * y
                c = cross(ring, p, d)
                b = cross(rim, p, d)
                sh = cross(pin, p, d)
                require(
                    len(c) == 2 and len(b) >= 1 and len(sh) == 1,
                    (label, p, d, c, b, sh),
                )
                cone.append(c[1])
                seat.append(b[0])
                gaps.append(c[0] - sh[0])
            # The planar back of the loose ring sits just below the bolt head.
            p = origin + 9.15 * d + 16.64 * y
            u, v = cross(ring, p, y, 3.0), cross(pin, p, y, 3.0)
            require(len(u) == 1 and len(v) == 1, (label, u, v))
            head.append(v[0] - u[0])
            # Check the major diameter through both plates. Hub threads
            # are deliberately replaced by a smooth coaxial passage.
            for z, host in [(-2.0, disc), (-5.0, disc), (-9.0, hub), (-14.0, hub)]:
                p = origin + z * y
                bolt = cross(pin, p, d, 10.0)
                hole = cross(host, p, d, 10.0)
                require(len(bolt) == 1 and len(hole) >= 1, (label, p, d, bolt, hole))
                bores.append(hole[0] - bolt[0])
            # With the centre cover removed, an empty straight approach
            # at the trial 25.4 mm tool OD must extend to the flange.
            sockets.append(cross(rim, origin + 19.0 * y, d, 16.0)[0] - 12.7)
            require(
                not cross(rim, origin + 12.7 * d + 18.8 * y, y, 80.0),
                (label, "tool envelope"),
            )
        cone = np.reshape(cone, (-1, len(levels)))
        seat = np.reshape(seat, cone.shape)
        profile = seat - cone
        slope = np.polyfit(levels, seat.mean(axis=0), 1)[0]
        angle = float(2.0 * np.rad2deg(np.arctan(slope)))
        require(
            abs(angle - 60.0) < 0.08 and np.max(abs(profile - 0.1)) < 0.002,
            (label, angle, profile),
        )
        require(
            min(gaps) > 0.18 and min(bores) > 0.13 and min(sockets) > 0.30,
            (label, min(gaps), min(bores), min(sockets)),
        )
        require(np.max(abs(np.array(head) - 0.16)) < 0.002, (label, head))
        cap_gap = pin.min_gap(cap, 5.0)
        seat_gap = ring.min_gap(rim, 1.0)
        require(
            0.88 < cap_gap < 0.98 and 0.079 < seat_gap < 0.094,
            (label, cap_gap, seat_gap),
        )
        # Direction-independent across flats calculated using opposite
        # radial intersections, ignoring the concentric head recess.
        radii = []
        for theta in np.arange(60) * np.pi / 30:
            d = np.array([np.cos(theta), 0.0, np.sin(theta)])
            hit = cross(pin, origin + 22.0 * y, d)
            require(len(hit) == 1, (label, hit))
            radii.append(hit[0])
        flats = min(np.array(radii[:30]) + np.array(radii[30:]))
        require(abs(flats - 19.0) < 0.001, (label, flats))
        reports.append(
            {
                "id": label,
                "axis_point_mm": origin.tolist(),
                "included_deg": angle,
                "min_seat_distance_mm": seat_gap,
                "seat_radial_difference_mm": [profile.min(), profile.max()],
                "head_gap_mm": min(head),
                "sleeve_radial_gap_mm": min(gaps),
                "hub_disc_radial_gap_mm": min(bores),
                "head_flats_mm": flats,
                "socket_radial_gap_mm": min(sockets),
                "cover_minimum_mm": cap_gap,
            }
        )
    return reports


def inspect(root):
    layers = root / "layers"
    exterior = layers / "exterior.glb"
    fixed = {p.id: p.solid() for p in glb(exterior) if "-wheel-hub-proxy-" in p.id}
    sets = {}
    for case in json.loads((root / "reports/wheels.json").read_text()):
        layer = layers / (case["id"] + ".glb")
        parts = {
            p.id: p
            for p in glb(layer)
            if p.id.startswith(("front-wheels-", "rear-wheels-", "brakes-"))
        }
        reports = []
        for ax in ("front", "rear"):
            for hand in "lr":
                reports.extend(check_corner(case, parts, fixed, ax, hand))
        sets[case["id"]] = {"sha256": sha256(layer), "seats": reports}
        print(
            case["id"],
            len(reports),
            "positions, minimum seat gap",
            round(min(r["min_seat_distance_mm"] for r in reports), 6),
            "mm",
        )
    return {
        "scope": "Nominal geometry only. No torque, engagement, service or fit validation.",
        "fit_verified": False,
        "exterior_sha256": sha256(exterior),
        "directions": 24,
        "axial_stations_mm": [9.7, 11.0, 12.75, 14.26, 15.98],
        "layers": sets,
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    (root / "reports/lug-check.json").write_text(
        json.dumps(inspect(root), indent=2) + "\n"
    )
