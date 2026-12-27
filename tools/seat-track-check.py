"""Independent readback of the seat mechanisms from the installed GLB.

All coordinates and gauge sizes describe this reconstruction in mm. A
clear model passage does not establish the location or size of a real one.
"""
import argparse
import json
from pathlib import Path

import manifold3d as man
import numpy as np

import p2_geometry as geo
from p2_geometry import require

X, Y, Z = np.eye(3)


def gauge(p, along, lo, hi, radius):
    u = X if abs(along[0]) < .5 else Z
    return man.Manifold.cylinder(hi-lo, radius, radius, 64).transform(
        np.column_stack([u, np.cross(along, u), along, p + along*lo]))


def bore(host, name, p, along, lo, hi, radius, ring, pin):
    tool = gauge(p, along, lo, hi, radius)
    require((host ^ tool).is_empty(), "Blocked bore in " + name)
    u = X if abs(along[0]) < .5 else Z
    v = np.cross(along, u)
    for a in np.arange(32)*np.pi/16 + .071:
        q = p + ring*(u*np.cos(a)+v*np.sin(a))
        walls = host.ray_cast(q+lo*along, q+hi*along)
        require(len(walls) >= 2, "Incomplete ring " + name + " at " + str(q))
    gap = pin.min_gap(host, 3.)
    require(.09 < gap < 2., f"Pin position {name}, {p}, gap {gap}")
    require(len(pin.ray_cast(p + lo*along + u*.16, p + hi*along + u*.16)) >= 1
            or not (pin ^ tool).is_empty(), "Missing pin " + name)
    return dict(host=name, free_radius_mm=radius, land_radius_mm=ring, pin_gap_mm=gap, samples=32)


def headrest(part, side):
    """The cap seats over a collar and a longer post on each raked line."""
    face = part("head-restraint", True)
    back = part("head-restraint-back", True)
    stitch = part("head-restraint-stitch", True)
    fell = part("head-restraint-fell", True)
    require(max(abs(o.bounding_box()[5] - 1300.) for o in (face, back)) < .01, "Front cushion crown")
    for a, b in ((face, back), (face, stitch), (face, fell), (stitch, fell)):
        require(.05 < a.min_gap(b, 5.) < 4., "Front cushion seam or parting")

    slope = .219 * X + Z
    scale = np.linalg.norm(slope)
    sockets = []
    for label, y in (("inner", 328.), ("outer", 430.)):
        post = part(label+"-head-restraint-stay", True)
        collar = part(label+"-restraint-collar", True)
        origin = np.array([2389.5505, y if side == "r" else -y, 1050.5])
        # Horizontal slices of sheared cylinders are circles. Test both
        # sides of each annulus at more than one height along the line.
        def ring(host, z, radius, index=0):
            centre = origin + (z-origin[2])*slope
            for angle in .017 + np.arange(32)*np.pi/16:
                tip = centre + 15.*(X*np.cos(angle) + Y*np.sin(angle))
                hits = host.ray_cast(centre, tip)
                require(len(hits) > index and abs(15.*hits[index].distance-radius) < .045,
                        (side, label, z, radius, "Off-axis or missing headrest ring"))

        for z, name, radius in ((935., "restraint-lower-bridge", 8.3),
                                (960., "restraint-upper-bridge", 8.3),
                                (1043., "crown-bridge", 8.4), (1052., "", 12.76)):
            ring(part(name, True) if name else back, z, radius)
            ring(collar, z, 5.88)
            ring(collar, z, 7.75 if name else 11.9, 1)
            ring(post, z, 5.27)
        for z in (1056., 1085.):
            ring(back, z, 6.25)
            ring(post, z, 5.27)

        def stop(host, offset):
            p = origin + offset*Y
            hits = host.ray_cast(p - 8.*slope, p + 42.*slope)
            require(len(hits) == 1, (side, label, "Expected one stop in blind pocket"))
            return (hits[0].position[2] - p[2])*scale

        collar_stop, post_stop = stop(back, 9.), stop(back, .2)
        end_gaps = [collar_stop-stop(collar, 7.), post_stop-stop(post, .2)]
        require(abs(collar_stop - 4.6*scale) < .01 and abs(post_stop - 36.8*scale) < .01
                and min(end_gaps) > 1. and max(end_gaps) < 1.4, "Headrest socket depth")
        require(min(post.min_gap(collar, 2.), post.min_gap(back, 2.), collar.min_gap(back, 2.)) > .5,
                "Headrest mount contact")
        sockets.append(dict(side=side, location=label, origin_mm=origin.tolist(), axis=(slope/scale).tolist(),
                            collar_depth_mm=collar_stop, post_depth_mm=post_stop, end_gaps_mm=end_gaps))
    return sockets


def check(path, keys):
    db = {obj.id: obj for obj in geo.glb(path) if obj.id.startswith("front-seats-")}
    shapes = {k: obj.solid() for k, obj in db.items()}
    doc = json.loads(keys.read_text())
    rows, extensions, sockets = [], [], []
    for side in ("r", "l"):
        sign = 1. if side == "r" else -1.
        control = "front-seat-"+side
        poses = doc["tracks"][control]
        travel = np.linspace(0., 216., 101)
        require(np.allclose([row["mm"] for row in poses], travel[:, None]*X, atol=1.e-8, rtol=0.)
                and all(row["q"] == [0., 0., 0., 1.] for row in poses), "Unexpected rail path")
        def part(label, moving=False):
            idx = f"front-seats-{label}-{side}"
            require(db[idx].track == (control if moving else ""), "Wrong motion assignment " + idx)
            return shapes[idx]
        sockets.extend(headrest(part, side))
        child = "thigh-"+side
        require(doc["channels"][child]["parent"] == control, "Extension lost its front seat")
        required = {"cushion", "cushion-core", "cushion-apron", "pull", "catch", "carrier", "inner-blade", "outer-blade"}
        require({obj.id for obj in db.values() if obj.track == child}
                == {f"front-seats-thigh-{name}-{side}" for name in required}, "Extension part membership")
        curve = doc["tracks"][child]
        stroke = np.linspace(0., -48., 101)
        require(np.allclose([k["mm"] for k in curve], stroke[:, None]*X, atol=1.e-8, rtol=0.)
                and all(k["q"] == [0., 0., 0., 1.] for k in curve), "Unexpected pad stroke")
        for name, mid in (("inner", 330.), ("outer", 428.)):
            blade = shapes[f"front-seats-thigh-{name}-blade-{side}"]
            guide = part(name+"-extension-guide", True)
            lo, hi = guide.bounding_box()[::3]
            start, end = blade.bounding_box()[::3]
            lengths = np.minimum(end+stroke, hi)-np.maximum(start+stroke, lo)
            gaps = []
            for amount, length in zip(stroke, lengths):
                x = max(start+amount, lo)+.51*length
                p = np.array([x, sign*mid, 424.7])
                slide = blade.translate(amount*X)
                # Cross both guide walls and a single central blade. The
                # plate underneath closes the section on the bottom only.
                for shape, count in ((guide, 4), (slide, 2)):
                    require(len(shape.ray_cast(p-17.*Y, p+17.*Y)) == count, "Extension wall count")
                require(len(guide.ray_cast(p-14.*Z, p+14.*Z)) == 2, "Extension guide base")
                gaps.append(guide.min_gap(slide, 3.))
            require(min(lengths)>115. and 1.30<min(gaps)<1.6, "Thigh support engagement")
            extensions.append(dict(side=side, blade=name, y_mm=sign*mid, samples=len(curve),
                                   min_overlap_x_mm=float(min(lengths)), min_gap_mm=min(gaps)))
        for label, y in (("inner", 174.), ("outer", 584.)):
            def rail(name, moving=False):
                return part(label+"-"+name, moving)
            slide = rail("slide")
            runner = rail("runner", True)
            rod = rail("travel-spindle")
            gear = rail("travel-gear", True)
            def p(x, z=0.):
                return np.array([float(x), sign*y, z])
            # Search through the flat underside, away from the end fasteners.
            offset = sign*.017*Y
            runs = []
            for x in np.arange(1866., 2168., .25):
                exposed = not slide.ray_cast(p(x,347.)+offset, p(x,352.)+offset)
                if exposed:
                    if not runs or x-runs[-1][-1] > .26:
                        runs.append([])
                    runs[-1].append(x)
            centers = np.array([np.mean(a) for a in runs])
            widths = np.array([.25*len(a) for a in runs])
            require(len(centers) == 15 and np.max(abs(np.diff(centers)-20.1)) < .3
                    and np.max(abs(widths-14.6)) < .3, f"Slot train {label} {side} {runs[:1]}")
            mounts, lands, lifts = [], [], []
            for x, end in ((1815., "leading"), (2241., "aft")):
                bolt = rail(end+"-track-screw")
                require((bolt ^ gauge(p(x), Z, 349.5, 356., 3.85)).is_empty(), "Socket is blind")
                checks = []
                for name, host, rad, rim in (
                    ("nut", rail(end+"-seat-nut"), 5.78, 7.4),
                    ("bridge", part(end+"-seat-floor-bridge"), 6.6, 8.3),
                    ("shoe", rail(end+"-seat-shoe"), 6.49, 12.5),
                    ("rail", slide, 10.7, 13.45)
                ):
                    checks.append(bore(host, name, p(x), Z, 324., 356., rad, rim, bolt))
                mounts.append(dict(x_mm=x, bores=checks))
            for x, end in ((1837., "front"), (2218., "rear")):
                lands.append(bore(rail(end+"-spindle-eye"), end, p(x,363.), X, -9., 9., 3.7, 4.32, rod))
            lands.append(bore(gear, "drive nut", p(1978.,363.), X, -15., 15., 3.7, 4.29, rod))
            for x, end in ((1898., "front"), (2169., "rear")):
                stud = rail(end+"-lift-pin", True)
                for tag, host in (("ear", rail(end+"-lift-ear", True)), ("link", rail("lift-rail", True)),
                                  ("tube", part(("front" if end=="front" else "back")+"-lift-tube", True))):
                    reach = 432. if tag == "tube" else 36.
                    lifts.append(bore(host, end+" "+tag, p(x,393.), Y, -reach, reach, 7.45, 8.9, stud))
            cable = rail("travel-cable", True)
            lifts.append(bore(gear, "transverse drive", p(1978.,389.), Y, -11., 11., 4.5, 6.3, cable))
            engagement, gaps = [], []
            lo, hi = (slide.bounding_box()[k] for k in (0,3))
            a, b = (runner.bounding_box()[k] for k in (0,3))
            for d in travel:
                engagement.append(min(hi,b+d)-max(lo,a+d))
                gaps.append(gear.translate(d*X).min_gap(rod, 2.))
            require(min(engagement)>199. and min(gaps)>.45, "Seat drive alignment")
            rows.append(dict(side=side, position=label, y_mm=sign*y, slot_centers_mm=centers.tolist(),
                             mounts=mounts, spindle_bores=lands, lift_and_drive_bores=lifts,
                             states=len(poses), min_runner_engagement_mm=min(engagement),
                             min_gear_to_spindle_gap_mm=min(gaps)))
    return dict(fit_verified=False, glb_sha256=geo.sha256(path), motion_sha256=geo.sha256(keys),
                scope="Model passages, sampled lands and trial travel only", tracks=rows, thigh_guides=extensions,
                headrest_sockets=sockets, slots=sum(len(r["slot_centers_mm"]) for r in rows),
                bores=sum(len(r["spindle_bores"])+len(r["lift_and_drive_bores"])+
                          sum(len(m["bores"]) for m in r["mounts"]) for r in rows))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("root", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    result = check(args.root/"vehicle.glb", args.root/"reports"/"motion.json")
    out = args.out or args.root/"reports"/"seat-track-check.json"
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2, allow_nan=False)+"\n")
    print(result["slots"], "rail slots and", result["bores"], "mount, lift and drive bores passed")
