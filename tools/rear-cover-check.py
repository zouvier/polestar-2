"""Probe both rear cover interfaces on the actual installed vehicle GLB.

The gauges check the assembly model. The hidden catches, materials, travel,
head sizes and driver approaches remain estimates. The tests never simulate
moving the full fascia, deforming a snap or pulling on a cable.
"""

import argparse
import json
from pathlib import Path
from functools import lru_cache
import numpy as np
import p2_geometry as geo


def inspect(root):
    path = root / "vehicle.glb"
    report = dict(vehicle_sha256=geo.sha256(path), units="mm", fit_verified=False)
    parts = {p.id: p for p in geo.glb(path)}
    keys = list(parts)
    boxes = np.asarray([np.r_[p.vertices.min(0), p.vertices.max(0)] for p in parts.values()])
    tracks = {k: p.track for k, p in parts.items()}

    @lru_cache(None)
    def solid(k):
        return parts[k].solid()

    def table(key, fields, rows):
        report[key] = [dict(zip(fields.split(), row, strict=True)) for row in rows]

    X, Y, Z = np.eye(3)

    def unit(v):
        return v / np.linalg.norm(v)

    def tube(o, d, lo, hi, r):
        # Circumscribed regular polygon. Every axial level encloses the
        # circular section, including between the 72 directions.
        v = Y if abs(d[1]) < 0.5 else Z
        u = unit(np.cross(v, d))
        v = np.cross(d, u)
        return geo.man.Manifold.cylinder(hi - lo, r / np.cos(np.pi / 72), quality=72).transform(
            np.array([u, v, d, o + d * lo]).T
        )

    prefix = "rear-bumper-apron-"
    cover = "panels-rear-bumper-cover"
    ledge = "aperture-supports-tailgate-latch-ledge"

    def axes(h):
        s = 1 if h == "r" else -1
        A = unit(np.array([1.0, -0.306 * s, 0.0]))
        E = unit(np.array([0.306, s, 0.0]))
        W = np.array([3835.0, 877.0 * s, 0.0])
        j = np.array([4428.33, 585.0 * s, 760.0])
        n = unit(np.array([1.0, -0.241 * s, 0.307]))
        u = unit(np.array([0.241, s, 0.0]))
        v = np.cross(n, u) * s
        F = np.array([3838.0, 891.0 * s, 694.0])
        f = Y * s
        B = np.array([4458.0, 507.0 * s, 734.0])
        b = unit([0.57357643635, 0.0, 0.81915204429])
        r = np.cross(Y, b)
        return W, A, E, j, n, u, v, F, f, B, b, r

    rows = []
    stages = []
    issues = []

    def audit(label, o, d, probes, own, omit=(), targets=()):
        geo.require(set(own) <= set(keys), "set(own) <= set(keys)")
        compared = set()
        for tag, lo, hi, r in probes:
            tool = tube(o, d, lo, hi, r)
            b = np.array(tool.bounding_box())
            near = np.maximum(b[:3] - boxes[:, 3:], boxes[:, :3] - b[3:]).max(1)
            score = (2.0, "-")
            for ix in np.flatnonzero(near < 2):
                k = keys[ix]
                if k in own:
                    continue
                g = tool.min_gap(parked[k] if k in parked else solid(k), 2.0)
                removed = any(k == a or (a.endswith("*") and k.startswith(a[:-1])) for a in omit)
                compared.add(k)
                rows.append((label, tag, k, removed, lo, hi, r, g))
                if removed:
                    continue
                if g < 0.02:
                    issues.append((label, tag, k, g))
                score = min(score, (g, k))
            stages.append([label, tag, lo, hi, r, *score])
        geo.require(set(targets) <= compared, (label, set(targets) - compared))

    def parked_open():
        # Use declared liftback pose for the probe stage including any moving
        # subgroups. Nothing on the liftback is deleted for access.
        from scipy.spatial.transform import Rotation

        d = json.loads((root / "reports/motion.json").read_bytes())
        for i, k in enumerate(keys):
            name = tracks.get(k, "")
            if name.split("/")[0] != "liftback":
                continue
            a = d["tracks"][name][-1]
            T = np.column_stack([Rotation.from_quat(a["q"]).as_matrix(), a["mm"]])
            parked[k] = solid(k).transform(T)
            boxes[i] = parked[k].bounding_box()
        geo.require(
            len(parked) > 0 and len(parked) == sum(t.split("/")[0] == "liftback" for t in tracks.values()),
            "Liftback pose missing",
        )

    parked = {}

    def tests():
        parked_open()
        for s, h in [(1, "r"), (-1, "l")]:
            W, A, E, j, n, u, v, F, f, B, b, r = axes(h)
            # Maximum radial envelopes in the locked position during an
            # axial turn. They bound the 45 degree release and the rubber
            # head after unlocking. The model omits flex and full cover removal.
            shoe = prefix + "buffer-shoe-" + h
            stop = "jambs-tailgate-rubber-stop-" + h
            audit(
                shoe,
                B,
                b,
                [
                    ("twist shank", -26.38, -1.03, 8.13),
                    ("twist tabs", -25.13, -22.78, 13.31),
                    ("head and pad", -1.03, 55.0, 16.1),
                ],
                [shoe, stop],
                targets=[cover, prefix + "buffer-ferrule-" + h],
            )
            lamp = "jambs-lamp-pocket-trim-" + h
            arch = "cladding-rear-wheel-flare-" + h
            Q = "panels-rear-quarter-and-roof-rail-" + h
            socket = prefix + "jamb-socket-" + h
            washer = prefix + "jamb-washer-" + h
            screw = prefix + "jamb-screw-" + h
            audit(
                screw,
                j,
                n,
                [("shank", -10.48, 42.0, 2.54), ("head", 5.93, 52.0, 6.54), ("tool", 7.53, 133.0, 6.68)],
                [screw],
                [lamp],
                targets=[cover, washer, socket],
            )
            audit(washer, j, n, [("ring", 4.51, 47.0, 7.68)], [screw, washer], [lamp], targets=[cover])
            screw = prefix + "arch-screw-" + h
            audit(
                screw,
                F,
                f,
                [("shank", -9.7, 62.0, 2.42), ("head", 26.05, 77.0, 6.06), ("tool", 29.77, 130.0, 3.4)],
                [screw],
                [arch],
                targets=[cover, Q, prefix + "arch-receiver-" + h, arch],
            )
            for k, t, z in [("lower", 145.0, 610.0), ("upper", 269.0, 716.0)]:
                pin = prefix + "locator-" + k + "-" + h
                # Tip and axial shank only. Peg moves with the carrier.
                # This checks engagement in the stationary sockets.
                audit(
                    pin,
                    W + t * A + z * Z,
                    E,
                    [("withdraw", -13.4, 19.0, 4.64)],
                    [pin, prefix + "corner-carrier-" + h],
                    targets=[Q, prefix + "guide-liner-" + k + "-" + h],
                )

        geo.require(not issues, issues)
        table("sweeps", "moving envelope from_mm to_mm radius_mm gap_cap2_mm nearest", stages)
        table(
            "axial_comparisons", "moving envelope near_part absent from_mm to_mm radius_mm gap_cap2_mm", rows
        )
        report["liftback_pose_count"] = len(parked)

    tests()
    land = []
    rad = []
    void = []
    shut = []

    def axis_hits(k, o, d, l, h):
        hits = solid(k).ray_cast(o + l * d, o + h * d)
        return sorted(float((np.array(p.position) - o) @ d) for p in hits)

    def check(k, o, d, pos, r0, r1, inside=False):
        a = unit(np.cross(Y if abs(d[1]) < 0.9 else X, d))
        b = np.cross(d, a)
        p = o + d * pos
        angles = 0.0135 + np.arange(48) * np.pi / 24
        values = [axis_hits(k, p, a * np.cos(t) + b * np.sin(t), 0, r1 + 3) for t in angles]
        geo.require(all(values), (k, pos, values[:3]))
        hit = np.array([q[0] for q in values])
        # Point at the bore centre must begin outside a ring or inside a shank.
        geo.require(min(hit) > r0 and max(hit) < r1, (k, pos, min(hit), max(hit)))
        probe = tube(o, d, pos - 0.04, pos + 0.04, r0 * 0.9)
        difference = (probe - solid(k)) if inside else (probe ^ solid(k))
        geo.require(difference.status() == geo.man.Error.NoError and difference.is_empty(), (k, pos))
        rad.append([k, *o, *d, pos, "pin" if inside else "receiver", len(hit), min(hit), max(hit)])

    def witness(label, a, b, lim=0.75):
        d = solid(a).min_gap(solid(b), 4.0)
        geo.require(0.1 < d < lim, (label, a, b, d))
        land.append((label, a, b, d))

    def port(k, o, d, lo, hi, limit, a, b):
        # Inclined sheet. Find the edge independently in 48 angular planes.
        # Sample the shell on the outside, then bisect its local thickness.
        u = unit(np.cross(Y, d))
        w = np.cross(d, u)
        thick = []
        values = []
        for angle in 0.038 + np.arange(48) * np.pi / 24:
            r = u * np.cos(angle) + w * np.sin(angle)
            mat = axis_hits(k, o + r * (limit + 0.23), d, lo, hi)
            geo.require(len(mat) == 2, (k, mat))
            thick.append(mat[1] - mat[0])
            l = axis_hits(k, o + d * np.mean(mat), r, 0.0, limit + 1.0)
            geo.require(l and limit - 0.08 < l[0] < limit + 0.05, (k, angle, l))
            values.append(l[0])
        geo.require(a < min(thick) and max(thick) < b, (k, min(thick), max(thick)))
        geo.require(
            (solid(k) ^ tube(o, d, lo, hi, limit - 0.11)).is_empty(),
            "(solid(k) ^ tube(o, d, lo, hi, limit - 0.11)).is_empty()",
        )
        rad.append([k, *o, *d, (lo + hi) / 2, "folded sheet", len(values), min(values), max(values)])
        shut.append((k, limit, min(thick), max(thick)))

    def pocket(label, parent, child, p, d, r, l, low, high):
        h1 = axis_hits(parent, p, d, -r, r)
        h2 = axis_hits(child, p, d, -r, r)
        # Report contiguous void, occupied zone and both free flanks.
        neg = max(v for v in h1 if v < 0.0)
        pos = min(v for v in h1 if v > 0.0)
        fill = [v for v in h2 if neg < v < pos]
        geo.require(len(fill) == l and neg < fill[0] < fill[-1] < pos, (label, neg, pos, h2))
        gap = min(fill[0] - neg, pos - fill[-1])
        geo.require(low < gap < high, (label, gap, fill))
        void.append((label, parent, child, *p, neg, pos, fill[0], fill[-1], gap))

    def latch(label, p, d, a, b, sa, sb):
        # A perpendicular section under each barb. Both positions are
        # just outside the window. A return must cover the host material.
        h1 = axis_hits(a, p, d, *sa)
        h2 = axis_hits(b, p, d, *sb)
        geo.require(len(h1) == len(h2) == 2, (label, h1, h2))
        geo.require(0.23 < h2[0] - h1[1] < 0.79, (label, h1, h2))
        stops.append((label, a, b, *p, *h1, *h2, h2[0] - h1[1]))

    stops = []
    rail = prefix + "threshold-carrier"
    witness("top shoulder", cover, rail)
    witness("body lead", ledge, rail, 1.6)
    for h in "rl":
        W, A, E, j, n, u, v, F, f, B, b, r = axes(h)
        s = 1 if h == "r" else -1
        Q = "panels-rear-quarter-and-roof-rail-" + h
        ch = "aperture-supports-tailgate-channel-" + h
        corner = prefix + "corner-carrier-" + h
        stop = "jambs-tailgate-rubber-stop-" + h
        shoe = prefix + "buffer-shoe-" + h
        annulus = prefix + "buffer-ferrule-" + h
        jamb = prefix + "jamb-screw-" + h
        nut = prefix + "jamb-socket-" + h
        ring = prefix + "jamb-washer-" + h
        arch = prefix + "arch-screw-" + h
        clip = prefix + "arch-receiver-" + h
        for a, c in [
            (cover, corner),
            (cover, Q),
            (stop, shoe),
            (shoe, cover),
            (shoe, annulus),
            (annulus, cover),
            (annulus, ch),
            (nut, ch),
            (nut, cover),
            (ring, cover),
            (ring, jamb),
            (nut, jamb),
            (arch, clip),
            (arch, cover),
            (clip, Q),
            (clip, cover),
        ]:
            witness(h, a, c)
        port(ch, j, n, -8.0, 6.0, 5.66, 3.0, 4.1)
        port(ch, B, b, -30.0, -8.0, 15.98, 1.6, 3.9)
        check(cover, j, n, 2.4, 3.51, 3.56)
        check(nut, j, n, -2.0, 2.9, 2.96)
        check(ring, j, n, 5.01, 3.1, 3.17)
        check(jamb, j, n, -5.0, 2.5, 2.56, True)
        check(arch, F, f, 0.0, 2.38, 2.44, True)
        for pos in (2.0, 11.0, 23.6, 24.5):
            check(cover, F, f, pos, 3.17, 3.22)
        check(Q, F, f, -1.0, 4.6, 4.65)
        check(clip, F, f, -6.0, 2.78, 2.83)
        check(shoe, B, b, -5.0, 8.08, 8.15, True)
        for k, o, pos in [("lower", 145.0, 610.0), ("upper", 269.0, 716.0)]:
            a = W + o * A + pos * Z
            peg = prefix + "locator-" + k + "-" + h
            sleeve = prefix + "guide-liner-" + k + "-" + h
            for left, right in [(peg, corner), (peg, sleeve), (sleeve, corner), (sleeve, Q)]:
                witness(k, left, right)
            check(corner, a, E, 16.0, 5.07, 5.13)
            check(Q, a, E, -1.0, 8.23, 8.30)
            check(peg, a, E, 20.0, 4.61, 4.66, True)
            check(corner, a, E, 7.0, 6.54, 6.60)
            p = axis_hits(peg, a, A, -7.0, 7.0)
            geo.require(
                np.allclose(p, [-4.64, -1.29, 1.29, 4.64], atol=0.014),
                "np.allclose(p, [-4.64, -1.29, 1.29, 4.64], atol=0.014)",
            )
            for sign in (-1.0, 1.0):
                latch("pin " + k + h, a + 5.55 * sign * A, -E, corner, peg, (-26.0, -9.9), (-9.95, -5.6))
            check(sleeve, a, E, -1.2, 5.16, 5.21)
        for t, z, g in [
            (74.0, 710.29, 0.041),
            (130.0, 713.38, 0.061),
            (250.0, 767.65, 0.817),
            (367.0, 821.72, 0.011),
        ]:
            a = W + t * A + z * Z + 27.35 * E
            pocket("wing " + str(t) + h, cover, corner, a - 3.1 * Z, unit(A + g * Z), 24.0, 4, 1.3, 2.0)
            for sign in (-1.0, 1.0):
                q = a + 12.65 * sign * (A + g * Z)
                latch("corner barb " + str(t) + h, q, Z, cover, corner, (-4.81, -1.7), (-1.67, 2.71))
        p = W + 196.4 * A + 478.0 * Z + 22.95 * E
        pocket("leg " + h, corner, cover, p, Z, 7.0, 4, 0.84, 0.94)
        for a in [-1, 1]:
            latch("foot " + h, p + a * 5.3 * Z, -E, corner, cover, (-2.4, 1.4), (1.4, 8.0))
        for y in (96.0, 277.0):
            y *= s
            p = np.array([4500.6 if abs(y) < 200 else 4490.53, y, 700.0])
            pocket(
                "lead " + str(y),
                ledge,
                rail,
                p,
                unit(Z - X * (1.169 if abs(y) < 200 else 1.2)),
                14.0,
                2,
                2.12,
                2.29,
            )
            for a in (-20.0, 20.0):
                q = np.array([4518.0, y + a, 711.68])
                pocket("edge " + str(y + a), cover, rail, q, Z, 6.0, 2, 1.3, 1.46)
                latch("strip " + str(y + a), q + 3.3 * Z, -X, cover, rail, (-2.0, 1.31), (1.32, 6.0))
        for sign in (-1.0, 1.0):
            p = B + Y * sign * 11.4
            latch("shoe " + h, p, -b, annulus, shoe, (4.0, 22.51), (22.52, 26.0))
    table("bores", "id x y z dx dy dz depth probe rays min_r max_r", rad)
    table("seats", "joint left right min_gap_mm", land)
    table("guides", "label parent child x y z opening_0 opening_1 land_0 land_1 min_gap_mm", void)
    table("stack", "part r sheet_min sheet_max", shut)
    table("barbs", "label lip hook x y z seat_back seat_front tip_in tip_out offset_mm", stops)

    controls = []

    def obstruct(label, a, k, d):
        bad = geo.common(a, solid(k))
        geo.require(bad and bad["volume_mm3"] > 0.01, (label, k, bad))
        controls.append([label, k, *d, bad["volume_mm3"], *bad["bounds_mm"]])

    for h, s in [("r", 1), ("l", -1)]:
        W, A, E, j, n, u, v, F, f, B, b, r = axes(h)
        shoe = solid(prefix + "buffer-shoe-" + h)
        guide = prefix + "corner-carrier-" + h
        obstruct(
            "locked stop against channel ferrule",
            shoe.translate(b * 1.8),
            prefix + "buffer-ferrule-" + h,
            1.8 * b,
        )
        obstruct(
            "flare left in place", tube(F, f, 29.77, 130.0, 3.4), "cladding-rear-wheel-flare-" + h, 0.0 * Z
        )
        trim = "jambs-lamp-pocket-trim-" + h
        obstruct("lamp trim left in place", tube(j, n, 7.53, 133.0, 6.68), trim, 0.0 * Z)
        wrong = unit([1.0, -0.38 * s, 0.55]) * 7.0
        obstruct("inboard lift of trim", solid(trim).translate(wrong), "jambs-tailgate-opening-seal", wrong)
        for label in ("lower", "upper"):
            peg = solid(prefix + "locator-" + label + "-" + h)
            liner = prefix + "guide-liner-" + label + "-" + h
            obstruct("inward locator movement into land", peg.translate(-1.5 * E), guide, -1.5 * E)
            obstruct("outward locator movement without flex", peg.translate(1.5 * E), guide, 1.5 * E)
            obstruct("pull straight aft with locator in sleeve", peg.translate(2.0 * X), liner, 2.0 * X)
        obstruct("corner vertical snap", solid(guide).translate(-1.9 * Z), cover, -1.9 * Z)
    rail = solid(prefix + "threshold-carrier")
    obstruct("strip lock without tab release", rail.translate(1.44 * X), cover, 1.44 * X)
    obstruct("body lead vertically displaced", rail.translate(2.3 * Z), ledge, 2.3 * Z)
    table(
        "controls", "misregistration obstruction dx dy dz overlap_mm3 minx miny minz maxx maxy maxz", controls
    )
    for k, n in dict(bores=48, seats=50, guides=22, stack=4, barbs=40, controls=24).items():
        geo.require(len(report[k]) == n, (k, len(report[k]), n))
    report["flare_gaps_mm"] = {}
    for h in "lr":
        q = solid("panels-rear-quarter-and-roof-rail-" + h)
        flare = solid("cladding-rear-wheel-flare-" + h)
        gap = q.min_gap(flare, 4.0)
        geo.require(gap > 0.5, ("flare and quarter", h, gap))
        report["flare_gaps_mm"][h] = gap
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    result = inspect(root)
    out = root / "reports/rear-cover-check.json"
    out.write_text(json.dumps(result, indent=2, allow_nan=False, default=lambda x: x.item()) + "\n")
    print({k: len(r) for k, r in result.items() if isinstance(r, list)}, result["flare_gaps_mm"])
