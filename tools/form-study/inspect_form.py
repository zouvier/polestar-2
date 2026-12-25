"""Register the installed stock GLB to five photographs. All residuals are pixels."""
import argparse
import json
from pathlib import Path
import sys

import numpy as np
from scipy.optimize import least_squares
from scipy.spatial import ConvexHull

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from p2_geometry import glb, require, sha256
import trace_checks

TARGET = np.array([2303., 0., 735.])
VIEWS = json.loads((HERE / "views.json").read_text())


def names(side):
    other = "l" if side == "r" else "r"
    return {
        "forward": ["front-wheels-front-centre-cap-"+side],
        "aft": ["rear-wheels-rear-centre-cap-"+side],
        "wheelF": ["front-wheels-front-performance-rim-"+side],
        "wheelR": ["rear-wheels-rear-performance-rim-"+side],
        "rubberF": ["front-wheels-front-tyre-"+side],
        "rubberR": ["rear-wheels-rear-tyre-"+side],
        "rubberOpp": ["front-wheels-front-tyre-"+other],
        "rubberFar": ["rear-wheels-rear-tyre-"+other],
        "antenna": ["body-roof-antenna"],
        "front": ["panels-front-bumper-cover", "cladding-lower-front-lip"],
        "bumper": ["panels-rear-bumper-cover"],
        "roof": ["panels-roof-leading-panel", "panels-roof-header", "greenhouse-plus-panoramic-glass"],
        "wing": ["mirrors-"+name+"-"+side for name in ("housing", "lower-shroud", "indicator")],
        "mirrorNear": ["mirrors-reflector-"+side, "mirrors-housing-"+side],
        "mirrorFar": ["mirrors-reflector-"+other, "mirrors-housing-"+other],
        "gripF": ["handles-front-door-pull-"+side],
        "gripR": ["handles-rear-door-pull-"+side],
        "archF": ["cladding-front-wheel-flare-"+side],
        "archR": ["cladding-rear-wheel-flare-"+side],
        "sill": ["cladding-lower-sill-"+side],
        "quarter": ["door-frames-rear-door-quarter-applique-"+side],
        "head": ["headlights-headlamp-cover-"+side],
        "flap": ["panels-charge-flap-l"],
        "tail": ["tail-lamps-outer-tail-lamp-cover-"+side],
        "opposite": ["tail-lamps-outer-tail-lamp-cover-"+other],
        "pane": ["greenhouse-heated-rear-glass"],
        "blade": ["tail-lamps-liftback-upper-light-"+side],
        "bladeR": ["tail-lamps-liftback-upper-light-"+other],
        "bar": ["tail-lamps-liftback-light-bar"],
        "star": ["badges-hatch-star-a", "badges-hatch-star-b"],
        "lid": ["panels-liftback"],
        "stop": ["tail-lamps-liftback-high-stop-lens"],
        "lens": ["rear-bumper-rear-reflex-lens-"+side],
        "lensR": ["rear-bumper-rear-reflex-lens-"+other],
        "reflex": ["rear-bumper-reflector-bezel-"+side],
        "reflexR": ["rear-bumper-reflector-bezel-"+other],
        "tow": ["rear-bumper-rear-tow-eye-cap-r"],
        "valance": ["cladding-lower-rear-valance"],
    }


def clouds(parts, side):
    groups = {}
    for key, labels in names(side).items():
        pts = np.vstack([parts[x].vertices for x in labels])
        if key in ("aft", "forward"):
            pts = .5*(pts.min(axis=0, keepdims=True) + pts.max(axis=0, keepdims=True))
        else:
            if key in ("wheelF", "wheelR"):
                # Front lip of the rim. The barrel is hidden behind the tire.
                y = np.abs(pts[:, 1])
                pts = pts[y > y.max()-18.]
            pts = pts[ConvexHull(pts).vertices]
        groups[key] = pts
    return groups


def camera(values, view):
    az, el, roll = np.deg2rad(values[:3])
    tx, ty, focal, distance = values[3:]
    x, y, z = np.array([[np.cos(az), np.sin(az), 0.], [-np.sin(az), np.cos(az), 0.], [0, 0, 1.]])
    f = y*np.cos(el) - z*np.sin(el)
    up = y*np.sin(el) + z*np.cos(el)
    a = x*np.cos(roll) + up*np.sin(roll)
    b = x*np.sin(roll) - up*np.cos(roll)
    px, py = .5*np.array(view["grid"])
    centre = TARGET-distance*(f + a*(tx-px)/focal + b*(ty-py)/focal)
    rows = np.array([px*f + a*focal, py*f + b*focal, f])
    return np.column_stack((rows, -rows@centre))


def project(p, matrix):
    uvw = p@matrix[:, :3].T + matrix[:, 3]
    return uvw[..., :2]/uvw[..., 2:]


def box(k, points, matrix):
    xy = project(points, matrix)
    if k in ("forward", "aft"):
        return xy[0]
    return np.r_[xy.min(axis=0), xy.max(axis=0)]


def fit(groups, view, scale=None):
    initial = np.array(view["camera"], float)
    by_id = {}
    for k, raw in view["control"].items():
        source = np.array(raw, float)
        # Standardisation is for fitting only. We have no measured variances.
        weight = dict(wheelF=2.9, wheelR=2.9, forward=1.9, aft=1.9, roof=6, antenna=6)
        by_id[k] = (source, np.isfinite(source), weight.get(k, 4.5))

    def parameters(q):
        return np.r_[q[:5], scale*initial[5], q[-1]] if scale else q

    def residual(q):
        v = parameters(q)
        mat = camera(v, view)
        errors = [v[2]/1.7, (v[1]-initial[1])/8.]
        if not scale:
            errors.append(np.log(v[5]/initial[5])/.55)
        for key, (target, ok, width) in by_id.items():
            diff = box(key, groups[key], mat)-target
            errors.extend((diff[ok]/width).tolist())
        return errors

    start = initial.copy()
    span = np.array([19., 18., 5., 130., 130.])
    low = np.r_[start[:5]-span, initial[5:]*.27]
    high = np.r_[start[:5]+span, initial[5:]*3.6]
    if scale:
        start[-1] *= scale
        start, low, high = (np.delete(d, 5) for d in (start, low, high))
    result = least_squares(residual, start, bounds=(low, high), x_scale="jac", loss="soft_l1")
    require(result.success and not result.active_mask.any(), [result.message, result.x])
    v = parameters(result.x)
    mat = camera(v, view)

    def observations(name):
        output = {}
        for k, target in view[name].items():
            xy = box(k, groups[k], mat)
            diff = [float(y-x) if x is not None else None for x, y in zip(target, xy)]
            output[k] = dict(projected=xy.tolist(), delta_px=diff)
        return output

    return dict(parameters=v.tolist(), projection=mat.tolist(), control=observations("control"),
                features=observations("features"))


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("root", type=Path)
    p.add_argument("--output", type=Path)
    args = p.parse_args()
    mesh = args.root/"vehicle.glb"
    out = args.output or args.root/"references/form-study"
    out.mkdir(parents=True, exist_ok=True)
    selected = set(label for side in "rl" for labels in names(side).values() for label in labels)
    selected.update(label for side in "rl" for label in trace_checks.labels(side).values())
    parts = {item.id: item for item in glb(mesh) if item.id in selected}
    require(parts.keys() == selected, sorted(selected-parts.keys()))
    groups = {side: clouds(parts, side) for side in "rl"}
    rows = {}
    for key, v in VIEWS.items():
        rows[key] = {str(s or "fit"): fit(groups[v["hand"]], v, s) for s in (None, .8, 1., 1.2)}
        print(key, np.round(rows[key]["fit"]["parameters"], 3))
        for group in ("control", "features"):
            for name, row in rows[key]["fit"][group].items():
                print("C" if group == "control" else "H", name, np.round(np.array(row["delta_px"], float), 1))
    curves = trace_checks.audit(parts, VIEWS, rows, project, out)
    data = dict(vehicle_sha256=sha256(mesh), fit_verified=False, views=rows, curves=curves,
                inputs_sha256=sha256(HERE/"views.json"),
                note="Uncalibrated camera. Manually read photo controls. Delta in pixels is model minus photo.",
                parameters=["azimuth_deg", "elevation_deg", "roll_deg", "target_x_px", "target_y_px",
                            "focal_px", "target_depth_mm"])
    (out/"projection.json").write_text(json.dumps(data, indent=2)+"\n")


if __name__ == "__main__":
    main()
