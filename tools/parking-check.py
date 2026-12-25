"""Check the six rear sensor stacks, loom and reflector seats from the emitted GLB."""
import argparse
import json
from pathlib import Path

import numpy as np

from p2_geometry import glb, require, sha256


def unit(v):
    return np.array(v, float)/np.linalg.norm(v)


def ray(solid, start, end):
    return np.array([hit.distance for hit in solid.ray_cast(start, end)])*np.linalg.norm(end-start)


def inspect(root):
    file = root/"vehicle.glb"
    models = {m.id: m for m in glb(file) if m.id.startswith(
        ("rear-bumper-", "panels-rear-bumper-cover", "cladding-lower-rear-valance",
         "end-supports-rear-reinforcement"))}
    bodies = {k: v.solid() for k, v in models.items()}
    low = bodies["cladding-lower-rear-valance"]
    high = bodies["panels-rear-bumper-cover"]
    beam = bodies.get("end-supports-rear-reinforcement")
    rows, ref, harness = [], [], []

    for side, sign in (("l", -1.), ("r", 1.)):
        def trim(name):
            return bodies["rear-bumper-"+name+"-"+side]

        branch = trim("rear-harness-branch-sleeve")
        lead = trim("rear-parking-harness")
        flank = trim("rear-side-harness")
        for k, cable in [("lower", lead), ("flank", flank)]:
            near = branch.min_gap(cable, 5.)
            require(.03 < near < 1., ("loom", side, k, near))
            harness.append(dict(side=side, arm=k, branch_gap_mm=near))
        for which, direction, guess in [
            ("inboard", [.998, .072, -.02], [4567., 312., 390.]),
            ("outboard", [.903, .43, -.05], [4532., 571., 386.]),
            ("flank", [.366, .927, -.07], [4084., 849., 536.]),
        ]:
            n = unit(direction)*[1., sign, 1.]
            u = unit(np.cross([0., 0., 1.], n))
            v = np.cross(n, u)
            upper = which == "flank"
            if upper:
                u, v = -v*sign, u*sign
            skin = high if upper else low
            tag = "rear-"+which+"-sensor-"
            basis = np.column_stack([u, v, n])
            p = models["rear-bumper-"+tag+"face-"+side].vertices@basis
            pt = (p.max(axis=0)+p.min(axis=0))*.5
            pt[2] = p[:, 2].max()-1.28
            centre = basis@pt
            require(np.linalg.norm(centre-np.array(guess)*[1., sign, 1.]) < 2., (side, which, centre))

            def sensor(s):
                return trim(tag+s)

            def hits(s, x, y, lo=-18., hi=10.):
                origin = centre+x*u+y*v
                return lo+ray(s, origin+lo*n, origin+hi*n)

            # A closed sensor face over solid uncut plastic would fail.
            for a in np.arange(32)*np.pi/16:
                x, y = np.cos(a), np.sin(a)
                require(len(hits(skin, x*10.83, y*10.83)) == 0, (side, which, a, "obstruction"))
                walls = hits(skin, x*11.15, y*11.15)
                require(len(walls) == 2 and 1.5 < walls[1]-walls[0] < 6.,
                        (side, which, a, "wall", walls))
                rim = hits(sensor("ring"), x*9.37, y*9.37)
                face = hits(sensor("face"), x*7.2, y*7.2)
                require(len(rim) == len(face) == 2 and rim[0] < -.5 < rim[1] and face[1] > 1.,
                        (side, which, a, rim, face))
            axis = hits(sensor("body"), 0., 0., -41.)
            require(len(axis) == 2 and np.allclose(axis, [-29.7, -5.25], atol=.002),
                    (side, which, axis))
            socket = sensor("plug")
            foot = sensor("sleeve")
            mount_gap = skin.min_gap(foot, 3.)
            require(.02 < mount_gap < .85, (which, "holder", mount_gap))
            pin_gaps, wire_gaps = [], []
            for i in range(1, 4):
                x = (i-2)*3.82
                pin = sensor("contact-"+str(i))
                conductor = sensor("wire-"+str(i))
                edges = hits(pin, x, -17.45, -43., -16.)
                require(len(edges) == 2 and np.allclose(edges, [-30.36, -20.5], atol=.002),
                        (side, which, i, edges))
                gap = socket.min_gap(pin, 1.)
                wire = sensor("gland").min_gap(conductor, 1.)
                require(.08 < gap < .55 and .08 < wire < .4, (side, which, gap, wire))
                pin_gaps.append(gap)
                wire_gaps.append(wire)
            loom = flank if upper else lead
            leave = loom.min_gap(sensor("gland"), 4.)
            require(.20 < leave < 1.25, (which, "wire to gland", leave))
            neighbours = [sensor(k) for k in ("body", "plug", "gland", "sleeve")]
            space = min((obj.min_gap(beam, 80.) for obj in neighbours), default=80.) if beam else None
            require(space is None or space > .1, (which, "reinforcement", space))
            rows.append(dict(side=side, location=which, centre_mm=centre.tolist(), direction=n.tolist(),
                             holder_to_skin_mm=mount_gap, pin_to_plug_mm=pin_gaps, loom_to_gland_mm=leave,
                             wire_to_gland_mm=wire_gaps, to_reinforcement_capped_at_80_mm=space))

        # At each snap window check the tongue, the hole and both shoulders.
        # Relative coordinates use the installed tab, independent of its plan curve.
        tab = trim("reflector-bezel")
        n = unit([.70, .715*sign, 0.])
        u = unit([-.715, .7*sign, 0.])
        for x, y, z in [[4519, 532, 485], [4514, 532, 523], [4483, 611, 516],
                        [4449, 663, 489], [4392, 719, 518], [4318, 763, 487]]:
            w = np.clip((y-393)/177., 0., 1.)
            p = np.array([x+18.5*w*w*(3-2*w), sign*y, float(z)])
            witnesses = []
            for dx in [-6., 0., 6.]:
                start = p+u*dx-30.*n
                end = start+60.*n
                require(len(ray(low, start, end)) == 0, ("receiver", side, x, dx))
                support = []
                for dz in [-4.55, 4.55]:
                    v = np.array([0., 0., dz])
                    edges = ray(low, start+v, end+v)
                    require(len(edges) == 2, ("shoulder", side, x, dx, edges))
                    support.append(float(edges.mean()))
                middle = np.mean(support)
                finger = ray(tab, start-15.*n, end+15.*n)-15.
                require(len(finger) >= 2 and any(a < middle < b for a, b in zip(finger[::2], finger[1::2])),
                        ("tongue", side, x, dx, finger, middle))
                witnesses.append((start+middle*n).tolist())
            ref.append(dict(side=side, tongue_axis_points_mm=witnesses))

    return dict(vehicle_sha256=sha256(file), fit_verified=False,
                scope="Static digital interfaces only. No certification of mounts, electronics or sensing zones.",
                bores=len(rows), radial_samples_per_bore=32, sensors=rows,
                reflector_windows=ref, harness=harness)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("root", type=Path)
    ap.add_argument("--out", type=Path)
    args = ap.parse_args()
    data = inspect(args.root)
    dest = args.out or args.root/"reports/parking-check.json"
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text(json.dumps(data, indent=2)+"\n")
    print(data["bores"], "sensor bores,", len(data["reflector_windows"]), "reflector windows")
