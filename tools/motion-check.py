"""Exercise C++ motion keys against the exported vehicle meshes.

The broad phase collects overlapping boxes at pairs of discrete states. Any
possible volume overlap goes to Manifold. An independent transform check
evaluates coincident joints and cylinder alignment. This is not a continuous
sweep, an as-built clearance certificate or a dynamic simulation.
"""
import argparse
from collections import defaultdict
from functools import lru_cache
from itertools import combinations
import json
from pathlib import Path
from time import perf_counter

import numpy as np
from scipy.spatial import ConvexHull
from scipy.spatial.transform import Rotation
from p2_geometry import glb, sha256, require, common, broad_pairs


def read_keys(doc):
    folds = {k for k in doc["channels"] if k.startswith("mirror-")}
    lids = {k for k in doc["channels"] if k.startswith("usb-")}
    require(not lids or lids == {"usb-inner","usb-outer"}, "Incomplete USB lid controls")
    require(doc["fit_verified"] is False and len(doc["channels"]) == 25 + len(folds) + len(lids) + int("divider" in doc["channels"]),
            "Motion metadata")
    if folds:
        require(folds == {"mirror-r","mirror-l"}, "Missing folding mirror")
        for k in folds:
            require(doc["channels"][k]["parent"] == "front-door-" + k[-1], k)
    require(doc["exclusive"] == [["passage", "backrest-r"]], "Unexpected coupling")
    require(doc["requires_open"] == [dict(move="cup-insert", first="armrest")], "Console dependency")
    require(sorted(doc["fold_limits"], key=lambda v: v["seat"]) == [
        dict(fold="backrest-"+k, seat="front-seat-"+k, max=40) for k in "lr"], "Rear fold limits")
    stops = {row["lid"]: row for row in doc["visor_limits"]}
    require(len(doc["visor_limits"]) == 2 and stops == {
        f"vanity-{s}": dict(visor=f"visor-{s}", lid=f"vanity-{s}", front=50) for s in "lr"
    }, "Sun visor limits")
    for lid,row in stops.items():
        require(doc["channels"][lid]["parent"] == row["visor"], f"Detached {lid}")
    matrices = {"": np.eye(4)[None]}
    for track, rows in doc["tracks"].items():
        control = track.split("/")[0]
        limit = doc["channels"][control]["max"]
        require(len(rows) == 1 + limit, "Need one stored transform per step")
        q = np.array([row["q"] for row in rows])
        require(np.allclose(np.linalg.norm(q, axis=1), 1., atol=1.e-12, rtol=0.), "Invalid quaternion")
        m = np.repeat(np.eye(4)[None], len(rows), axis=0)
        m[:, :3, :3] = Rotation.from_quat(q).as_matrix()
        m[:, :3, 3] = np.array([row["mm"] for row in rows])
        require(np.isfinite(m).all() and np.allclose(m[0], np.eye(4)), f"Rest matrix {track}")
        steps = np.linalg.norm(np.diff(m, axis=0), axis=(1, 2))
        if track in ("visor-l/elbow","visor-r/elbow"):
            require(np.max(steps[:50]) < 1.e-10, f"Early swivel {track}")
            steps = steps[50:]
        require(np.min(steps) > 1.e-6, f"Stalled {track}")
        matrices[track] = m
    require(set(doc["channels"]) <= set(matrices), "Missing keys")
    return matrices


def linkage(doc, transforms):
    def points(track, p):
        return (transforms[track] @ np.r_[p, 1.])[:, :3]
    joints = {}
    for name, row in doc["checks"]["joints"].items():
        x, y = [points(row[k], row["point_mm"]) for k in ("a", "b")]
        error = np.linalg.norm(x-y, axis=1).max()
        require(error < 1.e-7, f"Joint opened {name} by {error}")
        joints[name] = dict(samples=max(len(x), len(y)), max_residual_mm=error)
    sliders = {}
    for name, row in doc["checks"]["sliders"].items():
        a, b = row["base"], row["end"]
        u, v = row["from_mm"], row["to_mm"]
        base, head = points(a, u), points(b, v)
        d = head - base
        lengths = np.linalg.norm(d, axis=1)
        axis = d / lengths[:, None]
        segments = [points(k, v)-points(k, u) for k in (a, b)]
        err = max(np.linalg.norm(np.cross(segment, axis), axis=1).max() for segment in segments)
        require(err < 1.e-7 and all(((vec * axis).sum(axis=1) > 0).all() for vec in segments),
                f"Misaligned slider {name}")
        sliders[name] = dict(samples=len(d), closed_mm=lengths[0], open_mm=lengths[-1],
                             min_mm=lengths.min(), max_mm=lengths.max(), transverse_error_mm=err)
    carpet = {k for k in transforms if k.endswith("/carpet")}
    require(not carpet or carpet == {"backrest-l/carpet","backrest-r/carpet"}, "Carpet folds")
    for t in carpet:
        require(t.split("/")[0]+"-crease" in joints, "Missing carpet joint "+t)
    expected = (46 if 'mirror-r' in transforms else 42) + (4 if 'usb-inner' in transforms else 0)
    expected += (8 if "divider" in transforms else 0) + len(carpet)
    require(len(joints) == expected and len(sliders) == 17, "Joint check coverage")
    slide = sliders["armrest-slide"]
    require(abs(slide["open_mm"]-slide["closed_mm"]-doc["armrest_stroke_mm"]) < 1e-7,
            "Armrest stroke")
    for side in "lr":
        for pos in ("inner", "outer"):
            s = sliders[f"front-seat-{side}-{pos}"]
            require(abs(s["open_mm"]-s["closed_mm"]-doc["seat_stroke_mm"]) < 1e-7, "Guide stroke")
            t = sliders[f"thigh-{side}-{pos}"]
            require(abs(t["open_mm"]-t["closed_mm"]-doc["thigh_stroke_mm"]) < 1e-7, "Thigh support stroke")
        require(doc["channels"]["thigh-"+side]["parent"] == "front-seat-"+side, "Thigh support parent")
    require(np.allclose(transforms["cup-insert"][:, :3, 3],
                        np.linspace([0., 0., 0.], [0., 0., doc["insert_travel_mm"]], 101)),
            "Holder must travel straight up")
    return dict(joints=joints, sliders=sliders)


def samples(limit, step):
    return sorted(set(range(0, int(limit)+1, step)) | {int(limit)})


# Fixed supporting planes give a second conservative broad phase for
# long, slanted assemblies such as the front and rear door edges. A
# separated projection proves no common volume. Test every surviving pair
# against the original solids. Use --boxes-only to replay without this pass.
def normals():
    result = []
    for a,b in [(0,1),(1,2),(2,0)]:
        for value in [5., 13., 23., 35., 45., 57., 67., 79., 85.]:
            phi = np.deg2rad(value)
            for sign in [-1,1]:
                v = np.zeros(3)
                v[a], v[b] = np.cos(phi), np.sin(phi)*sign
                result.append(v)
    return np.array(result)

PLANES = normals()


class Layer:
    def __init__(self, track, parts, doc, matrices, step, door_step, window_step):
        self.id = track
        self.rules = doc
        self.control = track.split("/")[0]
        self.parts = parts
        self.vertices = {}
        self.shapes = [p.solid() for p in parts]
        self.parent = doc["channels"][self.control]["parent"] if track else ""
        self.root = self.parent or self.control
        self.keys = []
        self.transforms = []
        if self.parent:
            # A passenger window follows its door. The central passage
            # can be deployed only with the wide backrest upright. A
            # stowed armrest and hatch follow the folding backrest.
            exclusive = [self.control, self.parent] in doc["exclusive"]
            shade = next((row for row in doc["visor_limits"] if row["lid"] == self.control), None)
            parent_keys = set(samples(len(matrices[self.parent])-1, step))
            if shade:
                parent_keys.add(int(shade["front"]))
            for k in sorted(parent_keys):
                if k == 0:
                    interval = step
                elif k % door_step == 0 or k+1 == len(matrices[self.parent]):
                    interval = window_step
                else:
                    interval = 100
                limit = int(doc["channels"][self.control]["max"])
                if shade:
                    interval = step if k == shade["front"] else limit
                for w in samples(limit, interval):
                    if shade and w and k != shade["front"]:
                        continue
                    if exclusive and k and w:
                        continue
                    self.keys.append((k, w))
                    self.transforms.append(matrices[self.parent][k] @ matrices[track][w])
        else:
            for k in samples(len(matrices[track])-1, step):
                self.keys.append((k, 0))
                self.transforms.append(matrices[track][k])
        self.transforms = np.array(self.transforms)
        if not track:
            self.boxes = np.array([[body.bounding_box() for body in self.shapes]])
        else:
            self.boxes = np.stack([self.boxes_for(p) for p in range(len(parts))], axis=1)
        self.limits = np.hstack((self.boxes[:, :, :3].min(axis=1), self.boxes[:, :, 3:].max(axis=1)))
        self.rest = np.array([p == (0, 0) for p in self.keys])
        self.root_index = np.array([p[0] for p in self.keys])
        self.child_index = np.array([p[1] for p in self.keys])

    def boxes_for(self, idx):
        v = self.parts[idx].vertices
        if len(v) > 900:
            hull = ConvexHull(v)
            v = v[hull.vertices]
        self.vertices[idx] = v
        bounds = []
        for pose in self.transforms:
            p = v @ pose[:3, :3].T + pose[:3, 3]
            bounds.append(np.r_[p.min(axis=0)-1.e-5, p.max(axis=0)+1.e-5])
        return np.array(bounds)

    @lru_cache(maxsize=32768)
    def supports(self, pose, idx):
        # Use every point of the same hull that supplied the bounding box.
        # Fixed layers have a single pose and use the original full mesh.
        t = self.transforms[pose]
        d = self.vertices.get(idx, self.parts[idx].vertices)
        directions = (PLANES @ t[:3, :3]).T
        shift = PLANES @ t[:3, 3]
        lo, hi = np.inf, -np.inf
        for k in range(0, len(d), 16384):
            projection = d[k:k+16384] @ directions
            lo = np.minimum(lo, projection.min(axis=0))
            hi = np.maximum(hi, projection.max(axis=0))
        return (lo + shift - 1.e-4, hi + shift + 1.e-4)

    @lru_cache(maxsize=128)
    def body(self, key, idx):
        body = self.shapes[idx]
        if self.rest[key]:
            return body
        return body.transform(self.transforms[key, :3])

    def settings(self, ix):
        k, w = self.keys[ix]
        result = {self.root: k} if self.root else {}
        if self.parent:
            result[self.control] = w
        return result


def different_states(a, b):
    pairs = broad_pairs(a.limits, b.limits)
    i, j = pairs.T
    live = ~(a.rest[i] & b.rest[j])
    # Keep all physical combinations that can be requested in the
    # inspector or CLI. A stowed passage follows the wide rear backrest.
    for x, y, m, n in ((a, b, i, j), (b, a, j, i)):
        for row in x.rules["fold_limits"]:
            if x.root == row["seat"] and y.root == row["fold"]:
                live &= (x.root_index[m] <= row["max"]) | (y.root_index[n] == 0)
        for row in x.rules["requires_open"]:
            if x.root == row["move"] and y.root == row["first"]:
                limit = x.rules["channels"][row["first"]]["max"]
                live &= (x.root_index[m] == 0) | (y.root_index[n] == limit)
    if a.root == b.root:
        # Both use one shared mechanical input. For window against its own
        # door, common hinge rotations cancel. Only the window stroke matters.
        live &= a.root_index[i] == b.root_index[j]
        if a.control == b.control:
            live &= a.child_index[i] == b.child_index[j]
        if a.parent or b.parent:
            # Stay strokes and fork rotations do not cancel with a door or its window.
            # Compare those moving pairs at every sampled door setting.
            if not (a.control.startswith("vanity-") or b.control.startswith("vanity-") or a.id.endswith(("/strap", "/guide", "/fork")) or b.id.endswith(("/strap", "/guide", "/fork"))):
                live &= a.root_index[i] == 0
    return pairs[live]


def compare(a, b, out, boxes_only=False):
    poses = different_states(a, b)
    both = 0
    booleans = separated = 0
    max_volume = 0.
    for i, j in poses:
        actors = broad_pairs(a.boxes[i], b.boxes[j])
        if len(actors):
            both += 1
        for p, q in actors:
            if not boxes_only:
                low, high = a.supports(i, p)
                lo, hi = b.supports(j, q)
                if (high < lo).any() or (hi < low).any():
                    separated += 1
                    continue
            booleans += 1
            hit = common(a.body(i, p), b.body(j, q))
            if hit is None:
                continue
            max_volume = max(max_volume, hit["volume_mm3"])
            state = {**a.settings(i), **b.settings(j)}
            issue = dict(parts=[a.parts[p].id, b.parts[q].id], settings=state, **hit)
            if hit["volume_mm3"] > 1.e-5:
                out["overlaps"].append(issue)
                if len(out["overlaps"]) <= 35:
                    print("OVERLAP", issue, flush=True)
            else:
                out["minor_contacts"] += 1
    return dict(tracks=[a.id, b.id], layer_candidates=len(poses), states_with_pairs=both,
                separated_by_plane=separated, booleans=booleans, max_common_mm3=max_volume)


def run(opts):
    root = opts.root
    path = opts.mesh or root/"vehicle.glb"
    keys = opts.keys or root/"reports/motion.json"
    out = opts.out or root/"reports/tests/motion-check.json"
    t = perf_counter()
    doc = json.loads(keys.read_text())
    transform = read_keys(doc)
    result = dict(fit_verified=False, kind="Sampled GLB, relative transforms of two bodies at a time",
                  limits="No continuous path, compliance, vehicle or real-world clearance claim",
                  glb_sha256=sha256(path), motion_sha256=sha256(keys),
                  step=opts.step, coupled_door_step=opts.door_step, coupled_window_step=opts.window_step,
                  checks=linkage(doc, transform), tracks={}, pairs=[], overlaps=[], minor_contacts=0,
                  common_volume_threshold_mm3=1.e-5)
    groups = defaultdict(list)
    for part in glb(path):
        groups[part.track].append(part)
    require(groups.keys() == transform.keys(), f"Unexpected track coverage {groups.keys() ^ transform.keys()}")
    order = sorted(groups, key=lambda k: (not bool(k), "window" in k, k))
    layers = [Layer(k, groups[k], doc, transform, opts.step, opts.door_step, opts.window_step) for k in order]
    for layer in layers:
        result["tracks"][layer.id] = dict(states=len(layer.keys), bodies=len(layer.parts))
    print(f"{sum(map(len, groups.values()))} bodies ready in {perf_counter()-t:.1f} s", flush=True)
    # Distinct tracks only. Parts on one track move rigidly together.
    # The separate static check covers rest and same-track intersections.
    for a, b in combinations(layers, 2):
        start = perf_counter()
        row = compare(a, b, result, opts.boxes_only)
        result["pairs"].append(row)
        if row["booleans"]:
            print(a.id, b.id or "fixed", row["states_with_pairs"], row["booleans"],
                  f"{perf_counter()-start:.1f} s", flush=True)
    result["total_booleans"] = sum(row["booleans"] for row in result["pairs"])
    result["separated_by_plane"] = sum(row["separated_by_plane"] for row in result["pairs"])
    result["candidate_pairs"] = result["total_booleans"] + result["separated_by_plane"]
    result["passed"] = len(result["overlaps"]) == 0
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_text(json.dumps(result, indent=2, allow_nan=False)+"\n")
    print(f"{result['total_booleans']} tests, {len(result['overlaps'])} overlaps, {perf_counter()-t:.1f} s")
    require(result["passed"], "Moving bodies intersect. See " + str(out))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    for opt in ("mesh", "keys", "out"):
        parser.add_argument("--"+opt, type=Path)
    parser.add_argument("--boxes-only", action="store_true")
    parser.add_argument("--step", type=int, default=1)
    parser.add_argument("--door-step", type=int, default=5)
    parser.add_argument("--window-step", type=int, default=25)
    args = parser.parse_args()
    require(min(args.step, args.door_step, args.window_step) > 0, "Invalid interval")
    run(args)
