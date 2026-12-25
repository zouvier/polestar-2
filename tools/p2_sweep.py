"""Shared discrete-pose checks for exported rigid mechanisms in millimetres."""

import itertools
import numpy as np
from scipy.spatial.transform import Rotation
from p2_geometry import require, solid


def stack(items):
    vertex, triangles, count = [], [], 0
    for part in items:
        vertex.append(part.vertices)
        triangles.append(part.faces.astype(np.int64) + count)
        count += len(part.vertices)
    return solid(np.vstack(vertex), np.vstack(triangles))


def points(box):
    return np.array(list(itertools.product(*zip(box[:3], box[3:]))))


def follow(keys, fine, name):
    poses = np.asarray(fine[name])
    require(np.array_equal(poses[::10], [k["q"] + k["mm"] for k in keys[name]]), name + " key drift")
    require(np.max(np.abs(np.linalg.norm(poses[:, :4], axis=1) - 1.0)) < 1e-11, "Invalid rotation")
    result = np.tile(np.eye(4), (len(poses), 1, 1))
    result[:, :3, :3] = Rotation.from_quat(poses[:, :4]).as_matrix()
    result[:, :3, 3] = poses[:, 4:]
    return result


def radial(inside, outer, centre, u, v, bore, peg, skip=None):
    """First crossings along off-vertex section rays, in the installed rest pose."""
    samples = []
    for t in 0.013 + np.arange(72) * np.pi / 36:
        d = u * np.cos(t) + v * np.sin(t)
        if skip and skip(d):
            continue

        def cross(item):
            hits = item.ray_cast(centre, centre + d * (bore + 1.5))
            require(hits, ("Open barrel", centre, d))
            return min(float((np.asarray(h.position) - centre) @ d) for h in hits)

        samples.append([cross(inside), cross(outer)])
    data = np.array(samples)
    err = np.abs(data - [peg, bore])
    require(len(data) >= 30 and err.max() < 0.067, (centre, len(data), data.min(0), data.max(0)))
    gaps = data[:, 1] - data[:, 0]
    require(gaps.min() > 0.15, "Radial gap lost")
    return dict(point_mm=centre.tolist(), rays=len(samples), gap_mm=[float(gaps.min()), float(gaps.max())])


def scan(moving, poses, against, title):
    """Displacement is affine over the box. Its norm cannot exceed the largest
    displaced corner. Split spans if an anchor leaves too little separation.
    The claim covers only exported indexed poses, with a 0.005 mm noise floor.
    """
    corners = points(moving.bounding_box())
    xyz = corners @ poses[:, :3, :3].transpose(0, 2, 1) + poses[:, None, :3, 3]
    box = np.array([t.bounding_box() for t in against.values()])
    names = list(against)
    rows = []

    def visit(a, b, ids):
        run = xyz[a : b + 1]
        keep = ids[
            (box[ids, :3] <= run.max((0, 1)) + 5.0).all(1) & (box[ids, 3:] >= run.min((0, 1)) - 5.0).all(1)
        ]
        i = (a + b) // 2
        debit = float(np.linalg.norm(run - xyz[i], axis=2).max())
        if not len(keep):
            rows.append([a, b, i, 5.0, 0.0, "box"])
            return
        obj = moving.transform(poses[i, :3])
        gap = debit + 5.0
        label = "limit"
        for k in keep:
            name = names[k]
            value = obj.min_gap(against[name], gap)
            if value < gap:
                gap = value
                label = name
                if gap <= debit + 0.005:
                    break
        require(gap > 0.005, (title, label, i, gap))
        if gap > debit + 0.005:
            rows.append([a, b, i, gap, debit, label])
            return
        require(a < b, ("Unresolved", title, a, b, label))
        visit(a, i, keep)
        visit(i + 1, b, keep)

    visit(0, len(poses) - 1, np.arange(len(against)))
    require(sum(row[1] - row[0] + 1 for row in rows) == len(poses), "Incomplete index range")
    bound = min(min(row[3] - row[4], 5.0) for row in rows)
    print(title, len(poses), "poses", len(rows), "spans, lower bound", round(bound, 5), "mm", flush=True)
    return dict(steps=len(poses), lower_bound_mm=bound, intervals=rows)
