"""Local front crash-box foot orientation. See docs/STRUCTURE.md.

No absolute vehicle datums follow. Check the arrangement with photos
of both rail cutoffs on a separate US MY24 dual motor. Each four-point
camera fit is a consistency test with only two residual degrees of freedom.
"""

from pathlib import Path
import json
import runpy
import numpy as np
from scipy.optimize import least_squares
from scipy.spatial.transform import Rotation

grid = runpy.run_path(str(Path(__file__).with_name("front-grid.py")))

# Upper inner, upper outer, lower inner, lower outer. Local |Y| and
# nominal Z. No source measurement establishes the car-frame translation.
EARLY = np.array([[491, 584], [586, 572], [479, 401], [595, 411]], float)
MODEL = np.array([[480, 583], [594, 575], [490, 402], [578, 413]], float)
# Hand read in original 800 x 533. Stock 240410, LH image 2, RH image 4.
US = {
    "L": np.array([[203.66667, 261], [302.66667, 275.33333], [202.66667, 441.33333], [278.66667, 444.33333]]),
    "R": np.array([[526.66667, 300], [451.66667, 322.33333], [526.33333, 443], [470.33333, 453.33333]]),
}


def foot(lean=None, focus=None, standoff=5.0):
    # Photo 3 shows the beam upside down. The two notches face up.
    # Reorder the windows into installed order before unprojecting.
    mat, _, rear, _ = grid["calibration"](focus)
    a, b = rear([[414, 760], [1589, 762]])
    d = (b - a) / np.linalg.norm(b - a)
    right = np.array([[382, 715], [237, 705], [346, 488], [232, 503]])
    left = np.array([[1612, 717], [1761, 707], [1646, 486], [1763, 500]])
    one = mat([[421, 748], [511, 755], [1515, 732], [1605, 724]], [0, 0, -standoff])
    target = np.linalg.norm(one[0:2] - one[[3, 2]], axis=1)

    def back(q):
        n = np.array([-d[1], d[0], q])
        along = np.cross(n, d)
        along /= np.linalg.norm(along)

        def convert(coords):
            p = rear(coords, a, n) - a
            return np.column_stack((p @ d, p @ along))

        return convert(right), convert(left)

    def loss(v):
        x, y = back(v[0])
        return np.linalg.norm(y[[3, 2]] - x[[3, 2]], axis=1) - target

    if lean is None:
        fit = least_squares(loss, [-0.2])
        if not fit.success:
            raise RuntimeError("Lean could not be estimated")
        lean = float(fit.x[0])
    x, y = back(lean)
    local = np.column_stack(((y[:, 0] - x[:, 0]) / 2, (x[:, 1] + y[:, 1]) / 2))
    local[:, 1] -= local[:, 1].mean()
    if local[0, 1] < 0:
        local[:, 1] *= -1
    return {
        "lean": lean,
        "local_mm": local.round(3).tolist(),
        "span_ratio": ratio(local),
        "lower_pair_target_residual_mm": loss([lean]).round(2).tolist(),
    }


def ratio(p):
    return float(np.linalg.norm(p[0] - p[1]) / np.linalg.norm(p[2] - p[3]))


def pose(local, side, focal, center=(399.5, 266.0)):
    # Local right, down, depth. Test rigid poses with fixed principal
    # point and focal length. No projective warp or local scaling.
    pix = US[side]
    u = 1 if side == "L" else -1
    plane = (local - local.mean(0)) * [u, -1.0]
    points = np.column_stack((plane, np.zeros(4)))
    eye = np.asarray(center)
    distance = focal * np.linalg.norm(plane[0] - plane[2]) / np.linalg.norm(pix[0] - pix[2])
    guess = (pix.mean(0) - eye) * distance / focal

    def err(q):
        world = Rotation.from_rotvec(q[:3]).apply(points) + q[3:]
        projected = eye + focal * world[:, :2] / world[:, 2:]
        return (projected - pix).ravel()

    choices = []
    for pitch in (-0.45, 0.45):
        for yaw in (-0.45, 0.45):
            fit = least_squares(
                err,
                [pitch, yaw, 0, *guess, distance],
                bounds=([-1.4, -1.4, -0.8, -3000, -3000, 170], [1.4, 1.4, 0.8, 3000, 3000, 8000]),
            )
            if fit.success:
                choices.append(fit)
    best = min(choices, key=lambda t: t.cost)
    R = Rotation.from_rotvec(best.x[:3]).as_matrix()
    H = np.array([[focal, 0, eye[0]], [0, focal, eye[1]], [0, 0, 1]]) @ np.column_stack(
        (R[:, :2], best.x[3:])
    )
    error = np.linalg.norm(best.fun.reshape(4, 2), axis=1)
    return {
        "radial_rms_px": round(float(np.sqrt(np.mean(error**2))), 4),
        "max_px": round(float(error.max()), 4),
        "focal_px": focal,
        "normal": R[:, 2].round(5).tolist(),
        "projected_px": (pix + best.fun.reshape(4, 2)).round(2).tolist(),
    }, H


def study():
    checks = {}
    for side, pix in US.items():
        row = checks[side] = {"observed_px": pix.tolist(), "apparent_ratio": ratio(pix)}
        for stage, pat in (("earlier", EARLY), ("revised", MODEL)):
            row[stage] = [pose(pat, side, f)[0] for f in (400, 550, 700, 850, 1100, 1600)]
    return {
        "fit_verified": False,
        "datum_verified": False,
        "units": "mm",
        "old_local": EARLY.tolist(),
        "model_local": MODEL.tolist(),
        "early_ratio": ratio(EARLY),
        "model_ratio": ratio(MODEL),
        "projection": foot(),
        "sensitivity": {
            "upright": foot(0.0),
            "lean_minus_0_20": foot(-0.2),
            "flush": foot(standoff=0.0),
            "10mm": foot(standoff=10.0),
            "f1350": foot(focus=1350.0),
        },
        "checks": checks,
        "limits": "Unknown camera intrinsics, damaged loose donor and unverified correspondences. Ratios and image consistency only.",
    }


if __name__ == "__main__":
    print(json.dumps(study(), indent=2))
