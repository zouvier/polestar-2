"""Inspect the forward reinforcement, including its two continuous cells.

Reconstruct the eight paths from the installed fasteners. Inspect a
rounded square followed by a round bore and the bore of the nut. A
missing corner or a slit to the edge fails even if the bolt itself clears.
Results apply only to the digital study in the GLB.
"""

from pathlib import Path
import argparse
import math
import json
import numpy as np
from p2_geometry import glb, require, sha256


def square(y, z, a=9.5, b=9.2, r=2.2):
    # Radius to the rounded rectangular boundary along a unit direction.
    y, z = abs(y), abs(z)
    t = min(a / max(1.0e-9, y), b / max(1.0e-9, z))
    if t * y <= a - r or t * z <= b - r:
        return t
    d = y * (a - r) + z * (b - r)
    return d + math.sqrt(max(0.0, d * d + r * r - (a - r) ** 2 - (b - r) ** 2))


def inspect(path):
    parts = {}
    expected = {
        "Front reinforcement": 6,
        "Front beam foot R": 9,
        "Front beam foot L": 8,
        "Front extension box R": 30,
        "Front extension box L": 30,
        "Front rail landing R": 7,
        "Front rail landing L": 9,
        "Front lower frame front rail": 2,
        "Front lower frame rear rail": 5,
        "Front lower frame ribbed web": 0,
    }
    for hand in ("L", "R"):
        for part, n in {
            "Front lower beam leg": 1,
            "Front lower beam landing": 2,
            "Front lower beam tongue": 5,
            "Front lower frame tapered side": 0,
            "Front Receiver flange": 2,
            "Front Beam receiver": 4,
            "Front extension outrigger": 2,
            "Front extension side tab": 2,
        }.items():
            expected[part + " " + hand] = n
    for obj in glb(path):
        name = obj.meta["component"]
        if name in expected or name.startswith(
            (
                "Front beam bolt ",
                "Front beam nut ",
                "Front tow eye sleeve ",
                "Front lower beam ",
                "Front Receiver ",
            )
        ):
            require(name not in parts, f"Duplicate {name}")
            parts[name] = obj
    solids = {key: obj.solid() for key, obj in parts.items()}
    for key, value in expected.items():
        model = solids[key]
        require(model.genus() == value and len(model.decompose()) == 1, f"Unexpected topology on {key}")
    rays = 0
    rows = []
    inferred = np.array([[480.0, 583.0], [594.0, 575.0], [490.0, 402.0], [578.0, 413.0]])
    for hand in ("R", "L"):
        for index in range(1, 5):
            suffix = f"{index} {hand}"
            bolt = "Front beam bolt " + suffix
            v = parts[bolt].vertices
            x0, x1 = v[:, 0].min(), v[:, 0].max()
            face = np.unique(v[v[:, 0] > x1 - 0.04], axis=0)
            cy, cz = face[:, 1:].mean(axis=0)
            require(
                len(face) >= 32 and np.ptp(np.linalg.norm(face[:, 1:] - [cy, cz], axis=1)) < 0.005,
                f"Bad tip on {bolt}",
            )
            require(
                np.linalg.norm([abs(cy), cz] - inferred[index - 1]) < 0.002, "Wrong rail pattern at " + bolt
            )
            prior = x0
            checks = []
            for layer, r in (
                ("Front beam foot " + hand, None),
                ("Front rail landing " + hand, 8.35),
                ("Front beam nut " + suffix, 7.8),
            ):
                body = solids[layer]
                gap = body.min_gap(solids[bolt], 5.0)
                require(
                    0.25 < gap < 1.8 and (body ^ solids[bolt]).is_empty(), f"{layer} conflicts with {bolt}"
                )
                intervals = []
                for i in range(80):
                    theta = (i + 0.19) * math.pi / 40.0
                    dy, dz = math.cos(theta), math.sin(theta)
                    nominal = square(dy, dz) if r is None else r
                    for delta in (-0.17, 0.17):
                        y, z = cy + dy * (nominal + delta), cz + dz * (nominal + delta)
                        hits = body.ray_cast((x0 - 4.0, y, z), (x1 + 3.0, y, z))
                        rays += 1
                        require(
                            len(hits) == (0 if delta < 0.0 else 2),
                            f"Bad opening in {layer} around {bolt} at sample {i}",
                        )
                        if hits:
                            intervals.append([hit.position[0] for hit in hits])
                start, end = np.array(intervals).T
                require(
                    prior < min(start) < max(end) < x1 and min(end - start) > 1.0,
                    f"Bad plate order at {layer} and {bolt}",
                )
                prior = max(end)
                checks.append(
                    dict(
                        part=layer,
                        minimum_gap_to_bolt_mm=round(gap, 4),
                        minimum_axial_wall_mm=round(min(end - start), 4),
                    )
                )
            rows.append(dict(fastener=bolt, checked=checks))
    transverse = []
    lower = []
    for hand, sign in (("R", 1.0), ("L", -1.0)):
        for upper in (True, False):
            level = "upper" if upper else "lower"
            y = sign * (374.0 if (hand == "R") == upper else 481.0)
            z = 267.5 if upper else 244.0
            bolt = "Front lower beam " + level + " bolt " + hand
            nut = "Front lower beam " + level + " nut " + hand
            seat = "Front lower beam landing " + hand
            back = "Front Receiver flange " + hand
            pin = solids[bolt]
            tip = parts[bolt].vertices
            centre = np.unique(tip[tip[:, 0] > tip[:, 0].max() - 0.05], axis=0)[:, 1:].mean(0)
            require(np.linalg.norm(centre - [y, z]) < 0.002, "Lower fastener axis changed: " + bolt)
            stack = []
            prior = 319.0
            for layer in (seat, back, nut):
                body = solids[layer]
                gap = body.min_gap(pin, 5.0)
                require(0.25 < gap < 2.0 and (body ^ pin).is_empty(), f"{layer} obstructs {bolt}")
                hx = []
                for a in np.arange(72) * math.pi / 36.0 + 0.013:
                    u, v = math.cos(a), math.sin(a)
                    if layer == seat:
                        radius = square(u, v, 9.1, 7.1, 6.9) if upper else 7.6
                    else:
                        radius = 7.7 if layer == back else 6.42
                    for dr in (-0.19, 0.19):
                        pt = (y + u * (radius + dr), z + v * (radius + dr))
                        ray = body.ray_cast((308.0, *pt), (347.0, *pt))
                        rays += 1
                        require(len(ray) == (0 if dr < 0 else 2), f"{layer} opening radius failed at {pt}")
                        if ray:
                            hx.append([i.position[0] for i in ray])
                start, end = np.asarray(hx).T
                require(
                    start.min() > prior and end.max() < tip[:, 0].max() and (end - start).min() > 2.0,
                    f"Reversed or partial stack for {bolt}",
                )
                prior = end.max()
                stack.append(
                    {"part": layer, "gap_mm": gap, "x_interval_mm": [float(start.min()), float(end.max())]}
                )
            # Reversing a fitted flange would put metal in the passage.
            for label in (seat, back):
                bad = solids[label].ray_cast((306.0, y, 511.5 - z), (347.0, y, 511.5 - z))
                rays += 1
                require(len(bad) == 2, "Incorrect mirrored plate control " + label)
            lower.append({"fastener": bolt, "yz_mm": [y, z], "checked": stack})
        width = 64.0 if hand == "R" else 96.0
        for level, z in (("upper", 277.8), ("lower", 242.8)):
            key = "Front Receiver " + level + " "
            name = key + "pin " + hand
            bolt = solids[name]
            # Follow the transverse pin from the outboard head through
            # both cheeks, both walls of the hollow block and the nut.
            host = "Front Beam receiver " + hand
            tongue = "Front lower beam tongue " + hand
            nut = key + "nut " + hand
            axis = np.array([722.0, 458.0 * sign, z])
            toward = np.array([0.0, -sign, 0.0])

            def probe(label, shift):
                nonlocal rays
                rays += 1
                hits = solids[label].ray_cast(
                    axis + toward * (-14.0) + shift, axis + toward * (width + 17.0) + shift
                )
                return np.array([(h.position - axis) @ toward for h in hits])

            end = probe(name, np.array([1.0, 0.0, 0.0]))
            require(
                len(end) == 2 and np.allclose(end, [-10.75, width + 12.75], atol=0.005),
                f"Wrong head, length or handedness of {name}",
            )
            for label, r, qty in ((host, 5.25, 4), (tongue, 5.0, 4), (nut, 4.84, 2)):
                gap = bolt.min_gap(solids[label], 3.0)
                require(0.35 < gap < 1.1, f"Transverse pin clearance {name} and {label}")
                for angle in np.arange(40) * np.pi / 20.0 + 0.018:
                    u = np.array([math.cos(angle), 0.0, math.sin(angle)])
                    require(len(probe(label, u * (r - 0.18))) == 0, f"Obstructed {label}")
                    wall = probe(label, u * (r + 0.18))
                    require(
                        len(wall) == qty and np.diff(wall.reshape(-1, 2), axis=1).min() > 2.5,
                        f"Missing wall around {name} in {label}",
                    )
            shift = np.array([6.14, 0.0, 0.0])
            walls = np.r_[probe(host, shift), probe(tongue, shift), probe(nut, shift)]
            require(
                np.allclose(
                    walls,
                    [
                        0,
                        4.4,
                        width - 4.4,
                        width,
                        5.55,
                        8.95,
                        width - 8.95,
                        width - 5.55,
                        width + 0.75,
                        width + 10.35,
                    ],
                    atol=0.01,
                ),
                f"Reversed or shifted socket at {name}",
            )
            transverse.append(dict(pin=name, origin_mm=axis.tolist(), installed_width_mm=width))
        stub = solids["Front extension outrigger " + hand]
        for x, expected_hits in ((313.3, 0), (334.0, 2), (354.7, 0)):
            rays += 1
            require(
                len(stub.ray_cast((x, 580.0 * sign, 533.0), (x, 650.0 * sign, 533.0))) == expected_hits,
                f"Side extrusion {hand} missing an opening or web",
            )
        host = solids["Front rail landing " + hand]
        for y, z, expected_hits in [
            (508.0, 500.0, 0),
            (495.0, 538.0, 0),
            (567.0, 500.0, 2),
            (540.0, 572.0, 0 if hand == "R" else 2),
            (523.0, 405.0, 0 if hand == "L" else 2),
            (551.0, 405.0, 0 if hand == "L" else 2),
        ]:
            rays += 1
            require(
                len(host.ray_cast((381.0, y * sign, z), (391.0, y * sign, z))) == expected_hits,
                f"Wrong handed rail {hand} at {y, z}",
            )
    # Avoid the cross drillings. Three intersections with material in
    # sequence (bottom, bent divider and top wall) bound two passages.
    beam = solids["Front reinforcement"]
    for offset in np.linspace(-570.0, 570.0, 87):
        if abs(offset - 494.0) < 30.0:
            continue
        x = 3350.0 - math.sqrt(3265.0**2 - offset**2)
        hits = beam.ray_cast((x, offset, 389.0), (x, offset, 600.0))
        rays += 1
        require(
            len(hits) == 6 and min(np.diff([hit.position[2] for hit in hits])) > 2.0,
            f"Missing cell wall near {offset} mm",
        )
    eye = "Front tow eye sleeve R"
    pts = parts[eye].vertices
    cy, cz = (pts[:, 1:].min(0) + pts[:, 1:].max(0)) / 2.0
    for theta in np.arange(72) * math.pi / 36.0:
        y, z = cy + 9.4 * math.sin(theta), cz + 9.4 * math.cos(theta)
        for label in (eye, "Front reinforcement"):
            rays += 1
            require(not solids[label].ray_cast((51.0, y, z), (180.0, y, z)), f"Blocked sleeve at {label}")
    return dict(
        source_sha256=sha256(path),
        units="mm",
        fit_verified=False,
        scope="Digital openings only. No physical mounting, crash or towing checks.",
        connected_tunnels=expected,
        joints=rows,
        lower_joints=lower,
        transverse=transverse,
        rays=rays,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    result = inspect(args.folder / "vehicle.glb")
    target = args.out or args.folder / "reports" / "front-joints.json"
    target.parent.mkdir(parents=True, exist_ok=True)
    target.write_text(json.dumps(result, indent=2) + "\n")
    print(
        f"{len(result['joints'])} main and {len(result['lower_joints'])} lower bolt paths, {len(result['transverse'])} transverse pins, {result['rays']} section and opening rays passed."
    )
