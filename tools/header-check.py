"""Check the fixed upper door frame, rivet nut study and physical access in the GLB."""
import argparse
from functools import lru_cache
import json
from pathlib import Path

import numpy as np
from scipy.spatial.transform import Rotation
from p2_geometry import common, glb, man, require, sha256

# Coordinates read at the estimated inner faces. These are regression
# witnesses only. No MY24 production axes have been measured.
PAIRS = {"front": [(2219., 598., 1367.60), (2289., 598., 1371.70)],
         "rear": [(2984., 598.6515, 1378.66), (3054., 599.2285, 1375.42)]}


def aperture(mesh, center, nominal):
    # Include both vertices and mid-edge rays of a 64-sided hole.
    radii = []
    for angle in .0063 + np.arange(128)*np.pi/64:
        ray = np.array([np.cos(angle), 0., np.sin(angle)])
        hits = mesh.ray_cast(center, center+ray*(nominal+1.))
        require(hits, f"Open ring {center} at {angle}")
        radii.append(min(float(np.dot(np.asarray(hit.position)-center, ray)) for hit in hits))
    require(nominal-.012 < min(radii) <= max(radii) < nominal+.008, (center, nominal, min(radii), max(radii)))
    return [min(radii), max(radii)]


def inspect(root):
    path = root/"vehicle.glb"
    poses = json.loads((root/"reports/motion.json").read_text())
    parts = {p.id: p for p in glb(path)}
    boxes = {key: np.stack([part.vertices.min(0), part.vertices.max(0)]) for key, part in parts.items()}

    @lru_cache(None)
    def solid(key):
        return parts[key].solid()

    @lru_cache(None)
    def end_matrix(door, track):
        ctrl = track.split("/")[0]
        if ctrl != door:
            ctrl = poses["channels"][ctrl].get("parent") if ctrl else None
            if ctrl != door:
                return None
            track = door
        key = poses["tracks"][track][-1]
        return np.column_stack([Rotation.from_quat(key["q"]).as_matrix(), key["mm"]])

    def passage(door, origin, sign, opened):
        # A circumscribed straight inspection gauge in model Y. Move the
        # associated door, seals, pane and its linked parts to the last key.
        direction = np.array([0., sign, 0.])
        frame = np.column_stack([[1., 0., 0.], [0., 0., -sign], direction, origin-6.5*direction])
        gauge = man.Manifold.cylinder(211., 2.31 / np.cos(np.pi/64), quality=64).transform(frame)
        low, high = np.array(gauge.bounding_box()).reshape(2, 3)
        contacts, nearest = [], (4., "")
        for key, part in parts.items():
            lo, hi = boxes[key]
            transform = end_matrix(door, part.track) if opened else None
            if transform is not None:
                half = np.abs(transform[:, :3]) @ ((hi-lo)/2)
                mid = transform @ np.r_[(hi+lo)/2, 1.]
                lo, hi = mid-half, mid+half
            if np.any(lo > high+4.) or np.any(hi < low-4.):
                continue
            body = solid(key) if transform is None else solid(key).transform(transform)
            gap = body.min_gap(gauge, 4.)
            if gap == 0. and common(gauge, body):
                contacts.append(key)
            nearest = min(nearest, (gap, key))
        return dict(contacts=contacts, nearest=nearest[1], gap_mm=nearest[0])

    rings, laps = [], []
    for hand, sign in (("l", -1), ("r", 1)):
        wall = "aperture-supports-roof-rail-facing-"+hand
        post = "aperture-supports-a-pillar-facing-"+hand
        skin = "panels-rear-quarter-and-roof-rail-"+hand
        channel = "aperture-supports-roof-side-channel-"+hand
        for item in (wall, post):
            gap = solid(item).min_gap(solid(skin), 2.)
            require(.18 < gap < 1.1, ("Missing rail return", item, gap))
            laps.append(dict(facing=item, quarter=skin, nearest_mm=gap))
        for position, pair in PAIRS.items():
            door = position+"-door-"+hand
            carrier = position+"-roof-carrier-"
            plate = "aperture-supports-"+carrier+"doubler-"+hand
            lands = [solid(plate).min_gap(solid(item), 3.) for item in (wall, channel)]
            require(.22 < min(lands) and max(lands) < .85, (plate, lands))
            for end, xyz in zip(("forward", "aft"), pair):
                insert = "roof-hardware-"+carrier+end+"-insert-"+hand
                require(not any(parts[k].track for k in (plate, wall, insert)), "Attachment moves with the door")
                origin = np.array(xyz)*[1., sign, 1.]
                axis = np.array([0., sign, 0.])
                samples = {}
                for code, part, offset, radius in [
                        ("wall", wall, 1., 3.98), ("doubler", plate, -1., 4.05),
                        ("barrel", insert, -4., 2.54), ("mouth", insert, 1.36, 2.68)]:
                    samples[code] = aperture(solid(part), origin+axis*offset, radius)
                # Confirm the flange and collapsed bulb lie beyond the two
                # sheets around the complete socket, with material behind.
                gaps = []
                for t in np.arange(32)*np.pi/16 + .017:
                    p = origin+4.56*np.array([np.cos(t), 0., np.sin(t)])
                    def hits(k):
                        return sorted(float(np.dot(np.array(h.position)-p, axis))
                                      for h in solid(k).ray_cast(p-axis*5., p+axis*5.))
                    stud, web, sheet = map(hits, [insert, wall, plate])
                    require([len(k) for k in (stud, web, sheet)] == [4, 2, 2], (insert, stud, web, sheet))
                    gaps.extend([sheet[0]-stud[1], web[0]-sheet[1], stud[2]-web[1]])
                require(min(gaps) > .11 and max(gaps) < 1.08, (insert, min(gaps), max(gaps)))
                closed = passage(door, origin, sign, False)
                opened = passage(door, origin, sign, True)
                require(any(key.startswith("door-frames-"+position) for key in closed["contacts"]), closed)
                require(not opened["contacts"] and opened["gap_mm"] > .17, opened)
                rings.append(dict(insert=insert, radius_mm=samples, land_clearances_mm=lands,
                                  stack_gap_mm=[min(gaps), max(gaps)], shut=closed, door_open=opened))
    return dict(fit_verified=False, vehicle_sha256=sha256(path), laps=laps, receivers=rings,
                scope="Estimated fixed body only. 4.62 mm diameter straight gauge in two poses. No clip, preload, load rating or measured interface.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    result = inspect(root)
    (root/"reports/header-check.json").write_text(json.dumps(result, indent=2, allow_nan=False)+"\n")
    print(len(result["laps"]), "returns,", len(result["receivers"]), "fixed receivers, 32 ring profiles and both door states passed")
