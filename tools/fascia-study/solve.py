"""Fit an approximate perspective camera to exterior landmarks, then inspect nose details.
The result describes agreement with the selected photograph in pixels only.
"""
import argparse
import json
from pathlib import Path
import sys

import numpy as np
from scipy.optimize import least_squares
from scipy.spatial import ConvexHull
from scipy.spatial.transform import Rotation

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from p2_geometry import glb, require, sha256

IDS = {
    "roof": ["greenhouse-plus-panoramic-glass", "panels-roof-leading-panel", "panels-roof-header"],
    "glass": ["greenhouse-windscreen"], "bumper": ["panels-front-bumper-cover"],
    "nose": ["panels-nose-header"], "hood": ["panels-hood"],
    "star": ["badges-nose-star-a", "badges-nose-star-b"],
    "zone": ["smartzone-smartzone-face"], "grille": ["smartzone-lower-shield-surround"],
    "camera": ["smartzone-pilot-optic"], "lid": ["smartzone-sensor-cover"],
    "eye": ["front-bumper-front-tow-eye-cap-r"], "badge": ["smartzone-performance-plaque"],
    "lower": ["front-bumper-lower-grille-duct"], "lip": ["cladding-lower-front-lip"]
}
for side in "rl":
    for k, name in [("front", "front-wheels-front-tyre"), ("rear", "rear-wheels-rear-tyre"),
                    ("lamp", "headlights-headlamp-cover"), ("fog", "front-bumper-fog-bezel"),
                    ("beam", "front-bumper-fog-lamp"), ("sensor", "front-bumper-inner-parking-sensor")]:
        IDS[k+"-"+side] = [name+"-"+side]
    IDS["mirror-"+side] = ["mirrors-"+s+"-"+side for s in ("housing", "indicator", "lower-shroud")]


def vertices(parts):
    result = {}
    for k, group in IDS.items():
        combined = np.vstack([parts[label].vertices for label in group])
        result[k] = combined[ConvexHull(combined).vertices]
    return result


def projection(values, view):
    distance, lateral, height, yaw, pitch, roll, focus = values
    centre = np.array([-distance, lateral, height])
    # Source +X points away from the viewer. +Y is image left and +Z is up.
    m = Rotation.from_euler("ZYX", [yaw, pitch, roll], degrees=True).as_matrix().T
    h = np.r_[m[0], -m[0]@centre]
    u = h*view["grid"][0]/2.-focus*np.r_[m[1], -m[1]@centre]
    v = h*view["grid"][1]/2.-focus*np.r_[m[2], -m[2]@centre]
    return np.array([u, v, h])


def bounds(points, camera):
    p = points @ camera[:, :3].T + camera[:, 3]
    projected = p[:, :2]/p[:, 2:]
    return np.r_[projected.min(0), projected.max(0)]


def fit(groups, view, factor=None):
    prior = view["focal_px"]*(factor or 1.)
    start = np.r_[view["position"], [0., 0., 0., prior]]
    start[0] *= factor or 1.
    observations = {k: np.array(a, float) for k, a in view["body"].items()}

    def delta(q):
        camera = projection(q, view)
        errors = []
        for k, target in observations.items():
            xy = bounds(groups[k], camera)
            variance = dict(glass=10., roof=5., bumper=6.)
            diff = (xy-target)/variance.get(k.split("-")[0], 4.)
            errors.extend(diff[np.isfinite(target)])
        return errors+[q[1]/260., q[5]/.7, (q[-1]-prior)/(prior*(.28 if factor is None else .00001))]

    result = least_squares(delta, start, x_scale="jac", loss="soft_l1",
                           bounds=([2000., -900., -150., -8., -12., -2., 1300.],
                                   [35000., 900., 2700., 8., 12., 2., 18000.]))
    require(result.success and min(result.active_mask) == 0 and max(result.active_mask) == 0, result.message)
    camera = projection(result.x, view)

    def observed(group):
        items = {}
        for k, target in view[group].items():
            xy = bounds(groups[k], camera)
            delta = [float(v-x) if x is not None else None for v, x in zip(xy, target)]
            items[k] = dict(box_px=xy.tolist(), model_minus_photo_px=delta)
        return items
    return dict(parameters=result.x.tolist(), projection=camera.tolist(), controls=observed("body"),
                features=observed("detail"))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    vehicle = args.root/"vehicle.glb"
    folder = args.output or args.root/"references/fascia-study"
    folder.mkdir(parents=True, exist_ok=True)
    selected = set(sum(IDS.values(), []))
    parts = {p.id: p for p in glb(vehicle) if p.id in selected}
    require(parts.keys() == selected, sorted(selected-parts.keys()))
    groups = vertices(parts)
    views = json.loads((HERE/"views.json").read_text())
    rows = {key: {str(scale or "fit"): fit(groups, v, scale) for scale in [None, .8, 1., 1.2]}
            for key, v in views.items()}
    out = dict(vehicle_sha256=sha256(vehicle), fit_verified=False,
               note="Perspective registration, uncalibrated cameras, trial models and hand estimates.",
               angles="yaw pitch roll ZYX degrees", views=rows)
    (folder/"projection.json").write_text(json.dumps(out, indent=2)+"\n")
    for k, cases in rows.items():
        print(k, "camera", np.round(cases["fit"]["parameters"], 3))
        for group in ("controls", "features"):
            for name, item in cases["fit"][group].items():
                print(name, np.round(np.array(item["model_minus_photo_px"], float), 1))


if __name__ == "__main__":
    main()
