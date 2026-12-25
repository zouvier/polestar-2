"""Check closed stacks, plate engagement, head access and rolling capture.

All inputs are decoded assembled meshes and the published C++ motion keys.
The conditional sweep estimate applies only to the model fork and loop.
"""
import argparse
from functools import cache
from itertools import product
import json
from pathlib import Path
import runpy

import manifold3d as man
import numpy as np
from scipy.spatial.transform import Rotation
from p2_geometry import glb, common, require, sha256

JOINTS = {"upper": (19.6, 36.5), "inner": (4.2, 33.), "outer": (23.83, 10.),
          "lower": (-4.2, -32.), "pivot": (11., 13.8), "buffer-stud": (8.6, -24.9)}


def local_frame(rear, left):
    t = np.eye(4)
    t[:3, :3] = Rotation.from_euler("y", 45. if rear else 6.6, degrees=True).as_matrix()
    t[:3, 3] = [3253., 779., 650.] if rear else [2393.0785197383752, 764., 750.]
    if left:
        t[1] *= -1
    return t


def keys(rows, ordinary):
    require(len(rows) == 351 and rows[::100] == ordinary[:4], "Release and normal tracks disagree")
    m = np.tile(np.eye(4), (351, 1, 1))
    q = np.array([p["q"] for p in rows])
    require(np.max(abs(np.linalg.norm(q, axis=1)-1.)) < 1.e-12, "Wrong release quaternion")
    m[:, :3, :3] = Rotation.from_quat(q).as_matrix()
    m[:, :3, 3] = [p["mm"] for p in rows]
    return m


def followers(doc,door):
    """The same sample drives the whole door, fork, strap, and moving guide."""
    checks=doc["checks"]
    samples={**checks["release"],**checks["release_followers"]}
    tracks={key:keys(samples[key],doc["tracks"][key]) for key in
            (door,door+"/fork",door+"/guide",door+"/strap")}
    def path(key,xyz):
        return (tracks.get(key,np.eye(4)[None])@np.r_[xyz,1.])[:,:3]
    errors=[]
    for tag in ("low","high","check-pin","guide","rotor"):
        joint=checks["joints"][door+"-"+tag]
        points=[path(joint[k],joint["point_mm"]) for k in ("a","b")]
        errors.append(np.linalg.norm(points[1]-points[0],axis=1).max())
    r=checks["sliders"][door+"-check"]
    u,v=r["from_mm"],r["to_mm"]
    travel=path(r["end"],v)-path(r["base"],u)
    axis=travel/np.linalg.norm(travel,axis=1)[:,None]
    for k in (r["base"],r["end"]):
        arm=path(k,v)-path(k,u)
        require(np.min(np.sum(axis*arm,axis=1))>0, "Reversed check strap")
        errors.append(np.linalg.norm(np.cross(axis,arm),axis=1).max())
    require(max(errors)<1.e-7,"Sub-degree mechanism opened "+door)
    return dict(samples=351,track_count=len(tracks),max_residual_mm=float(max(errors)))


def hit(part, y, z, begin=-52., end=-4.):
    return sorted(p.position[0] for p in part.ray_cast((begin, y, z), (end, y, z)))


def stacks(local, trial):
    results = {}
    for name, (y, z) in JOINTS.items():
        journal = name in ("pivot", "buffer-stud")
        if journal:
            stem = name
            stack = ["reaction-plate", "fork" if name == "pivot" else "buffer", "fascia"]
            inner, outer, metal = 3.22, 3.75, 2.78
        else:
            stem = name+"-screw"
            stack = [name+"-anchor", "case", "receiver", name+"-backing-seat", "door",
                     name+"-face-seat", "reaction-plate", name+"-bush", "fascia", "apron"]
            inner, outer, metal = 2.69, 3.54, 2.35
        steps, walls, ends = [], [], []
        for a in np.arange(24)*np.pi/12+.037:
            def axis(k, r):
                return hit(local[k], y+np.cos(a)*r, z+np.sin(a)*r)
            shaft = axis(stem, metal)
            require(len(shaft) == 2, f"Interrupted shaft {stem}")
            start = shaft[0]
            for layer in stack:
                require(not axis(layer, inner), f"Blocked axis {stem}, {layer}")
                interval = axis(layer, outer)
                require(len(interval) == 2, f"Missing bearing land {stem}, {layer}")
                lo, hi = interval
                require(start < lo < hi < shaft[1], f"Layer order {stem}, {layer}")
                walls.append(hi-lo)
                steps.append(lo-start)
                start = hi
            ends.append(shaft[1]-start)
        r = dict(layers=stack, directions=24, wall_min_mm=min(walls),
                 gap_min_mm=min(steps), shank_end_min_mm=min(ends))
        if not journal:
            probe = man.Manifold.cylinder(70., 4., 4., 48).rotate((0, 90, 0))
            probe = probe.translate((local[stem].bounding_box()[3]+.2, y, z))
            r["access_capped_4mm"] = trial(probe, stem)
        results[name] = r
    return results


def collars(loop, plate):
    gap = loop.min_gap(plate, 1.)
    require(.245 < gap < .29 and common(loop, plate) is None, "Striker wire fit")
    depths = []
    for leg in [-11., 11.]:
        for a in np.arange(36)*np.pi/18.+.037:
            def ray(p, radius):
                return hit(p, leg+radius*np.cos(a), radius*np.sin(a), -14., 1.)
            tip = ray(loop, 3.39)
            require(len(tip) == 1 and abs(tip[0]+5.65) < .001, f"Shortened leg {leg}")
            ridge = ray(plate, 3.78)
            require(not ray(loop, 3.78) and len(ridge) == 2 and abs(ridge[0]+5.) < .001,
                    f"Bad lip {leg}")
            wall = ray(plate, 4.5)
            require(len(wall) == 2 and wall[0] < tip[0]-2., f"No collar at {leg}")
            depths.append(tip[0]-wall[0])
    return dict(probes=len(depths), wire_plate_gap_mm=gap, insertion_min_mm=min(depths))


def capture(t, rear, side, body, rotor, jaw, loop):
    sign = -1 if side == "l" else 1
    angle = np.r_[np.arange(351)*.01, np.arange(4, len(body)-347)]
    hinge = np.array([2491., 852., 650.] if rear else [1424., 842., 650.])
    axis = np.array([89.8, 17., 1000.] if rear else [62., 14., 1000.])
    hinge[1] *= sign
    axis[1] *= sign
    axis *= sign/np.linalg.norm(axis)
    r = Rotation.from_rotvec(np.radians(angle)[:, None]*axis).as_matrix()
    require(np.max(abs(r-body[:, :3, :3])) < 1.e-10 and
            np.max(abs((body @ np.r_[hinge, 1.])[:, :3]-hinge)) < 1.e-6, "Door axis")
    rel = np.linalg.inv(body) @ rotor
    pin = t @ [0., 11., 13.8, 1.]
    leg = t @ [-20.65, 11., 0., 1.]
    yz = -(np.linalg.inv(body) @ leg-pin)[:, :3] @ t[:3, 1:3]
    alpha = np.arctan2(*yz.T)
    roll = np.clip(np.degrees(alpha), 0., 61.)
    # Check full rotation matrices and both ends of the actual journal, not
    # just the unsigned magnitude of the fork angle.
    expected = Rotation.from_rotvec(-sign*np.radians(roll)[:, None]*t[:3, 0]).as_matrix()
    residual = max(np.max(abs(rel @ p-p)) for p in [pin-10*t[:, 0], pin-24*t[:, 0]])
    require(residual < 1.e-7 and np.max(abs(rel[:, :3, :3]-expected)) < 1.e-10 and
            np.min(np.diff(roll)) > -1.e-9 and roll[-1] == 61., "Wrong axis or release angle")
    wire, fork = loop.solid(), jaw.solid()
    held = common(fork.transform(body[25, :3]), wire)
    require(held and held["volume_mm3"] > 1., "Lost physical capture with fork locked")
    samples = np.array([fork.transform(m[:3]).min_gap(wire, 10.) for m in rotor])
    require(samples.min() > .10 and samples[25] > .15 and
            common(fork.transform(rotor[25, :3]), wire) is None, "Fork strikes the leg")
    # Work in door coordinates. Over the half-interval to a nearer sample,
    # any leg displacement projects into a disk in the fork plane. The
    # tangent to that disk bounds the change in the clamped fork angle.
    # Subtract the travel of both surfaces from endpoint gaps, and 1 micron
    # for rounding. This depends on the law above and numerical mesh gaps.
    h = np.deg2rad(np.diff(angle))*.5
    travel = np.linalg.norm(leg[:3]-hinge)*h
    def adjacent(v):
        return np.minimum(v[:-1], v[1:])
    require(np.all(adjacent(yz[:, 1]) > travel), "Projection crosses branch cut")
    delta = np.arcsin(travel/adjacent(np.linalg.norm(yz, axis=1)))
    parked = adjacent(alpha)-delta >= np.deg2rad(61.)
    radial = np.linalg.norm((jaw.vertices-pin[:3]) @ t[:3, 1:3], axis=1).max()
    wire_radius = np.linalg.norm(loop.vertices-hinge, axis=1).max()
    bound = adjacent(samples)-radial*np.where(parked, 0., delta)-wire_radius*h-.001
    require(parked[350:].all() and bound.min() > 0., "Unresolved interval near wire")
    return dict(samples=len(samples), closed_gap_mm=samples[0], held_at_quarter_deg_mm3=held["volume_mm3"],
                released_at_quarter_deg_mm=samples[25], first_stop_deg=angle[np.where(roll == 61.)[0][0]],
                max_axis_error_mm=residual, min_sampled_gap_mm=samples.min(),
                conditional_min_mm=bound.min(), limiting_interval_deg=angle[bound.argmin():bound.argmin()+2].tolist())


def inspection(file, doc):
    by_id = {p.id: p for p in glb(file)}
    transform = runpy.run_path(str(Path(__file__).with_name("motion-check.py")))
    poses = transform["read_keys"](doc)
    transform["linkage"](doc, poses)
    release = doc["checks"]["release"]
    require(len(release) == 8, "Expected fork and door release keys for all four doors")
    bb = np.array([np.r_[p.vertices.min(0), p.vertices.max(0)] for p in by_id.values()])
    centres = np.c_[.5*(bb[:, :3]+bb[:, 3:]), np.ones(len(bb))]
    extents = .5*(bb[:, 3:]-bb[:, :3])
    names = np.array(list(by_id))
    result = {}

    @cache
    def solid(key):
        return by_id[key].solid()

    for location, side in product(("front", "rear"), "rl"):
        rear = location == "rear"
        door = location+"-door-"+side
        rotor = door+"/fork"
        t = local_frame(rear, side == "l")
        inv = np.linalg.inv(t)
        prefix = "door-hardware-"+location+"-door-latch-"
        window = door.replace("-door-", "-window-")
        loop = "pillar-hardware-"+location+"-striker-loop-"+side
        plate = loop.replace("-loop-", "-plate-")
        host = "door-structure-"+location+"-door-inner-pressing-"+side
        jaw = prefix+"fork-"+side

        def swept(k):
            return np.concatenate([keys(release[k], doc["tracks"][k]), poses[k][4:]])

        def local_part(k):
            return solid(k).transform(inv[:3])

        local = {k[len(prefix):-2]: local_part(k) for k in by_id
                 if k.startswith(prefix) and k.endswith("-"+side)}
        require(len(local) == 34 and by_id[jaw].track == rotor and by_id[host].track == door and
                not by_id[loop].track and not by_id[plate].track, f"Wrong latch grouping {door}")
        local["door"] = local_part(host)
        access = []
        for w in (0, -1):
            def pose(track):
                if track == door or track.startswith(door+"/"):
                    return poses[track][-1]
                if track == window:
                    return poses[door][-1] @ poses[window][w]
                return np.eye(4)
            matrices = np.array([pose(p.track)[:3] for p in by_id.values()])
            mid = np.einsum("ijk,ik->ij", matrices, centres)
            delta = np.einsum("ijk,ik->ij", abs(matrices[:, :, :3]), extents)
            access.append((matrices, mid-delta, mid+delta))

        def trial(probe, name):
            probe = probe.transform((poses[door][-1] @ t)[:3])
            bounds = np.array(probe.bounding_box())
            data = []
            for matrices, lo, hi in access:
                close = (lo <= bounds[3:]+4.).all(1) & (hi >= bounds[:3]-4.).all(1)
                minimum = 4.
                for i in np.where(close)[0]:
                    if names[i] == prefix+name+"-"+side:
                        continue
                    neighbor = solid(names[i]).transform(matrices[i])
                    gap = probe.min_gap(neighbor, 4.)
                    require(gap > .03 and common(probe, neighbor) is None,
                            f"Head access blocked {name} vs {names[i]}")
                    minimum = min(gap, minimum)
                data.append(minimum)
            return data

        row = dict(followers=followers(doc,door), stacks=stacks(local, trial), feet=collars(local_part(loop), local_part(plate)),
                   release=capture(t, rear, side, swept(door), swept(rotor), by_id[jaw], by_id[loop]))
        result[door] = row
        print(door, "conditional fork to wire minimum mm", round(row["release"]["conditional_min_mm"], 6))
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--keys", type=Path)
    args = parser.parse_args()
    vehicle = args.root/"vehicle.glb"
    motion = args.keys or args.root/"reports/motion.json"
    rows = inspection(vehicle, json.loads(motion.read_text()))
    output = dict(fit_verified=False, geometry_sha256=sha256(vehicle), motion_sha256=sha256(motion),
                  scope="Model stacks and capture only. No latch safety, load or production fit claim.", doors=rows)
    (args.root/"reports/door-latch-check.json").write_text(json.dumps(output, indent=2)+"\n")
