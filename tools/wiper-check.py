"""Read back cowl through-holes and wiper mountings in the assembled GLB.

Nominal station locations are independent regression fixtures. No loaded
flexure, wiper timing, washer flow, or vehicle measurements are implied.
"""

import argparse
import json
from functools import lru_cache
from pathlib import Path

import numpy as np
from p2_geometry import glb, require, sha256


def inspect(mesh):
    check = {
        "aperture-supports-scuttle-water-channel",
        "aperture-supports-scuttle-forward-shelf",
        "front-compartment-lower-windscreen-cowl",
        "front-compartment-front-compartment-surround",
        "panels-hood",
        "greenhouse-windscreen",
    }
    obj = {}
    hardware = []
    for p in glb(mesh):
        moving = p.id.startswith("cowl-hardware-")
        if not moving and p.id not in check:
            continue
        key = (
            p.meta["component"].removeprefix("Wiper ")
            if moving or p.id.startswith("front-compartment-")
            else p.id
        )
        require(key not in obj, key)
        if moving:
            hardware.append(key)
        obj[key] = p
    require(len(hardware) >= 108, "Missing wiper components")

    @lru_cache(None)
    def solid(k):
        return obj[k].solid()

    X, Y, Z = np.eye(3)

    def center(k):
        vertices = obj[k].vertices
        return (vertices.min(0) + vertices.max(0)) * 0.5

    def pin_axis(k):
        # Principal axis of the long cartridge pin. Orient toward vehicle right.
        axis = np.linalg.eigh(np.cov(obj[k].vertices.T))[1][:, -1]
        return axis * np.sign(axis[0])

    def ringdirs(ax):
        v = X if abs(ax[0]) < 0.9 else Y
        y = np.cross(ax, v)
        y /= np.linalg.norm(y)
        x = np.cross(y, ax)
        return [
            x * np.cos(t) + y * np.sin(t) for t in np.arange(24) * np.pi / 12 + 0.01429
        ]

    def hits(k, p, v):
        return np.array(
            [q.distance * np.linalg.norm(v) for q in solid(k).ray_cast(p, p + v)]
        )

    rows = []
    ports = []

    def witness(tag, p, ax, inner, outer, shaft, bore, layer=0):
        def radius(k, d, i):
            w = hits(k, p, d * (max(shaft, bore) + 10))
            require(len(w) > i, (tag, k, p, w))
            return w[i]

        rays = ringdirs(ax)
        shafts = np.array([radius(inner, d, layer) for d in rays])
        bores = np.array([radius(outer, d, 0) for d in rays])
        require(np.max(abs(shafts - shaft)) < 0.080, (tag, inner, shafts, shaft))
        require(np.max(abs(bores - bore)) < 0.080, (tag, outer, bores, bore))
        gaps = bores - shafts
        require(min(gaps) > 0.12, (tag, min(gaps)))
        rows.append(
            {
                "section": tag,
                "inner": obj[inner].id,
                "outer": obj[outer].id,
                "station_mm": p.tolist(),
                "direction": ax.tolist(),
                "shaft_radius_mm": [min(shafts), max(shafts)],
                "bore_radius_mm": [min(bores), max(bores)],
                "min_radial_gap_mm": min(gaps),
            }
        )

    def port(label, center, ax, rad, travel):
        # The inner axial rays must pass through. The outside ring must
        # enter and exit the sheet, even at a tilted attachment surface.
        a = center - ax * travel
        stock = []
        for d in ringdirs(ax):
            empty = hits(label, a + d * (rad - 0.09), ax * 2 * travel)
            full = hits(label, a + d * (rad + 0.09), ax * 2 * travel)
            require(len(empty) == 0 and len(full) >= 2, (label, center, d, empty, full))
            stock.append(full[1] - full[0])
        ports.append(
            {
                "host": obj[label].id,
                "center_mm": center.tolist(),
                "direction": ax.tolist(),
                "trial_radius_mm": rad,
                "axial_stock_mm": [min(stock), max(stock)],
            }
        )

    trough = "aperture-supports-scuttle-water-channel"
    shelf = "aperture-supports-scuttle-forward-shelf"
    for name, p, d, seat, t, hole, rad in [
        ("outboard", [1215, -520, 893], X, "outboard stay", 11.0, trough, 3.8),
        ("central", [1211, -238, 893], X, "cradle", 11.4, trough, 3.8),
        ("inboard", [1119, -40, 862], -Z, "inboard stay", 9.6, shelf, 4.2),
    ]:
        p = np.array(p, dtype=float)
        prefix = "mount " + name + " "
        witness(name, p, d, prefix + "bolt", prefix + "sleeve", 2.96, 3.35)
        witness(name, p, d, prefix + "sleeve", prefix + "isolator", 4.31, 4.63, 1)
        witness(name, p, d, prefix + "isolator", seat, 7.32, 7.66, 1)
        witness(name, p + d * 16.0, d, prefix + "bolt", prefix + "collar", 2.96, 3.29)
        port(hole, p + t * d, d, rad, 4.0)
    witness(
        "locator",
        np.array([1115.0, -62.0, 912.0]),
        Z,
        "inboard stay",
        "pivot carrier R",
        3.06,
        3.43,
    )
    for name, px in [("forward", 1160.0), ("aft", 1196.0)]:
        for seat, z, r in [("cradle", 890.0, 2.38), ("reduction housing", 886.0, 2.37)]:
            witness(
                "motor " + name,
                np.array([px, -254.0, z]),
                Z,
                "gear foot " + name,
                seat,
                2.08,
                r,
            )
    for z, r, R, k in [
        (881.0, 4.38, 4.69, "reduction housing"),
        (902.0, 3.88, 4.18, "output crank"),
    ]:
        witness("reducer", np.array([1178.0, -290.0, z]), Z, "reducer shaft", k, r, R)
    for side in "LR":
        s = " " + side
        left = side == "L"
        C = np.array(
            [1246.14155467, -602.552, 1012.5] if left else [1111.65, -86.0, 1004.5]
        )

        def station(z, origin=C):
            return np.array([origin[0], origin[1], z])

        shaft = "spindle" + s
        for z, k, r, R in [
            (940.0 if left else 891.0, "rocker", 4.37, 4.68),
            (950.0 if left else 904.0, "pivot bush", 4.12, 4.56),
            (982.0 if left else 957.0, "boot", 4.12, 4.46),
            (999.0 if left else 983.0, "upper sleeve", 4.12, 4.51),
            (C[2], "pivot", 3.78, 4.09),
            (C[2] + 6.7, "arm nut", 3.78, 4.03),
        ]:
            witness("shaft" + s, station(z), Z, shaft, k + s, r, R)
        witness(
            "housing" + s,
            station(950.0 if left else 904.0),
            Z,
            "pivot bush" + s,
            "pivot carrier" + s,
            5.94,
            6.22,
            1,
        )
        port("Lower windscreen cowl", station(978.0 if left else 950.0), Z, 7.67, 28.0)
        if not left:
            port("Front compartment surround", station(927.0), Z, 8.52, 16.0)
        port(
            "Lower windscreen cowl",
            np.array([1216.0, -522.0, 978.48] if left else [1107.0, -28.0, 948.30]),
            Z,
            4.71,
            18.0,
        )
        a = 0.107 if left else -0.307
        e = np.array([np.cos(a), np.sin(a), 0.0])
        for which, k, d, r, R in [
            ("hinge", "pivot", 0.0, 2.39, 2.67),
            ("hinge", "arm", 7.8, 2.39, 2.66),
            ("anchor", "pivot", 3.9, 1.24, 1.54),
            ("keeper", "arm", 7.8, 1.17, 1.45),
            ("ferrule", "arm", 7.8, 1.36, 1.66),
            ("ferrule", "arm strap", 0.0, 1.36, 1.61),
        ]:
            pin = "arm " + which + s
            witness(which + s, center(pin) + e * d, e, pin, k + s, r, R)
        u = pin_axis("blade pin" + s)
        for pin, k, d, r, R in [
            ("arm rivet", "arm tip", 7.2, 1.16, 1.44),
            ("arm rivet", "arm strap", 0.0, 1.16, 1.42),
            ("blade pin", "blade insert", 4.06, 2.08, 2.39),
            ("blade pin", "blade clip", 0.0, 2.08, 2.36),
        ]:
            witness(pin + s, center(pin + s) + u * d, u, pin + s, k + s, r, R)
    for sleeve, p in [
        ("pivot carrier L", [1246.14155467, -574.0, 954.6]),
        ("pivot carrier R", [1111.65, -104.0, 909.7]),
        ("outboard stay", [1230.0, -520.0, 949.0]),
        ("cradle", [1184.0, -231.0, 940.0]),
    ]:
        witness(
            "carrier",
            np.array(p),
            Y,
            "carrier tube",
            sleeve,
            8.15,
            {"cradle": 8.56, "outboard stay": 8.76}.get(sleeve, 8.54),
            1,
        )
    # Measure the equator of each retained spherical head and both surfaces
    # of its separate socket, in the tilted link coordinates.
    R = np.array([1111.65, -86.0, 0.0])
    L = np.array([1246.14155467, -602.552, 0.0])
    offset = np.array([-37.0, -41.0, 0])
    motor = np.array([1178.0, -290.0, 0.0])
    throw = 32.36
    initial = R + offset
    crank = motor + (motor - initial) * throw / np.linalg.norm(motor - initial)
    for label, a, b, first, second in [
        (
            "motor",
            crank + Z * 907.67,
            initial + Z * 907.67,
            "crank ball",
            "compound ball R",
        ),
        (
            "equaliser",
            initial + Z * 878.5,
            L + offset + Z * 924.5,
            "compound ball R",
            "equaliser ball L",
        ),
    ]:
        u = (b - a) / np.linalg.norm(b - a)
        v = np.cross(u, Z)
        v /= np.linalg.norm(v)
        ax = np.cross(v, u)
        for p, which, stem in ((a, "drive", first), (b, "follower", second)):
            k = label + " " + which + " socket"
            witness("head", p, ax, stem, k, 3.61, 3.92)
            witness("eye", p, ax, k, label + " link", 5.47, 5.78, 1)

    clearance = {}
    for name in ["panels-hood", "greenhouse-windscreen"]:
        fixed = solid(name)
        distances = [(fixed.min_gap(solid(k), 15.0), k) for k in hardware]
        gap, key = min(distances)
        require(gap > 0.10 and gap < 15.0, (name, key, gap))
        clearance[name] = {"closest": obj[key].id, "gap_mm": gap}
    require(len(rows) == 65 and len(ports) == 8, "Incomplete wiper study")
    return {
        "vehicle_sha256": sha256(mesh),
        "fit_verified": False,
        "directions_per_ring": 24,
        "scope": "Rigid model in the parked pose. No loaded clearance, adjustment, timing or fit data.",
        "components": len(hardware),
        "clearances": clearance,
        "through_holes": ports,
        "rings": rows,
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    data = inspect(root / "vehicle.glb")
    (root / "reports").mkdir(exist_ok=True)
    (root / "reports/wiper-check.json").write_text(json.dumps(data, indent=2) + "\n")
    print(
        len(data["rings"]),
        "rings,",
        len(data["through_holes"]),
        "through-holes",
        data["clearances"],
    )
