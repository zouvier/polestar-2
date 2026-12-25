"""Exercise the display as installed. Values below are regression targets only."""

import argparse
import json
from pathlib import Path

import numpy as np
from p2_geometry import glb, require, sha256

a = np.deg2rad(17.5)
s, c = np.sin(a), np.cos(a)
# Rear of display viewed from bonnet. Left to right, inwards toward
# dashboard from the surface of the glass, and up along the LCD.
right, rear, up = np.array([[0.0, -1.0, 0.0], [-c, 0.0, -s], [-s, 0.0, c]])
face = np.array([1714.6, 0.0, 930.05]) - 2.6 * rear


def place(x, z, d):
    return face + x * right + z * up + d * rear


def check(path):
    rows = {
        "Display cradle",
        "Textile fascia",
        "Fascia edge",
        "Fascia return",
        "Lower stack skirt",
        "Display console shroud",
    }
    pieces = {
        p.meta["component"]: p
        for p in glb(path)
        if p.meta["component"].startswith("Centre display") or p.meta["component"] in rows
    }
    require(rows <= pieces.keys(), "Incomplete display and receivers")
    parts = {name: p.solid() for name, p in pieces.items()}
    report = dict(
        vehicle_sha256=sha256(path),
        fit_verified=False,
        units="mm",
        scope="Inferred posts and illustrative fasteners. No physical mount coordinates.",
        rings=[],
        mounts=[],
        samples={},
    )

    def ring(label, x, z, d, radius):
        point = place(x, z, d)
        rays = []
        for theta in 0.01911 + np.arange(128) * np.pi / 64:
            end = point + (radius + 1.55) * (np.cos(theta) * right + np.sin(theta) * up)
            hits = parts[label].ray_cast(point, end)
            require(hits, (label, theta, x, z, d))
            rays.append(hits[0].distance * (radius + 1.55))
        require(radius - 0.027 < min(rays) <= max(rays) < radius + 0.002, (label, min(rays), max(rays)))
        report["rings"].append(
            dict(
                part=label,
                center_mm=point.tolist(),
                nominal_radius_mm=radius,
                observed_min_mm=min(rays),
                observed_max_mm=max(rays),
            )
        )

    def stack(x, z, labels, near, far, limit=0.65):
        for theta in np.arange(8) * np.pi / 4 + 0.103:
            tip = place(x, z, near) + (np.cos(theta) * right + np.sin(theta) * up) * 4.12
            bounds = []
            for part in labels:
                hits = parts[part].ray_cast(tip, tip + (far - near) * rear)
                require(len(hits) == 2, (part, len(hits), x, z))
                bounds.extend(h.distance * (far - near) for h in hits)
            spaces = np.diff(bounds)[1::2]
            require(min(spaces) > 0.05 and max(spaces) < limit, (labels, spaces))
        report["mounts"].append(dict(center_mm=place(x, z, 0.0).tolist(), order=labels))

    for label, w, h in [
        ("Centre display case", 214.4, 271.8),
        ("Centre display lens", 211.4, 268.8),
        ("Centre display", 0.6 * 11.15 * 25.4, 0.8 * 11.15 * 25.4),
    ]:
        xy = (pieces[label].vertices - face) @ np.stack((right, up)).T
        span = np.ptp(xy, axis=0)
        require(max(abs(span - [w, h])) < 0.001, (label, span))
        report["samples"][label] = span.tolist()
    for sign, hand in ((-1, " R"), (1, " L")):
        for level, z in ((" upper", 83.6), (" lower", -87.85)):
            x = 50.8 * sign
            prefix = "Centre display"
            sleeve = prefix + " threaded sleeve" + level + hand
            bolt = prefix + " carrier screw" + level + hand
            ring(prefix + " receiver tray", x, z, 13.99, 2.55)
            ring(prefix + " radio casting", x, z, 16.2, 4.92)
            ring(sleeve, x, z, 22.25, 2.3)
            ring(prefix + " carrier", x, z, 27.44, 2.78)
            require(parts[sleeve].min_gap(parts[bolt], 3.0) > 0.25, bolt)
            stack(x, z, [sleeve, prefix + " carrier", bolt], 13.0, 35.0)
            xc = sign * 75.425 - 2.225
            zc = 81.9 if z > 0 else -102.9
            ring(prefix + " backing", xc, zc, 5.01, 1.43)
            ring(prefix + " case", xc, zc, 6.53, 1.85)
            require(
                parts[prefix + " case screw" + level + hand].min_gap(parts[prefix + " backing"], 2.0) > 0.15,
                level,
            )
        x = 64.5 * sign
        for part, d, r in (
            ("Display cradle", 71.0, 3.14),
            ("Textile fascia", 88.0 - sign * 1.72, 7.76),
            ("Fascia edge", 96.9 - sign * 1.72, 7.76),
            (prefix + " dash spacer" + hand, 89.0, 3.1),
            ("Fascia return", 111.0, 3.16),
            (prefix + " dash nut" + hand, 117.0, 2.76),
        ):
            ring(part, x, 20.0, d, r)
        stack(
            x,
            20.0,
            [
                prefix + " dash bolt" + hand,
                "Display cradle",
                prefix + " dash spacer" + hand,
                "Fascia return",
                prefix + " dash nut" + hand,
            ],
            60.0,
            124.0,
        )
        ring("Display console shroud", 51.0 * sign, -117.0, 28.0, 2.62)
        ring("Lower stack skirt", 51.0 * sign, -117.0, 44.0, 2.62)
        require(parts[prefix + " shroud button" + hand].min_gap(parts["Lower stack skirt"], 5.0) > 0.18, hand)

    # Check the unobstructed centre of the cable pass and both surrounding walls.
    for label in (
        "Display cradle",
        "Textile fascia",
        "Fascia edge",
        "Fascia return",
        "Centre display cable sleeve",
    ):
        for x in np.linspace(-30.0, 30.0, 11):
            for z in (11.0, 20.0, 29.0):
                require(not parts[label].ray_cast(place(x, z, 43.0), place(x, z, 123.0)), (label, x, z))
    require(len(report["rings"]) == 40 and len(report["mounts"]) == 6, "Missing fixtures")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    result = check(root / "vehicle.glb")
    (root / "reports" / "display-check.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print("Display lens and LCD, 40 profiles, 6 fastening stacks and 165 cable passage rays passed")
