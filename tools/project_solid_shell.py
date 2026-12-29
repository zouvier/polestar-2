"""Close the project surface groups in vehicle millimetres.

All offsets are digital backing estimates. No surface reconstruction here
validates a physical wall, joint, mounting location or manufacturing process.
"""
import numpy as np
import pymeshlab as ml
from scipy import sparse as sp
from scipy.sparse.linalg import factorized

from p2_geometry import require, weld


def single(x):
    """The coordinates actually serialized by both mesh writers."""
    return np.ascontiguousarray(x, dtype="<f4").astype("d")


def cross(x, f):
    a, b, c = x[f].transpose(1, 0, 2)
    return np.cross(b - a, c - a)


def unit(a):
    lengths = np.linalg.norm(a, axis=-1, keepdims=True)
    require((lengths > 0).all() and np.isfinite(lengths).all(), "Invalid triangle or normal")
    return a / lengths


def contacts(x, f):
    check = ml.MeshSet()
    check.add_mesh(ml.Mesh(vertex_matrix=np.ascontiguousarray(x, np.float64),
                           face_matrix=np.ascontiguousarray(f, np.int32)))
    check.compute_selection_by_self_intersections_per_face()
    return np.flatnonzero(check.current_mesh().face_selection_array())


def compact(x, f):
    # Discard unreferenced positions. Join UV and normal splits only at
    # identical output coordinates, never across a small geometric gap.
    p, tri = weld(x, f)
    used, ref = np.unique(tri, return_inverse=True)
    return p[used].astype("d"), ref.reshape(-1, 3)


def boundary(x, f):
    a, b = f.ravel(), np.roll(f, -1, axis=1).ravel()
    key = np.minimum(a, b) * len(x) + np.maximum(a, b)
    _, first, inverse, count = np.unique(key, return_counts=True, return_inverse=True, return_index=True)
    balance = np.bincount(inverse, weights=np.where(a < b, 1, -1))
    require((count <= 2).all() and not balance[count == 2].any(), "Edge incidence or winding")
    rim = first[count == 1]
    require(len(np.unique(a[rim])) == len(rim) and
            np.array_equal(np.sort(a[rim]), np.sort(b[rim])), "Branched rim")
    return np.column_stack((a[rim], b[rim]))


def relax(x, f, hit, passes, ring=False, hold_axis=None):
    """Redistribute only a crossed fold and, if needed, its incident ring."""
    a, b = f.ravel(), np.roll(f, -1, 1).ravel()
    weights = 1 / np.linalg.norm(x[a] - x[b], axis=1)
    graph = sp.coo_matrix((weights, (a, b)), shape=(len(x), len(x))).tocsr()
    graph = graph + graph.T
    avg = sp.diags(1 / graph.sum(axis=1).A1) @ graph
    ids = np.unique(f[hit])
    if ring:
        ids = np.unique(graph[ids].indices)
    y = x.copy()
    for _ in range(passes):
        step = .30 * ((avg @ y)[ids] - y[ids])
        if hold_axis is not None:
            step[:, hold_axis] = 0
        y[ids] = single(y[ids] + step)
    return y


def lift_sliver(x, f, hit, clearance=.04):
    # Restore a small positive altitude in the local tangent plane.
    # The area gradients distribute movement over the three corners.
    normals = np.zeros_like(x)
    np.add.at(normals, f, cross(x, f)[:, None])
    tri = f[np.isin(f, np.unique(f[hit])).any(1)]
    guide = unit(normals[tri].sum(axis=1))
    y = x.copy()
    for _ in range(30):
        edges = y[tri[:, [2, 0, 1]]] - y[tri[:, [1, 2, 0]]]
        lengths = np.linalg.norm(edges, axis=2)
        margin = clearance * lengths.max(1) - np.einsum("ij,ij->i", cross(y, tri), guide)
        if margin.max() <= 0:
            break
        scale = .48 * np.maximum(0, margin) / (lengths ** 2).sum(axis=1)
        np.add.at(y, tri, np.cross(guide[:, None], edges) * scale[:, None, None])
    return single(y)


def repair_fitted(x, f, native):
    """Regularize only the fitted displacement field around contacts.

    Parameterize gradients on the matching native triangles. This preserves
    narrow returns much better than smoothing the actual vertices. No stock
    panel ever enters this function. A new collision rejects a trial.
    """
    from scipy.spatial import cKDTree
    from scipy.sparse.linalg import spsolve
    hit = contacts(x, f)
    if not len(hit):
        return x
    orig = np.zeros_like(x)
    orig[f] = native
    require(np.array_equal(orig[f], native), "Native seam mismatch")
    dist = cKDTree(orig[np.unique(f[hit])]).query(orig)[0]
    for radius in (.05, .2, .5, 1., 2.):
        width = radius * 5
        region = f[(dist[f] < width).any(1)]
        ids, tri = np.unique(region, return_inverse=True)
        tri = tri.reshape(-1, 3)
        y = orig[ids]
        delta = x[ids] - y
        area = cross(y, tri)
        edges = y[np.roll(tri, -1, 1)] - y[tri]
        grad = np.cross(unit(area)[:, None], np.roll(edges, -1, 1))
        grad /= np.linalg.norm(area, axis=1)[:, None, None]
        rows = np.repeat(np.arange(tri.size), 3)
        cols = np.repeat(tri, 3, axis=0).ravel()
        g = sp.coo_matrix((grad.transpose(0, 2, 1).ravel(), (rows, cols)),
                          shape=(tri.size, len(ids))).tocsc()
        w = np.where(dist[ids] > width, 1e8, 1.)
        correction = spsolve((sp.diags(w) + radius**2 * (g.T @ g)).tocsc(), delta * w[:, None]) - delta
        candidate = x.copy()
        candidate[ids] = single(x[ids] + correction)
        if not len(contacts(candidate, f)):
            return candidate
    raise ValueError("Unresolved fitted surface self-contact")


def offset(x, f, thickness, steps=15):
    # Obtain a smooth inward displacement across hard normal splits. The
    # derivative of each barycentric coordinate is constant on the facet.
    # Bound the variation there while targeting a positive normal component
    # at every incident corner. Validate the result separately in float32.
    area = cross(x, f)
    normals = unit(area)
    edges = x[np.roll(f, -1, 1)] - x[f]
    gradient = np.cross(normals[:, None], np.roll(edges, -1, 1))
    gradient /= np.linalg.norm(area, axis=1)[:, None, None]
    rows = np.repeat(np.arange(3 * len(f)), 3)
    cols = np.repeat(f, 3, axis=0).ravel()
    g = sp.coo_matrix((gradient.transpose(0, 2, 1).ravel(), (rows, cols)),
                      shape=(3 * len(f), len(x))).tocsc()
    accum = sp.coo_matrix((np.ones(f.size), (f.ravel(), np.arange(f.size))),
                          shape=(len(x), f.size)).tocsr()
    angles = np.arctan2(np.linalg.norm(area, axis=1)[:, None],
                        -(edges * np.roll(edges, 1, 1)).sum(axis=2))
    start = unit(accum @ (angles[..., None] * normals[:, None]).reshape(-1, 3)) * thickness
    count = np.bincount(f.ravel())
    solve = factorized((g.T @ g + sp.diags(.04 + .5 * count)).tocsc())
    d = start
    carry = np.zeros((len(f), 3, 3))
    penalty = np.zeros_like(carry)
    grad = g @ d
    for _ in range(steps):
        q = d[f] + carry
        step = np.maximum(0, thickness - np.einsum("ik,ijk->ij", normals, q))
        target = q + step[..., None] * normals[:, None]
        grad0 = grad.reshape(-1, 3, 3) + penalty
        grad1 = grad0 / np.maximum(1, np.linalg.norm(grad0, axis=(1, 2)) / .42)[:, None, None]
        rhs = .04 * start + .5 * (accum @ (target - carry).reshape(-1, 3))
        d = solve(rhs + g.T @ (grad1 - penalty).reshape(-1, 3))
        grad = g @ d
        carry += d[f] - target
        penalty += grad.reshape(-1, 3, 3) - grad1
    return d


def close_sheet(x, f, rim, thickness, steps=15):
    a, b = rim.T
    n = len(x)
    # Preserve original face order, then add an inward-facing copy and
    # exactly two returns per boundary edge, including around apertures.
    tri = np.vstack((f, n + f[:, ::-1], np.column_stack((b, a, n+a)),
                     np.column_stack((b, n+a, n+b))))
    normals = unit(cross(x, f))
    delta = offset(x, f, thickness, steps)
    scale = np.ones(n)
    for attempt in range(20):
        back = single(x - scale[:, None] * delta)
        y = np.vstack((x, back))
        projected = np.einsum("ik,ijk->ij", normals, (x - back)[f])
        cos = np.einsum("ij,ij->i", normals, unit(cross(back, f)))
        hit = contacts(y, tri)
        bad = np.flatnonzero(cos <= 0)
        if not len(hit) and not len(bad):
            return y, tri, dict(target_mm=thickness, min_projection_mm=float(projected.min()),
                                median_projection_mm=float(np.median(projected)),
                                min_normal_dot=float(cos.min()), taper_passes=attempt)
        ids = np.unique(np.r_[tri[hit].ravel() % n, f[bad].ravel()])
        scale[ids] *= .65
    raise ValueError(f"Folded backing, {len(hit)} contacts, {len(bad)} normal reversals")


def backed(x, f, kind, thickness=None, key=""):
    x, f = compact(x, f)
    rim = boundary(x, f)
    hit = contacts(x, f)
    # These treatments refer to the pinned project surface set. They are
    # local repairs to tight creases and sheet crossings, never translations
    # of the complete part. A changed pack must be reviewed again.
    skin, steps = x, 15
    if key == "panels-front-bumper-cover" or key == "cladding-lower-front-lip":
        proj = np.einsum("ik,ijk->ij", unit(cross(x, f)), offset(x, f, .7, 20)[f])
        folds = np.flatnonzero(proj.min(1) < .1)
        if key == "panels-front-bumper-cover":
            skin = lift_sliver(x, f, folds)
            thickness = .7
        else:
            skin = relax(x, f, folds, 4, ring=True)
            thickness = .32
    elif len(hit):
        if key == "panels-rear-bumper-cover":
            skin = relax(x, f, hit, 110, ring=True)
            thickness = .5
        elif key == "cladding-lower-rear-valance":
            skin = lift_sliver(x, f, hit)
            thickness = .7
        elif key.startswith("front-bumper-fog-bezel-"):
            skin = relax(x, f, hit, 4, hold_axis=2)
            thickness = .5
        elif key.startswith("tail-lamps-side-light-blade-"):
            skin = relax(x, f, hit, 31)
            thickness, steps = .17, 30
        else:
            raise ValueError("Unexpected self-intersection on " + key)
        require(not len(contacts(skin, f)), "Unresolved crossing on " + key)
    if key.startswith("front-bumper-fog-reflector-"):
        thickness, steps = .7, 20
    if key.startswith("headlights-reflector-shoe-") and len(f) == 2200:
        thickness, steps = .17, 30
    changed = np.any(skin != x, axis=1)
    info = dict(source_triangles=len(f), boundary_edges=len(rim), source_contact_faces=len(hit),
                changed_triangles=int(changed[f].any(axis=1).sum()),
                max_repair_mm=float(np.max(np.linalg.norm(skin-x, axis=1))))
    if len(rim):
        thickness = thickness or {"paint": .85, "glass": 3.2, "roof": 3.2, "lens": .8,
                     "tailLens": .8, "cladding": 1.2}.get(kind, .6)
        skin, f, wall = close_sheet(skin, f, rim, thickness, steps)
        info["wall"] = wall
    return skin, f, info


def crossing_strips(x, f, thickness=.22):
    """Recover both original branches of a crossed optical strip.

    A single folded sheet intersects itself. Back the two intersecting
    branches independently, include one neighbouring ring, then union them
    into the local support. The visible ridges keep their original positions.
    """
    x, f = compact(x, f)
    h = contacts(x, f)
    if not len(h):
        return []
    ids, tri = np.unique(f[h], return_inverse=True)
    tri = tri.reshape(-1, 3)
    graph = sp.coo_matrix((np.ones(tri.size), (tri.ravel(), np.roll(tri, 1, 1).ravel())),
                          shape=(len(ids), len(ids)))
    count, label = sp.csgraph.connected_components(graph, directed=False)
    require(count == 2, "Unknown crossed strip arrangement")
    pieces = []
    for j in range(count):
        strip = h[label[tri[:, 0]] == j]
        band = np.isin(f, np.unique(f[strip])).any(1)
        v, t = compact(x, f[band])
        require(not len(contacts(v, t)), "Strip still crossed")
        y, g, _ = close_sheet(v, t, boundary(v, t), thickness)
        pieces.append((y, g))
    return pieces
