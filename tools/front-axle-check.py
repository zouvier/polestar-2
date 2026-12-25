"""Probe the model's two front subframes, steering, bridge and arm joints.
Coordinates and clearances apply to the exported reconstruction only.
"""

import argparse
import json
from pathlib import Path
import numpy as np
import manifold3d as man
import p2_geometry as geo
from p2_geometry import require

X, Y, Z = np.eye(3)


def normalize(a):
    return a / np.linalg.norm(a)


pitch, roll = np.radians([5.0, 14.0])
up = np.array([np.sin(pitch) * np.cos(roll), -np.sin(roll), np.cos(pitch) * np.cos(roll)])
aft = normalize([up[2], 0.0, -up[0]])
out = np.cross(up, aft)
strut_eye = np.array([858.0, 660.0, 309.0]) + 55.2 * aft + 232.5 * up
upper = strut_eye - 23.0 * out
lower = np.array([951.0, 559.0, 0.0])
lower[2] = upper[2] - np.sqrt(277**2 - np.sum((upper[:2] - lower[:2]) ** 2))


def shelf_seats(side):
    # Estimated local aft/outboard offsets, including the L clearance adjustments.
    if side == "l":
        return [(64.0, -11.0), (-53.0, -34.0), (-53.0, 39.0)]
    return [(64.0, 0.0), (-53.0, -38.0), (-53.0, 35.0)]


def check_shelf(db, side):
    # Check the order on the exported parts independently of the nominal bore probes.
    prefix = "subframes-front-drive-shelf-"
    sign = 1 if side == "r" else -1

    def center(label):
        box = np.asarray(db[prefix + label + "-" + side].bounding_box())
        return (box[:2] + box[3:5]) * [0.5, 0.5 * sign]

    eye = center("bridge-insert")
    expected = (905.0, 232.0) if side == "r" else (918.0, 216.0)
    require(np.linalg.norm(eye - expected) < 0.01, f"Moved drive eye axis {side}")
    solo, inner, outer = [center(f"seat-{i}-pin") for i in (1, 2, 3)]
    # The horizontal section crosses the outer edge, then both lips of the window.
    body = db[prefix + "casting"]
    lips = body.ray_cast((712.0, sign * 287.0, 590.0), (848.0, sign * 287.0, 590.0))
    require(len(lips) == 3, f"Missing shelf window {side}")
    x = (lips[1].position[0] + lips[2].position[0]) * 0.5
    clear = not body.ray_cast((x, sign * 287.0, 550.0), (x, sign * 287.0, 610.0))
    require(clear, f"Blocked shelf window {side}")

    def signed(p):
        a, b = outer - inner
        return a * (p[1] - inner[1]) - b * (p[0] - inner[0])

    require(outer[1] > eye[1] > inner[1], f"Swapped shelf pair {side}")
    require(signed(solo) < signed(eye) < 0 < signed((x, 287.0)), f"Reversed shelf seats {side}")
    for i, offset in enumerate(shelf_seats(side), 1):
        for part in ("pin", "nut"):
            label = f"seat-{i}-{part}"
            require(np.linalg.norm(center(label) - eye - offset) < 0.01, f"Off-axis shelf {label} {side}")

    # A ring can cover the nearby opening without colliding with its casting.
    pilot = man.Manifold.cylinder(82.0, 4.0, 4.0, 48).translate((868.0, sign * 163.0, 550.0))
    for name, part in db.items():
        if name.startswith(prefix):
            require(part.min_gap(pilot, 2.0) > 0.04, f"Covered shelf pilot {side} by {name}")


def probes(side):
    behind = "@cradle-rear-crossmember"
    beneath = "@cradle-front-crossmember"
    width = 64.0 if side == "r" else 96.0
    for z, word in [(242.8, "lower"), (277.8, "upper")]:
        yield (
            "@receiver-" + word,
            (722.0, 458.0 - width / 2, z),
            Y,
            width / 2 + 3.0,
            4.45,
            9.0,
            ["@beam-receiver", "#end-supports-front-lower-beam-tongue-" + side],
        )
    yield (
        "wishbone-leading",
        (792.0, 426.0, 263.0),
        X,
        40.0,
        6.35,
        9.35,
        ["@wishbone-clevis", "wishbone-leading-sleeve"],
    )
    yield "wishbone-aft", (1054.0, 428.0, 261.0), Z, 42.0, 6.7, 10.1, [beneath, behind, "wishbone-aft-sleeve"]
    yield "roll-link-upper", strut_eye, out, 10.0, 5.4, 12.0, ["#suspension-front-roll-link-bracket-" + side]
    yield "roll-link-lower", lower - 25.0 * Y, Y, 12.0, 5.4, 10.0, ["stabilizer"]
    for x, q in [(765.8, "-forward"), (856.7, "")]:
        yield (
            "stabilizer-saddle" + q,
            (x, 337.2, 254.0),
            Z,
            55.0,
            4.6,
            7.5,
            [beneath, behind, "stabilizer-spacer" + q, "stabilizer-saddle"],
        )
    yield "rack-seat", (1007.0, 245.0, 271.0), Z, 32.0, 6.0, 12.0, ["rack-seat", "steering-rack"]
    yield "steering-tip", (996.0, 676.0, 359.0), Z, 20.0, 6.25, 11.0, ["steering-ear"]
    for i, (x, y) in enumerate([(859.0, 610.0), (841.0, 641.0), (877.0, 641.0)]):
        yield f"ball-joint-{i + 1}", (x, y, 233.0), Z, 30.0, 5.0, 9.0, ["ball-joint-carrier", "wishbone-arm"]
    x, y = (905.0, 232.0) if side == "r" else (918.0, 216.0)
    for i, (a, b) in enumerate(shelf_seats(side)):
        yield (
            f"@drive-shelf-seat-{i + 1}",
            (x + a, y + b, 585.0),
            Z,
            31.0,
            4.8,
            9.0,
            ["@drive-shelf-casting", "@drive-shelf-ring"],
        )
    motor = "#drivetrain-front-upper-" + ("right" if side == "r" else "left") + "-eye"
    yield None, (x, y, 576.0), Z, 62.0, 7.48, 10.8, ["@drive-shelf-bridge", "@drive-shelf-collar", motor]
    yield None, (416.0, 410.0, 265.0), Z, 48.0, 4.35, 10.0, ["@cradle-wing", beneath]
    yield None, (507.0, 382.0, 265.0), Z, 48.0, 5.77, 12.0, ["@cradle-wing", beneath]
    yield None, (492.0, 522.0, 392.0), Z, 40.0, 6.6, 8.4, ["@outrigger-ferrule", "@outrigger-seat"]
    for y0 in [0.0, 101.0] if side == "r" else [101.0]:
        yield None, (756.0, y0, 204.0), Z, 32.0, 13.7, 20.0, [behind, beneath]
    yield None, (623.0, 375.0, 257.0), Z, 60.0, 5.6, 11.0, [behind, beneath]
    yield None, (890.3, 465.1, 257.0), Z, 60.0, 6.7, 16.0, [behind, beneath]
    for x, y in [(1091.0, 462.0), (1091.0, 331.35), (1006.7, 420.1)]:
        yield None, (x, y, 284.0), Z, 30.0, 7.65, 10.0, [behind]
        if y != 462.0:
            yield None, (x, y, 215.0), Z, 32.0, 20.25, 23.0, [beneath]
    yield None, (1062.7, 382.3, 286.0), Z, 25.0, 4.3, 8.0, [behind]
    yield None, (739.0, 344.5, 255.0), Z, 60.0, 9.1, 12.0, [behind, beneath]
    yield None, (809.8, 352.6, 255.0), Z, 60.0, 6.6, 18.0, [behind, beneath]


def run(path):
    report = []
    db = {
        piece.id: piece.solid()
        for piece in geo.glb(path)
        if piece.id.startswith(
            (
                "suspension-front-",
                "subframes-front-",
                "end-supports-front-lower-beam-tongue-",
                "drivetrain-front-upper-",
            )
        )
    }
    pins = count = 0
    for side, d in [("r", 1), ("l", -1)]:

        def ident(word):
            if word.startswith("#"):
                return word[1:]
            k = "subframes-front-" + word[1:] if word.startswith("@") else "suspension-front-" + word
            return k if k in db else k + "-" + side

        check_shelf(db, side)
        for key, p, n, distance, r, reach, nodes in probes(side):
            p, n = np.asarray(p) * [1, d, 1], np.asarray(n) * [1, d, 1]
            u = normalize(np.cross(n, X if abs(n[0]) < 0.9 else Y))
            v = np.cross(n, u)
            probe = man.Manifold.cylinder(2 * distance, r, r, 36).transform(
                np.column_stack((u, v, n, p - n * distance))
            )
            label = "empty bore"
            if key:
                label = ident(key + "-pin")
                # The actual pin traverses the central station.
                along = db[label].ray_cast(p - u * 19.0, p + u * 19.0)
                require(len(along) == 2 and along[0].distance < 0.5 < along[1].distance, str(label))
                pins += 1
            for node in nodes:
                k = ident(node)
                s = db[k]
                gap = s.min_gap(probe, 10.0)
                require(gap > 0.04 and geo.common(s, probe) is None, str((label, k, p, gap)))
                # Probe the annulus to distinguish an open passage from
                # an axis that lies completely outside the named part.
                hits = 0
                intervals = []
                for theta in np.arange(0.0, 2 * np.pi, np.pi / 8) + 0.03:
                    q = p + reach * (u * np.cos(theta) + v * np.sin(theta))
                    ray = s.ray_cast(q - n * distance, q + n * distance)
                    hits += int(len(ray) > 0)
                    intervals.extend((2 * point.distance - 1) * distance for point in ray)
                full = node.startswith(("@cradle-", "@drive-shelf-")) or node == "stabilizer-saddle"
                minimum = 16 if full else 6
                require(hits >= minimum, str((k, hits, p, reach)))
                if key:
                    # A narrow rod along each pin centre must overlap
                    # the host's axial interval while remaining in air.
                    main = db[label].ray_cast(p + u * 0.11 - n * 80, p + u * 0.11 + n * 80)
                    require(
                        len(main) >= 2 and main[0].distance < 0.5 < main[-1].distance,
                        f"Missing {label} through {k}",
                    )
                    start = (2 * main[0].distance - 1) * 80.0
                    end = (2 * main[-1].distance - 1) * 80.0
                    run = end - start
                    require(
                        min(end, max(intervals)) - max(start, min(intervals)) > 1.0,
                        str((k, intervals, start, end)),
                    )
                else:
                    run = ""
                report.append(
                    dict(
                        side=side,
                        pin=label,
                        center_mm=p.tolist(),
                        axis=n.tolist(),
                        host=k,
                        probe_radius_mm=r,
                        annulus_radius_mm=reach,
                        material_rays=hits,
                        pin_length_mm=run if key else None,
                        probe_gap_mm=gap,
                    )
                )
                count += 1
        # Distinguish the exposed outer flange from an extra lower
        # bore. The small pilot stops at uninterrupted lower metal.
        pan = db[ident("@cradle-front-crossmember")]
        for theta in np.arange(24) * np.pi / 12:
            x = 1091.0 + 14.0 * np.cos(theta)
            y = d * (462.0 + 14.0 * np.sin(theta))
            require(not pan.ray_cast((x, y, 155.0), (x, y, 260.0)), "Covered outer rear flange")
        require(
            len(pan.ray_cast((1062.7, d * 382.3, 155.0), (1062.7, d * 382.3, 260.0))) == 2,
            "Unexpected through pilot",
        )
        mouth = db[ident("@beam-receiver")].bounding_box()
        width = 64.0 if side == "r" else 96.0
        require(abs(mouth[4] - mouth[1] - width) < 0.01, "Wrong socket side or width")
        # At a slight X offset the path must meet two pierced walls
        # on each part. Check that neither cell is grazed by its drill.
        tongue = db["end-supports-front-lower-beam-tongue-" + side]
        for level, z in [("upper", 277.8), ("lower", 242.8)]:
            for obj in (db[ident("@beam-receiver")], tongue):
                for x in (716.0, 728.0):
                    require(
                        len(obj.ray_cast((x, d * 330.0, z), (x, d * 480.0, z))) == 4, "Missing receiver cheek"
                    )
            cy = d * (458.0 - width / 2)
            line = tongue.ray_cast((722.0, cy, 231.0), (722.0, cy, 289.0))
            require(
                len(line) == 6 and min(abs(hit.position[2] - z) for hit in line) > 5.5, "Cut into socket cell"
            )
            a = db[ident("@receiver-" + level + "-nut")].bounding_box()
            require(max(abs(a[1]), abs(a[4])) < 458.0 - width, "Receiver nut must be inboard")
    require(pins == 32 and count == 120, "Front axle check coverage")
    return dict(fit_verified=False, glb_sha256=geo.sha256(path), pins=pins, passages=count, checks=report)


if __name__ == "__main__":
    args = argparse.ArgumentParser()
    args.add_argument("root", type=Path)
    args.add_argument("--out", type=Path)
    opts = args.parse_args()
    report = run(opts.root / "vehicle.glb")
    out = opts.out or opts.root / "reports" / "front-axle-check.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(report, indent=2, allow_nan=False) + "\n")
    print(report["pins"], "pin axes and", report["passages"], "front cradle passages clear.")
