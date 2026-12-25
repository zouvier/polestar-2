"""Check measured passages, fastener seats and lap ordering on the decoded meshes.
All dimensions refer to the reconstructed geometry only. Angles index from +X to +Z.
"""

from pathlib import Path
from functools import lru_cache
import argparse
import csv
import json
import numpy as np
import p2_geometry as geo


def lookup(k):
    return new[k]


def bounds(m):
    return np.r_[m.vertices.min(0), m.vertices.max(0)]


@lru_cache(None)
def mat(k):
    return lookup(k).solid()


joints = []
lands = []
counts = 0


def axial(k, o, d, lo, hi):
    global counts
    counts += 1
    return sorted(float((np.array(i.position) - o) @ d) for i in mat(k).ray_cast(o + lo * d, o + hi * d))


def one(k, o, d, lo, hi):
    h = axial(k, o, d, lo, hi)
    assert len(h) == 2 and h[1] > h[0], (k, h, o, d, lo, hi)
    return np.array(h)


def bore(who, k, o, d, lo, hi, r, step=0.095):
    u = np.cross(d, [0, 0, 1]) if abs(d[2]) < 0.9 else np.cross(d, [0, 1, 0])
    u /= np.linalg.norm(u)
    v = np.cross(d, u)
    readings = []
    for a in (np.arange(24) + 0.372) * np.pi / 12.0:
        p = u * np.cos(a) + v * np.sin(a)
        miss = axial(k, o + p * (r - step), d, lo, hi)
        assert not miss, (k, o, r - step, miss)
        readings.append(one(k, o + p * (r + step), d, lo, hi))
    readings = np.array(readings)
    joints.append(
        [
            who,
            k,
            *o,
            *d,
            r - step,
            r + step,
            readings[:, 0].min(),
            readings[:, 1].max(),
            np.ptp(readings, axis=1).min(),
            np.ptp(readings, axis=1).max(),
        ]
    )
    return readings


def lap(label, x, y):
    d = x[0] - y[1]
    assert 0.03 < d < (6.6 if " felt " in label else 3.5), (label, x, y, d)
    lands.append([label, *x, *y, d])


def capture(side, fore, index, angle, drop):
    ax = 860 if fore else 3595
    c, s = np.cos(np.deg2rad(angle)), np.sin(np.deg2rad(angle))
    d = np.array([c, 0.0, s])
    out = np.array([0.0, 1.0 if side == "r" else -1.0, 0.0])
    h = np.cross(out, d)
    family = "front" if fore else "rear"
    host = "wheel-wells-" + family + "-liner-" + side
    edge = "wheel-wells-" + family + "-liner-edge-" + str(index) + "-"
    driven = angle > 130 if fore else angle < 60
    keeper = edge + "keeper-" + side
    collar = edge + "collar-" + side
    pin = edge + ("screw-" if driven else "pin-") + side
    lip = "cladding-" + family + "-wheel-flare-" + side
    # The lower front liner keeper captures the returned end of the chin.
    if fore and index == 1:
        lip = "cladding-lower-front-lip"
    # Infer origin at the drive pin's lower end. Verify both the working
    # radius and the shaft direction against the independent fixture.
    xyz = lookup(pin).vertices
    v = xyz @ d
    if driven:
        o = xyz[v >= v.max() - 0.0005].mean(0) - d * 13.80
    else:
        o = xyz[v <= v.min() + 0.0005].mean(0) + d * 2.56
    ct = np.array([ax, 0.0, 345.0 - drop])
    assert abs((o - ct) @ h) < 0.003
    assert (
        abs(
            (o - ct) @ d
            - (
                389
                if fore
                else 389
                - 5 * np.clip((c - 0.75) / 0.25, 0, 1) ** 2 * (3 - 2 * np.clip((c - 0.75) / 0.25, 0, 1))
            )
        )
        < 0.003
    )
    shaft = one(pin, o, d, -6, 17)
    assert np.allclose(shaft, (-3.10, 13.80) if driven else (-2.56, 10.72), atol=0.002), (pin, shaft)
    if driven:
        head = one(pin, o + 4.0 * out, d, -6, 17)
        assert abs(head[0] + 5.2) < 0.003 and abs(head[1] + 1.70) < 0.003
    felt = bore(pin, host, o, d, -5, 12, 4.16)
    land = bore(pin, keeper, o, d, 3, 11, 4.07)
    bore(pin, collar, o, d, -3, 15.0, 2.94 if driven else 2.23)
    assert (felt[:, 1] < land[:, 0]).all()
    for u in (out, -out):
        shank = one(pin, o + d * 1, u, -5, 5.0)
        sleeve = one(collar, o + d * 1, u, 0, 5.0)
        assert abs(shank[1] - (2.71 if driven else 2.03)) < 0.011
        assert abs(sleeve[0] - (2.94 if driven else 2.23)) < 0.020 and 3.79 < sleeve[1] < 3.83
        barb = one(collar, o + d * 7.82, u, 0, 6.0)
        assert barb[1] > 4.39 and shaft[-1] > 7.82 and land[:, 1].max() < 7.82
    if not fore and angle < 9:
        # The last two operate on the valance, below the outer arch.
        # Sample the opposing spring leaves 3.5 mm behind its tip.
        wall = "cladding-lower-rear-valance"
        centre = o + (4003.0 - o[0]) * d / d[0]
        for off in (-5.0, 0.0, 5.0):
            p = centre + h * off
            trim = one(wall, p, out, 18.0, 54.0)
            clip = one(keeper, p, out, 18.0, 54.0)
            if off:
                lap(keeper + " valance inboard " + str(off), trim, clip)
            else:
                lap(keeper + " valance outboard", clip, trim)
        return
    # The spine rides above the return. Two split leaves go between the
    # return and the liner. Test all three at the same transverse depth.
    o += out * 15.85
    for off in (-5.0, 0.0, 5.0):
        v = o + h * off
        frame = one(lip, v, d, 6.0, 22.0)
        leaf = one(keeper, v, d, 6.0, 22.0)
        pad = one(host, v, d, -3.0, 12.0)
        if off:
            lap(keeper + " outer tine " + str(off), frame, leaf)
            lap(keeper + " felt " + str(off), leaf, pad)
        else:
            lap(keeper + " bridge", leaf, frame)


def abutment(side, idx, x, z):
    sign = 1.0 if side == "r" else -1.0
    o = np.array([x, 0.0, z])
    d = np.array([0.0, sign, 0.0])
    s = "wheel-wells-front-liner-abutment-" + str(idx) + "-"
    post = s + "post-" + side
    nut = s + "nut-" + side
    rail = "end-supports-front-side-member-" + side
    rod = one(post, o, d, 515, 580)
    ferrule = bore(post, s + "ferrule-" + side, o, d, 518, 566, 3.41)
    wall = bore(post, "wheel-wells-front-liner-" + side, o, d, 532, 570, 4.09)
    seat = bore(post, nut, o, d, 536, 573, 3.37)
    assert (
        (wall[:, 1] < seat[:, 0]).all()
        and (wall[:, 0] > ferrule[:, 1]).all()
        and rod[1] > seat[:, 1].max()
    )
    gap = mat(post).min_gap(mat(rail), 3)
    assert 0.07 < gap < 0.9
    gaps[post] = gap


def blade(side, fore, idx):
    key = "front" if fore else "rear"
    dir = np.array([-1.0, 0.0, 0.0])
    label = "wheel-wells-" + key + "-deflector-" + str(idx)
    plug = label + "-retainer-" + side
    screw = label + "-screw-" + side
    ext = bounds(lookup(screw))
    o = 0.5 * (ext[:3] + ext[3:])
    o[0] = ext[3] - 3.5
    latch = "wheel-wells-" + key + "-air-deflector-" + side
    inn = "wheel-wells-" + key + "-liner-" + side
    r = 3.75 if fore else 4.05
    a = bore(screw, latch, o, dir, -8, 14.0, r)
    b = bore(screw, inn, o, dir, -8, 14.0, r)
    i, j = (b, a) if fore else (a, b)
    assert np.all(i[:, 1] < j[:, 0])
    bore(screw, plug, o, dir, 0.0, 21.0, 2.94)
    screwZ = one(screw, o, dir, -8.0, 19.0)
    assert abs(screwZ[-1] - 15.5) < 0.01
    assert 0.12 < mat(screw).min_gap(mat(plug), 1) < 0.45
    if not fore:
        if idx == 1:
            shoe = bore(screw, "wheel-wells-rear-deflector-shelf-" + side, o, dir, 0.0, 15.0, 4.14)
            assert np.all(shoe[:, 0] > j[:, 1]) and np.all(shoe[:, 1] < screwZ[-1])
        else:
            rocker = bore(screw, "cladding-lower-sill-" + side, o, dir, 10.0, 17.0, 5.50)
            assert np.all(rocker[:, 0] > j[:, 1]) and np.all(rocker[:, 1] < screwZ[-1])
            assert bounds(lookup(plug))[0] < 3193.0
            assert 0.12 < mat(plug).min_gap(mat("cladding-lower-sill-" + side), 0.5) < 0.44


def shelf(side):
    d = np.array([0.0, 0.0, 1.0])
    key = "wheel-wells-rear-deflector-shelf-" + side
    for y in (724.0, 789.0):
        x = 3207.82 - 0.032 * (y - 729.0) - 14.14
        o = np.array([x, y if side == "r" else -y, 0.0])
        pad = axial("wheel-wells-rear-air-deflector-" + side, o, d, 176.0, 201.0)
        tongue = one(key, o, d, 180.0, 191.0 if y == 724.0 else 197.0)
        assert len(pad) == 4, pad
        lap(key + " lower " + str(y), tongue, pad[:2])
        lap(key + " upper " + str(y), pad[2:], tongue)
    for y in (642.0, 672.0, 724.0, 759.0):
        o = np.array([441.5, y if side == "r" else -y, 0.0])
        deck = one("underbody-front-splash-shield", o, d, 155.0, 192.0)
        step = one("wheel-wells-front-air-deflector-" + side, o, d, 159.0, 194.0)
        assert deck[1] + 0.1 < step[0] < deck[1] + 6
        lands.append(["Front splash lap " + side + " " + str(y), *step, *deck, step[0] - deck[1]])


def flap(side):
    # Inspect the nearby liner, its edge attachments and the rear air
    # deflector in isolation. The installed fasteners are intentionally
    # excluded. Translations are probes, not a disassembly prescription.
    key = "wheel-wells-rear-liner-access-flap-" + side
    peers = [
        k
        for k in new
        if k.startswith("wheel-wells-rear-")
        and k.endswith("-" + side)
        and ("-deflector-" in k or "-liner-edge-" in k or k == "wheel-wells-rear-liner-" + side)
    ]
    assert len(peers) == 43, peers
    result = {}
    for label, d in [("down", (0, 0, -1)), ("outboard", (0, 1 if side == "r" else -1, 0))]:
        steps = []
        for i in range(25):
            piece = mat(key).translate(np.multiply(d, i))
            gap, nearest = min((piece.min_gap(mat(k), 2.0), k) for k in peers)
            hit = gap < 1.0e-4 and any(geo.common(piece, mat(k)) for k in peers)
            steps.append(
                {
                    "step_mm": i,
                    "nearest": nearest if gap < 2 else None,
                    "gap_capped_at_2_mm": gap,
                    "overlap": bool(hit),
                }
            )
            if label == "down":
                assert not hit and gap > 1.2, (label, side, i, gap)
            if hit:
                break
        if label == "outboard":
            assert steps[-1]["overlap"] and steps[-1]["step_mm"] > 1
        result[label] = steps
    return result


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run this check with Python assertions enabled")
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("root", type=Path)
    root = args.parse_args().root
    out = root / "reports"
    out.mkdir(exist_ok=True)
    new = {
        p.id: p
        for p in geo.glb(root / "vehicle.glb")
        if p.id.startswith(("wheel-wells-", "cladding-", "end-supports-", "underbody-"))
    }
    gaps = {}
    for side in "rl":
        for fore, angles in [
            (True, [180, 178, 165, 152, 139, 124, 107, 89, 72, 54, 36, 19, 6]),
            (False, [167, 148, 128, 108, 88, 71, 56, 43, 31, 18, 6.8, 0]),
        ]:
            for i, a in enumerate(angles):
                capture(side, fore, i + 1, a, 29 if a == 180 else 22 if a == 0 else 0)
            for i in (1, 2):
                blade(side, fore, i)
        abutment(side, 1, 623.0, 467.0)
        abutment(side, 2, 693.0, 502.0)
        shelf(side)
    for file, labels, rows in [
        (
            "bores",
            [
                "joint",
                "target",
                "x",
                "y",
                "z",
                "dx",
                "dy",
                "dz",
                "miss_mm",
                "hit_mm",
                "first",
                "last",
                "min_wall",
                "max_wall",
            ],
            joints,
        ),
        ("lands", ["sample", "upper_a", "upper_b", "lower_a", "lower_b", "gap_mm"], lands),
    ]:
        with (out / ("liner-" + file + ".csv")).open("w", newline="") as f:
            w = csv.writer(f)
            w.writerow(labels)
            w.writerows(rows)
    assert (len(joints), len(lands), counts) == (190, 258, 9966)
    summary = dict(
        vehicle_sha256=geo.sha256(root / "vehicle.glb"),
        fit_verified=False,
        bore_pairs=len(joints),
        lap_tests=len(lands),
        rays=counts,
        post_to_member_mm=gaps,
        rear_flap_probes={s: flap(s) for s in "lr"},
        limits="Rigid model only. Flap probes include 43 pieces per side and omit the wheel, service hardware and surrounding car. No removal or motion prediction.",
    )
    (out / "liner-check.json").write_text(json.dumps(summary, indent=2) + "\n")
    print(
        len(joints),
        "ring pairs,",
        len(lands),
        "overlap tests,",
        counts,
        "rays, minimum post distance",
        min(gaps.values()),
    )
