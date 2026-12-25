"""Optional MY22 frontal report diagnostics. Component proxies have unlike endpoints."""
from collections import Counter, defaultdict
import json
from pathlib import Path

import numpy as np

from section import cut, sample


def outer_path(vertices, faces):
    """Unique perimeter of the upward-facing sheet of a vertically thickened pane."""
    tri = vertices[faces]
    normals = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    top = faces[normals[:, 2] > 1e-8 * np.linalg.norm(normals, axis=1)]
    pts, ids = np.unique(vertices, axis=0, return_inverse=True)
    t = ids.reshape(-1)[top]
    edges = np.concatenate([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
    counts = Counter(map(tuple, np.sort(edges, axis=1)))
    adj = defaultdict(list)
    for (i, j), number in counts.items():
        if number == 1:
            adj[i].append(j)
            adj[j].append(i)
    if not adj or any(len(v) != 2 for v in adj.values()):
        return None
    order = [next(iter(adj))]
    prev = None
    for _ in range(len(adj)):
        i = order[-1]
        j = next(neighbour for neighbour in adj[i] if neighbour != prev)
        if j == order[0]:
            break
        order.append(j)
        prev = i
    if len(order) != len(adj):
        return None
    return pts[order]


def windscreen(pair):
    path = outer_path(*pair[:2])
    if path is None:
        return {"status": "No single upper loop identified"}
    links = np.roll(path, -1, axis=0) - path
    length = np.linalg.norm(links, axis=1)
    direction = links / length[:, None]
    corner = np.flatnonzero((direction * np.roll(direction, 1, axis=0)).sum(axis=1) < .65)
    out = dict(outer_loop_mm=round(float(length.sum()), 1),
               maximum_y_span_mm=round(float(np.ptp(path[:, 1])), 1),
               z_span_mm=round(float(np.ptp(path[:, 2])), 1))
    if len(corner) == 4:
        segments = []
        for a, b in zip(corner, np.roll(corner, -1)):
            chord = path[b] - path[a]
            run = length[a:b] if a < b else np.r_[length[a:], length[:b]]
            segments.append(dict(arc_mm=round(float(run.sum()), 1),
                                 chord_mm=round(float(np.linalg.norm(chord)), 1),
                                 y_span_mm=round(abs(float(chord[1])), 1),
                                 mean_end_z_mm=round(float(path[[a, b], 2].mean()), 1)))
        out["arcs_by_corner"] = sorted(segments, key=lambda x: x["mean_end_z_mm"])
    return out


def projected_intervals(seg):
    extents = sorted((x.min(), x.max()) for x in seg[:, :, 0])
    islands = []
    for a, b in extents:
        if islands and a <= islands[-1][1] + 1e-5:
            islands[-1][1] = max(islands[-1][1], b)
        else:
            islands.append([a, b])
    return islands


def jamb(pair):
    """Opening between two runs in horizontal section, projected along model X."""
    results = {}
    for z in (360, 375, 400, 425, 450, 500, 600, 700, 800, 850, 900, 950, 1000, 1050, 1100):
        seg = cut(*pair, z)
        islands = projected_intervals(seg)
        if len(islands) == 2:
            a, b = islands[0][1], islands[1][0]
            results[z] = [round(float(v), 1) for v in (a, b, b-a)]
    return results


def context(model, axle):
    raw = json.loads(Path(__file__).with_name("14214.json").read_text(encoding="utf-8"))
    parts = model.parts
    result = {"reference": raw, "scope": "MY22 context only. Probe and mesh endpoints may differ."}
    pane = "greenhouse-windscreen"
    if pane in parts:
        result[pane] = windscreen(parts[pane])
    side = "l" if model.sign < 0 else "r"
    for tag in ("seal", "return"):
        label = f"jambs-front-aperture-{tag}-{side}"
        if label in parts:
            result[label] = {"z_to_X_front_rear_gap_mm": jamb(parts[label])}
    pedal, hub = "cockpit-brake", "cockpit-steering-centre"
    if pedal in parts and hub in parts:
        def mid(key):
            a, b = model.scope[key]
            return (a[0] + b[0]) / 2
        result["driver"] = {"brake_AABB_centre_x_mm": round(float(mid(pedal)), 1),
                            "hub_AABB_centre_x_mm": round(float(mid(hub)), 1),
                            "hub_minus_brake_mm": round(float(mid(hub) - mid(pedal)), 1)}
        for tag in ("slide", "runner"):
            label = f"front-seats-outer-{tag}-l"
            if label in parts:
                front = model.scope[label][0][0]
                result["driver"][label] = {k: round(float(x), 1) for k, x in
                                         [("front_x", front), ("to_brake", front - mid(pedal)),
                                          ("to_hub", front - mid(hub))]}
    bumper = "panels-front-bumper-cover"
    if bumper in parts:
        result[bumper] = nose(parts[bumper], raw["pdf_p26"], model.sign)
    result["sill_and_arch"] = sill_heights(model, side, axle)
    result["window_and_skin"] = windows(model, side, axle)
    return result


def nose(pair, lab, sign):
    """Illustrative symmetric station assumption, with the fascia as the sole contact."""
    v, f = pair[:2]
    # New coordinates Z, -X, original Y. Each cut returns segments on one lateral plane.
    pts = v[:, [2, 0, 1]] * [1., -1., sign]
    tri = pts[f, 2]
    low, high = tri.min(axis=1), tri.max(axis=1)
    half = lab["C1_to_C6"] / 2
    heights = np.array([350, 450, 550, 650])
    rows = []
    for index, y in enumerate(np.linspace(-half, half, 6)):
        seg = cut(pts, f, low, high, y)
        if len(seg):
            xs = [-float(seg[:, :, 1].max()), *(-sample(seg, heights))]
            rows.append({"C": index+1, "y_assumed_mm": float(y),
                         "model_x_min_then_X_at_z350_450_550_650": [
                             round(float(x), 1) if np.isfinite(x) else None for x in xs]})
    return rows


def windows(model, side, axle):
    """Proxy vertical opening in Z, width peaks on one side. Test X is unknown for N, Q and T."""
    ids = dict(skin=model.front, rear=model.rear,
               cladding=f"cladding-front-door-cladding-{side}",
               frame=f"door-frames-front-door-upper-frame-{side}",
               run=f"door-seals-front-door-glass-run-{side}")
    # Earlier exports had a single surround. Compare the same opening
    # in a split assembly using the two separate outer pressings.
    sections = defaultdict(list)
    rails = [f"door-frames-front-door-{k}-outer-pressing-{side}" for k in ("sash", "waist")]
    for tag, name in ids.items():
        names = rails if tag == "frame" and name not in model.parts else [name]
        for key in names:
            if key not in model.parts:
                continue
            v, f = model.parts[key][:2]
            pts = v[:, [2, 1, 0]]
            tri = pts[f, 2]
            sections[tag].append((pts, f, tri.min(axis=1), tri.max(axis=1)))
    rows = []
    for station in (1133, 1240, 1352, 1440, 1500, 1551, 1600):
        row = {"x_mm": axle + station}
        for tag, args in sections.items():
            seg = np.concatenate([cut(*entry, row["x_mm"]) for entry in args])
            if not len(seg):
                continue
            runs = projected_intervals(seg)
            if tag in ("frame", "run"):
                if len(runs) == 2:
                    row[tag + "_opening_mm"] = round(float(runs[1][0] - runs[0][1]), 1)
                    row[tag + "_sill_z_mm"] = round(float(runs[0][1]), 1)
            else:
                row[tag + "_max_out_mm"] = round(float(seg[:, :, 1].max()), 1)
                if tag == "cladding":
                    row["cladding_min_z_mm"] = round(float(seg[:, :, 0].min()), 1)
        rows.append(row)
    return rows


def sill_heights(model, side, axle):
    """Separate candidate surfaces. Do not select a best match to a lab height."""
    heights = {}
    for label in ("cladding-lower-sill", "underbody-rocker-undertray",
                  "underbody-sill-undertray-return", "aperture-supports-inner-sill",
                  "cladding-front-wheel-flare", "cladding-rear-wheel-flare"):
        key = label + "-" + side
        if key not in model.parts:
            continue
        v, f = model.parts[key][:2]
        pts = v[:, [2, 1, 0]]
        tri = pts[f, 2]
        lo, hi = tri.min(axis=1), tri.max(axis=1)
        if "wheel-flare" in key:
            # A vertical slice through the flare's own highest point, no assumed wheelbase.
            xs = [float(pts[np.argmax(pts[:, 0]), 2])]
        else:
            xs = [axle + delta for delta in (500, 1551, 2240)]
        rows = []
        for x in xs:
            seg = cut(pts, f, lo, hi, x)
            if len(seg):
                rows.append(dict(x_mm=round(x, 1), min_z_mm=round(float(seg[:, :, 0].min()), 1),
                                 max_z_mm=round(float(seg[:, :, 0].max()), 1)))
        heights[key] = rows
    return heights
