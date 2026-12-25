"""Independent tests of the reconstructed hatch hardware and swept envelope.

Dimensions below describe the sample in vehicle mm. No live actuator,
locking logic, strength, force or vehicle compatibility is implied.
"""

import argparse
from functools import lru_cache
import json
from pathlib import Path

import numpy as np
from scipy.spatial import ConvexHull
from scipy.spatial.transform import Rotation

from p2_geometry import glb, require, sha256

X, Y, Z = np.eye(3)
PIVOT = np.array([3488.0, 0, 1387.0])
BASE = np.array([3658.0, 562.0, 1268.0])
HEAD = np.array([4096.0, 562.0, 1112.0])


def unit(v):
    return v / np.linalg.norm(v)


def projected(sequence, points):
    rotations = Rotation.from_quat([row["q"] for row in sequence]).as_matrix()
    offsets = np.array([row["mm"] for row in sequence])
    return np.einsum("tij,nj->tni", rotations, points) + offsets[:, None, :]


def extend(pivot, base, head, rad):
    # Solve in the side plane. d(length)/d(theta) is the signed lever
    # arm of a unit extension force about the release hinge.
    r = head - pivot
    q = (
        pivot
        + np.c_[
            r[0] * np.cos(rad) - r[2] * np.sin(rad),
            np.zeros(len(rad)) + r[1],
            r[0] * np.sin(rad) + r[2] * np.cos(rad),
        ]
    )
    arm = q - pivot
    line = q - base
    d = np.linalg.norm(line, axis=1)
    lever = (line[:, 2] * arm[:, 0] - line[:, 0] * arm[:, 2]) / d
    require(lever.min() > 1 and (np.diff(d) > 0).all(), "Actuator crosses a dead centre or retracts")
    return q, d, lever


def envelope(parts):
    # Compute the exact extremes under a single rotation, including
    # extrema between frames. For each direction, only hull vertices
    # in the XZ plane can set the support of that rigid body.
    points = np.vstack([p.vertices[:, ::2] for p in parts.values() if p.track == "liftback"])
    hull = points[ConvexHull(points).vertices] - PIVOT[::2]
    radius = np.linalg.norm(hull, axis=1)
    theta = np.arctan2(hull[:, 1], hull[:, 0])
    top = np.clip(np.pi / 2 - theta, 0, np.pi / 3)
    back = np.clip(-theta, 0, np.pi / 3)
    z = PIVOT[2] + radius * np.sin(theta + top)
    x = PIVOT[0] + radius * np.cos(theta + back)
    result = dict(
        max_z_mm=float(z.max()),
        max_z_angle_deg=float(np.degrees(top[z.argmax()])),
        max_x_mm=float(x.max()),
        max_x_angle_deg=float(np.degrees(back[x.argmax()])),
        extra_rear_mm=float(x.max() - 4606),
    )
    for part in ("Liftback lock housing", "Liftback pull R"):
        verts = parts[part].vertices
        bottom = (verts - PIVOT) @ np.array([np.sin(np.pi / 3), 0, 0.5]) + PIVOT[2]
        result[part + " open lower edge mm"] = float(bottom.min())
    return result


def audit(root):
    scene = root / "vehicle.glb"
    keys = root / "reports/motion.json"
    doc = json.loads(keys.read_text())
    parts = {}
    for p in glb(scene):
        n = p.meta["component"]
        if p.track.startswith("liftback") or n.startswith(
            ("Gate ", "Tailgate channel", "Tailgate top ledge")
        ):
            require(n not in parts, f"Duplicate part {n}")
            parts[n] = p

    @lru_cache(None)
    def body(n, track=""):
        require(parts[n].track == track, f"{n} must follow {track}")
        return parts[n].solid()

    records = []
    failures = []
    ray_count = 0

    def test(n, axis, point, lo, hi, inside, outside, track, negative=False):
        """A whole ring must pass through the bore. The next ring hits the wall."""
        nonlocal ray_count
        u = unit(np.cross(axis, Z if abs(axis[2]) < 0.95 else X))
        v = np.cross(axis, u)
        m = body(n, track)
        for theta in np.arange(24) * np.pi / 12 + 0.053:
            ray = u * np.cos(theta) + v * np.sin(theta)
            for r in (inside, outside):
                if r is None:
                    continue
                start = point + lo * axis + r * ray
                end = point + hi * axis + r * ray
                hits = m.ray_cast(start, end)
                ray_count += 1
                if r == inside:
                    require(not hits, f"{n} obstructed bore at radius {r} and angle {theta}")
                else:
                    require(len(hits) >= 2, f"{n} missing wall at radius {r} and angle {theta}")
        if not negative:
            records.append(
                dict(
                    part=n,
                    axis=axis.tolist(),
                    origin_mm=point.tolist(),
                    track=track,
                    range_mm=[lo, hi],
                    inside_mm=inside,
                    wall_mm=outside,
                )
            )

    def reject(name, fn):
        try:
            fn()
        except ValueError:
            failures.append(name)
        else:
            raise ValueError("Fault accepted " + name)

    def ring(n, axis, p, lo, hi, inner, outer, t="", control=False):
        test(n, axis, p, lo, hi, inner, outer, t)
        if control:
            # Displace the expected bore radially by two millimetres.
            u = unit(np.cross(axis, Z if abs(axis[2]) < 0.95 else X))
            reject(
                n + " shifted at " + str(p.round(1)),
                lambda: test(n, axis, p + 2 * u, lo, hi, inner, outer, t, True),
            )

    def stack(prefix, host, plate, p, axis, level, track):
        # Coordinate along screw, from the head towards the nut.
        a, b, c, d, e, f = level
        ring(prefix + " screw " + side, axis, p, a - 6, f + 2, None, 2.92, track)
        ring(prefix + " nut " + side, axis, p, e - 1, f + 2, 3.13, 4.26, track)
        ring(plate, axis, p, b - 1, c + 1, 3.18, 4.75, track)
        ring(host, axis, p, d - 1, e + 1, 3.18, 4.65, track, True)

    t = "liftback"
    count = 0
    distances = {}
    paths = {}
    for side, sign in (("L", -1), ("R", 1)):
        s = " " + side
        suffix = side.lower()
        out = sign * Y
        H = PIVOT + 341 * out
        # A sleeve turns inside the fork with the lid. The stepped pin
        # runs through both cheeks and the sleeve, never through the lid skin.
        ring("Gate hinge pivot" + s, out, H, -19, 19, None, 3.06)
        for lo, hi in [(-16, -7), (7, 16)]:
            ring("Gate hinge fork" + s, out, H, lo, hi, 3.22, 4.6)
        ring("Gate hinge upper leaf" + s, out, H, -8, 8, 3.82, 4.52, t)
        ring("Gate hinge upper bush" + s, out, H, -8, 8, 3.30, 3.56, t)
        foot = H - 28 * X
        ring("Gate hinge foot screw" + s, Z, foot, -63, -34, None, 4.0)
        for member, z0, z1, r in (
            ("support", -56, -48, 5.75),
            ("fork", -50, -42, 5.75),
            ("foot nut", -62, -53, 5.22),
        ):
            ring("Gate hinge " + member + s, Z, foot, z0, z1, 4.29, r, "", member == "support")
        for i, name in ((-1, "inboard"), (1, "outboard")):
            stack(
                "Gate hinge upper " + name,
                "Liftback inner pressing",
                "Gate hinge upper leaf" + s,
                H + 30 * X + 22 * i * out,
                Z,
                (-34.2, -33.7, -30.96, -30.4, -28.23, -22.38),
                t,
            )
        count += 4
        B = BASE * [1, sign, 1]
        T = HEAD * [1, sign, 1]
        for top, p, skew, trans, level in [
            (True, T, 0.38, 43, (4, 4.35, 8.91, 9.36, 11, 17.6)),
            (False, B, 0.315, 31, (14.1, 14.55, 20.7, 21.1, 26.05, 32)),
        ]:
            u = unit(X - skew * Z)
            w = np.cross(u, Y)
            track = t if top else ""
            label = "upper" if top else "lower"
            prefix = "Gate drive " + label + " "
            plate = prefix + "clevis" + s
            host = "Liftback inner pressing" if top else "Tailgate channel" + s
            for i, name in ((-1, "forward"), (1, "aft")):
                stack(
                    prefix + name, host, plate, p + i * 14.8 * u + trans * out, w if top else -w, level, track
                )
            ring(prefix + "pin" + s, out, p, -17, 32, None, 4.36, track)
            ring(prefix + "retainer" + s, out, p, 22, 30, 4.65, 5.49, track)
            ring(plate, out, p, 16, 24, 4.65, 5.86, track)
            eye = "Gate drive " + ("top" if top else "base") + " eye" + s
            moving = t + ("/plunger-" if top else "/barrel-") + suffix
            ring(eye, out, p, -12, 12, 4.75, 6.05, moving, True)
            count += 3
        for a, b, j in (
            ("Gate hinge support" + s, "Tailgate top ledge", ""),
            ("Gate hinge upper leaf" + s, "Liftback inner pressing", t),
            ("Gate drive lower clevis" + s, "Tailgate channel" + s, ""),
            ("Gate drive upper clevis" + s, "Liftback inner pressing", t),
        ):
            distance = body(a, j).min_gap(body(b, j), 3.0)
            require(0.1 < distance < 0.9, f"Seat gap {a}: {distance}")
            distances[a] = float(distance)
        degrees = np.arange(61)
        head, d, lever = extend(PIVOT, B, T, np.radians(degrees))
        # The derivative is a single sinusoid divided by a positive
        # distance. The open angular interval is shorter than pi. With
        # positive endpoint derivatives it cannot cross zero inside.
        require(
            abs(d[0] - 465) < 1.0 and abs(d[-1] - 630) < 1.0 and abs(d[-1] - d[0] - 165) < 1,
            "Unexpected stroke",
        )
        tracks = doc["tracks"]
        for name, point, expected in [
            ("liftback", T, head),
            ("liftback/barrel-" + suffix, B, B),
            ("liftback/plunger-" + suffix, T, head),
            ("liftback", H, H),
        ]:
            got = projected(tracks[name], [point])[:, 0]
            require(np.max(np.abs(got - expected)) < 1.0e-6, f"Pivot slipped {name}")
        paths[side] = dict(
            closed_mm=float(d[0]),
            open_mm=float(d[-1]),
            stroke_mm=float(d[-1] - d[0]),
            lever_arms_mm=lever.tolist(),
            upper_eye_mm=head.tolist(),
            lower_eye_mm=B.tolist(),
        )
        reject(
            "eye behind support " + side,
            lambda: extend(
                PIVOT,
                np.array([4171.0, 562.0 * sign, 1080.0]),
                np.array([3739.0, 562.0 * sign, 1265.0]),
                np.radians(degrees),
            ),
        )
    sweep = envelope(parts)
    require(
        0 < sweep["max_x_angle_deg"] < 60 and 0 < sweep["extra_rear_mm"] < 270,
        f"Check mid-travel envelope {sweep}",
    )
    return dict(
        glb_sha256=sha256(scene),
        motion_sha256=sha256(keys),
        fit_verified=False,
        basis="Digital trial geometry and sampled transforms. No measured hinge or hardware coordinates.",
        fasteners=count,
        rays=ray_count,
        rejected_controls=failures,
        drives=paths,
        contacts_mm=distances,
        rigid_sweep=sweep,
        probes=records,
    )


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("root", type=Path)
    ap.add_argument("--out", type=Path)
    args = ap.parse_args()
    data = audit(args.root)
    (args.out or args.root / "reports/gate-check.json").write_text(json.dumps(data, indent=2) + "\n")
    print(
        data["fasteners"],
        "pins or bolts,",
        data["rays"],
        "rays,",
        len(data["rejected_controls"]),
        "negative controls",
    )
    print(data["rigid_sweep"])
