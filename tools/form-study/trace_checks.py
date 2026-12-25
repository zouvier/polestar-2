"""Independent edge and feature comparisons on a fitted assembly GLB.

These checks read exported triangles, not the curves used in the generator.
Image-plane residuals depend on the camera and on which edges are visible.
"""
import csv
from collections import defaultdict
from pathlib import Path
import numpy as np


def labels(side):
    def key(name):
        return name+"-"+side
    return {
        "f": key("panels-front-door"),
        "r": key("panels-rear-door"),
        "fc": key("cladding-front-door-cladding"),
        "rc": key("cladding-rear-door-cladding"),
        "fp": key("door-frames-front-door-b-post-applique"),
        "rp": key("door-frames-rear-door-b-post-applique"),
        "bumper": "panels-rear-bumper-cover",
        "gate": "panels-liftback",
        "strip": "tail-lamps-liftback-light-bar",
        "base": "cladding-lower-rear-valance",
        "chin": "cladding-lower-front-lip",
    }


def ridge(parts, hand):
    # A small moving window avoids locking on individual triangle edges.
    # The crease rolls out towards the rear. Refrain from estimating a
    # location where it is too faint, where the window crosses a gap or
    # where there is no local extremum in the search interval.
    sign = 1 if hand == "r" else -1
    z = np.arange(503., 668.)
    points = []
    for key, stations in [("f", np.arange(1420., 2405., 15.)),
                          ("r", np.arange(2450., 3101., 15.))]:
        solid = parts[labels(hand)[key]].solid()
        for x in stations:
            y = np.array([max((sign*hit.position[1] for hit in
                               solid.ray_cast((x, sign*960., h), (x, sign*815., h))),
                              default=np.nan) for h in z])
            if not np.all(np.isfinite(y)):
                continue
            slopes = (y[8:]-y[:-8])/8.
            k = int(np.argmax(slopes))
            if 0 < k < len(slopes)-1 and slopes[k] >= .12:
                points.append([x, sign*y[k+4], z[k+4], slopes[k]])
    return np.asarray(points)


def clip_line(body, at, axis):
    """Range on a vertical or horizontal scanline through projected triangles."""
    uv, faces = body
    t = uv[:, axis]
    # Hold the scan coordinate fixed on all edges spanning the cut.
    flags = (t >= at)[faces]
    ids = faces[(flags[:,0] != flags[:,1]) | (flags[:,1] != flags[:,2])]
    if not len(ids):
        return None
    a, b = ids.reshape(-1), ids[:, [1,2,0]].reshape(-1)
    mask = (t[a] >= at) != (t[b] >= at)
    a, b = a[mask], b[mask]
    u = uv[:, 1-axis]
    p = u[a]+(u[b]-u[a])*((at-t[a])/(t[b]-t[a]))
    return (float(p.min()), float(p.max()))


def cross_sections(parts, hand, traces, projection, points, project):
    screen = {k:(project(parts[n].vertices, projection), parts[n].faces)
              for k, n in labels(hand).items()}
    # Bound the search along the vehicle, independent of the photo. This
    # prevents end rows that reach only the upper trailing corner, for
    # example, being mistaken for the leading edge at the mirror.
    def region(out, key, mask):
        uv, faces = screen[key]
        screen[out] = uv, faces[mask[faces].all(axis=1)]

    def xyz(key):
        return parts[labels(hand)[key]].vertices.T

    sign = 1. if hand == "r" else -1.
    for k in ("f", "fc"):
        region(k+"l", k, xyz(k)[0] < 1800.)
        region(k+"m", k, xyz(k)[0] > 2110.)
    for k in ("r", "rc"):
        region(k+"m", k, xyz(k)[0] < 2770.)
    region("rt", "r", xyz("r")[0] > 3160.)
    region("side", "bumper", sign*xyz("bumper")[1] > 700.)
    fore = int(hand == "r")
    aft = 1-fore
    for name, controls in traces.items():
        for i, (u,v) in enumerate(controls):
            def hit(keys, edge, axis=1):
                for k in keys:
                    ends = clip_line(screen[k], (u,v)[axis], axis)
                    if ends is not None:
                        return ends[edge]
                return None
            axis, pred, span = 0, None, None
            if name == "ridge":
                axis = 1
                uv = project(points[:, :3], projection)
                order = np.argsort(uv[:,0])
                xs, ys = uv[order].T
                k = np.searchsorted(xs, u)
                if 0 < k < len(xs):
                    a, b = points[order[k-1:k+1],0]
                    if abs(a-b) <= 80.:
                        pred = float(np.interp(u, xs, ys))
            elif name == "rocker":
                axis = 1
                values = [hit([key],0,0) for key in ("fc","rc")]
                pred = min((s for s in values if s is not None), default=None)
            elif name == "lead":
                pred = hit(["fl","fcl"], fore)
            elif name == "trail":
                pred = hit(["rt"], aft)
            elif name in ("middle", "pillar"):
                if name == "middle":
                    a, b = hit(["fm","fcm"], aft), hit(["rm","rcm"], fore)
                else:
                    a, b = hit(["fp"], aft), hit(["rp"], fore)
                if a is not None and b is not None:
                    pred = .5*(a+b)
                    span = (b-a)*(1-2*fore)
            elif name == "bumper":
                axis, pred = 1, hit(["side"], 0, 0)
            elif name == "split":
                # Gate perimeter seen from behind. Use horizontal cuts on
                # both upright legs and vertical cuts along the base.
                if i <= 4:
                    pred = hit(["gate"], 0)
                elif i >= len(controls)-5:
                    pred = hit(["gate"], 1)
                else:
                    axis, pred = 1, hit(["gate"], 1, 0)
            elif name == "line":
                axis, pred = 1, hit(["strip"], 1, 0)
            elif name == "approach":
                axis, pred = 1, hit(["chin"], 1, 0)
            elif name == "departure":
                axis, pred = 1, hit(["base"], 1, 0)
            elif name == "inset":
                axis, pred = 1, hit(["base"], 0, 0)
            else:
                raise ValueError(name)
            target = (u,v)[axis]
            delta = None if pred is None else pred-target
            yield dict(feature=name, anchor=i+1, u_px=u, v_px=v, axis="uv"[axis],
                       projected_px=pred, delta_px=delta, projected_span_px=span)


def audit(parts, views, fits, project, out):
    ridges = {s:ridge(parts,s) for s in ("l","r")}
    for s,p in ridges.items():
        if len(p) < 20:
            raise ValueError("Cannot identify the lower crease on side "+s)
        np.savetxt(Path(out)/("ridge-"+s+".csv"), p, fmt="%.7f", delimiter=",",
                   header="x_mm,y_mm,z_mm,peak_slope", comments="")
    all_rows = []
    stats = {}
    for name, v in views.items():
        hand = v["hand"]
        summaries = {}
        for trial, result in fits[name].items():
            matrix = np.array(result["projection"])
            rows = list(cross_sections(parts, hand, v["trace"], matrix, ridges[hand], project))
            indices = defaultdict(list)
            for row in rows:
                indices[row["feature"]].append(row["delta_px"])
                all_rows.append(dict(view=name, camera=trial, **row))
            summaries[trial] = {}
            for kind, values in indices.items():
                d = np.array([x for x in values if x is not None])
                report = dict(total=len(values), recorded=len(d))
                if len(d):
                    report.update(median_px=float(np.median(d)), rms_px=float(np.mean(d*d)**.5),
                                  max_abs_px=float(np.max(abs(d))))
                summaries[trial][kind] = report
        stats[name] = summaries
    with open(Path(out)/"curves.csv","w",newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=list(all_rows[0]))
        writer.writeheader()
        writer.writerows(all_rows)
    return stats
