#!/usr/bin/env python3
"""Offline, approximate three-view check on two MY22 test vehicles."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import sys

import numpy as np
from scipy.optimize import least_squares
from scipy.spatial.transform import Rotation

HERE = Path(__file__).resolve().parent


def rows(path):
    with path.open(newline="") as stream:
        return list(csv.DictReader(stream))


def table(path, records):
    with path.open("w", newline="") as stream:
        writer = csv.DictWriter(stream, fieldnames=records[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(records)


def pixels(row):
    return [[float(row[f"{view}_{axis}"] or "nan") for axis in "xy"]
            for view in ("front", "side", "rear")]


def camera(local, params, photo):
    yaw, tilt, roll, cx, cy, distance, scale, k1, k2 = params
    width, height = photo["width_px"], photo["height_px"]
    focal = photo["exif_focal_mm"] * scale * width / 22.3
    centre = np.array([width, height]) / 2
    # World X aft, Y right and Z up. In the left elevation X projects
    # to the right and Z upwards. Positive depth points into the vehicle.
    basis = np.array([[np.cos(yaw), np.sin(yaw), 0], [0, 0, -1],
                      [-np.sin(yaw), np.cos(yaw), 0]])
    view = local @ (Rotation.from_euler("x", tilt).as_matrix() @ basis).T
    rot = Rotation.from_euler("z", roll).as_matrix()[:2, :2]
    offset = distance * (np.array([cx, cy]) - centre) / focal
    uv = (view[:, :2] @ rot.T + offset) / (distance + view[:, [2]])
    rr = np.sum(uv * uv, axis=1)
    return centre + focal * uv * (1 + rr * (k1 + rr * k2))[:, None]


def project(world, params, data):
    local = world - data["centre_guess_mm"]
    return np.array([camera(local, p, c) for p, c in zip(params, data["cameras"])])


def calibrate(test, data, markers, pitch=50.52, focal_sigma=.046, depth_sigma=3.,
              fit_top=True):
    """Estimate independent camera poses, lens terms and tile centres.

    L4 lateral measurements are never passed to the optimizer. A run
    with fit_top=False drops the entire upper row from camera calibration.
    """
    spec = json.loads((HERE.parent / "tests.json").read_text())[test]
    plane = 860. + spec["axle_to_line_mm"]
    lab = [r for r in rows(HERE.parent / "lateral.csv") if r["test"] == test]
    usable = [r for r in markers if r["use_in_fit"] == "1" and (fit_top or r["level"] != "4")]
    uv = np.array([pixels(row) for row in usable]).transpose(1, 0, 2)
    row = np.array([int(r["level"]) - 1 for r in usable])
    index = np.array([int(r["index"]) for r in usable])
    x = plane + np.array(data["first_tile_offsets_mm"])[row] + index * pitch
    z = np.array(spec["levels_mm"])[row] - 12.5
    y = np.full(len(row), -838.)
    for level in range(3):
        key = f"L{level+1}_mm"
        pairs = sorted((plane + float(r["station_mm"]), -float(r[key])) for r in lab if r[key])
        mask = row == level
        y[mask] = np.interp(x[mask], *zip(*pairs))
    prior = np.column_stack([x, y, z])
    origin = np.array([[np.deg2rad(c["start_yaw_deg"]), -.09, 0., *c["start_origin_px"],
                        c["start_depth_mm"], 1., 0., 0.] for c in data["cameras"]])
    initial = (row < 3) & (index >= -14) & (index <= 15)

    def seed_error(args):
        params = args.reshape(3, 9)
        error = project(prior[initial], params, data) - uv[:, initial]
        return np.r_[error.ravel()/5.5, (params[:, 6]-1)/.002, params[:, 7]/.025, params[:, 8]/.05]

    seed = least_squares(seed_error, origin.ravel(), loss="soft_l1", x_scale="jac", max_nfev=400)
    n = len(row)
    spread = np.array([[2, 2*depth_sigma, 9], [2, depth_sigma, 5],
                       [2, depth_sigma, 3], [4, np.inf, 7]])[row]

    def error(args):
        params = args[:27].reshape(3, 9)
        points = args[27:].reshape(n, 3)
        image = (project(points, params, data) - uv) / .86
        return np.r_[image.ravel(), ((points-prior)/spread).ravel(),
                     (params[:, 6]-1)/focal_sigma, params[:, 7]/.1,
                     params[:, 8]/.2, params[:, 1]/.15, params[:, 2]/.05]

    def jacobian(args):
        # All cameras can be differenced together, then all tile centres.
        # Each observation depends on exactly one of each.
        base = error(args)
        jac = np.zeros((base.size, args.size))
        for axis in range(9):
            step = 1.e-3 if 3 <= axis <= 5 else 1.e-5
            trial = args.copy()
            trial[axis:27:9] += step
            slope = (error(trial) - base) / step
            for cam in range(3):
                i = np.r_[np.arange(2*n*cam, 2*n*(cam+1)), 9*n+cam+np.arange(5)*3]
                jac[i, cam*9+axis] = slope[i]
        for axis in range(3):
            trial = args.copy()
            trial[27+axis::3] += .0001
            slope = (error(trial) - base) / .0001
            i = np.arange(6*n)
            jac[i, 27 + (i % (2*n))//2*3 + axis] = slope[i]
            i = 6*n + np.arange(n)*3 + axis
            jac[i, 27+np.arange(n)*3+axis] = slope[i]
        return jac

    fit = least_squares(error, np.r_[seed.x, prior.ravel()], jac=jacobian, loss="soft_l1",
                        f_scale=1.65, x_scale="jac", max_nfev=100, ftol=1.e-7)
    if not seed.success or not fit.success:
        raise RuntimeError(f"{test} calibration did not converge")
    params = fit.x[:27].reshape(3, 9)
    points = fit.x[27:].reshape(n, 3)
    residual = project(points, params, data) - uv
    return params, {"views": params.tolist(), "n_markers": n,
                    "rms_per_coordinate_px": np.sqrt(np.mean(residual**2)).item(),
                    "rms_by_camera_uv_px": np.sqrt(np.mean(residual**2, axis=1)).tolist(),
                    "max_absolute_px": np.abs(residual).max().item()}


def triangulate(uv, params, data):
    def error(point):
        predicted = project(point[None, :], params, data)[1:, 0]
        return (predicted - uv).ravel()
    sol = least_squares(error, np.array([3320., -835., 980.]))
    if not sol.success or not np.isfinite(sol.x).all():
        raise ValueError("Stereo point fit failed")
    return sol.x, np.max(np.abs(sol.fun)).item()


def panels(path):
    if path is None:
        return {}
    sys.path.insert(0, str(HERE.parents[1]))
    from p2_geometry import glb
    names = ["panels-" + k + "-l" for k in ("front-door", "rear-door", "rear-quarter-and-roof-rail",
                                             "charge-flap", "front-fender")]
    geometry = {obj.id: obj.solid() for obj in glb(path) if obj.id in names}
    if not {"panels-rear-door-l", "panels-charge-flap-l", "panels-front-door-l"} <= geometry.keys():
        raise ValueError("Expected installed left-side panels and charge flap")
    return geometry


def outboard(geometry, point):
    x, y, z = point
    hits = [(h.position[1], key) for key, body in geometry.items()
            for h in body.ray_cast([x, -1200., z], [x, -600., z])]
    if hits:
        first, key = min(hits)
        return {"model_skin": key, "model_y_mm": round(first, 3),
                "outward_difference_mm": round(y - first, 3)}
    return {"model_skin": "", "model_y_mm": "", "outward_difference_mm": ""}


def checksum(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--glb", type=Path, help="Compare panel Y on the installed GLB at reconstructed X,Z.")
    parser.add_argument("--photos", type=Path, help="Also verify the six local JPEGs (NNNNN-00N.jpg).")
    opts = parser.parse_args()
    root = opts.out
    if root.exists() and (not root.is_dir() or any(root.iterdir())):
        raise ValueError("Choose a new or empty output directory")
    geometry = panels(opts.glb)
    data = json.loads((HERE / "views.json").read_text())
    variants = {"baseline": {}, "no_upper_row": {"fit_top": False}, "pitch_50": {"pitch": 50.},
                "pitch_51": {"pitch": 51.}, "loose_xy": {"depth_sigma": 8.},
                "lens_tight": {"focal_sigma": .01}}
    report = {"units": "mm", "fit_verified": False,
              "scope": "Approximate MY22 registration. Laboratory constraints also informed the model. No MY24 tolerance.",
              "camera_fields": ["yaw_rad", "tilt_rad", "roll_rad", "cx_px", "cy_px", "distance_mm",
                                "focal_multiplier", "radial_k1", "radial_k2"],
              "inputs": {str(f.relative_to(HERE.parent)): checksum(f) for f in (
                  HERE / "tiles.csv", HERE / "views.json", HERE.parent / "tests.json",
                  HERE.parent / "lateral.csv")}, "verified_photos": bool(opts.photos),
              "model_sha256": checksum(opts.glb) if opts.glb else None, "tests": {}}
    points = []
    for test, meta in data.items():
        if opts.photos:
            for view in meta["cameras"]:
                photo = opts.photos / f"{test}-{view['photo']:03d}.jpg"
                if checksum(photo) != view["sha256"]:
                    raise ValueError(f"Unexpected photograph: {photo}")
        markers = [r for r in rows(HERE / "tiles.csv") if r["test"] == test]
        keys = [(r["level"], r["index"]) for r in markers]
        if len(keys) != len(set(keys)):
            raise ValueError("Duplicate tile label")
        estimates = {}
        record = report["tests"][test] = {}
        for name, settings in variants.items():
            estimates[name], record[name] = calibrate(test, meta, markers, **settings)
        targets = [("L4", str(r["index"]), pixels(r)[1:], r["use_in_fit"]) for r in markers if r["level"] == "4"]
        targets.extend(("landmark", key, uv, "0") for key, uv in meta["side_rear_picks_px"].items())
        for kind, key, uv, included in targets:
            runs = [triangulate(uv, model, meta) for model in estimates.values()]
            point, err = runs[0]
            spread = np.ptp(np.array([r[0] for r in runs]), axis=0)
            record = {"test": test, "type": kind, "id": key, "used_in_baseline": int(included),
                      "x_mm": round(point[0], 3), "y_mm": round(point[1], 3), "z_mm": round(point[2], 3),
                      "max_reprojection_px": round(err, 3), "flag": "review" if err > 3. else "",
                      "span_x_mm": round(spread[0], 3), "span_y_mm": round(spread[1], 3),
                      "span_z_mm": round(spread[2], 3)}
            points.append({**record, **outboard(geometry, point)})
        base = report["tests"][test]["baseline"]
        print(test, base["n_markers"], "markers. RMS per image coordinate",
              round(base["rms_per_coordinate_px"], 3), "px")
    root.mkdir(parents=True, exist_ok=True)
    table(root / "triangulated.csv", points)
    (root / "calibration.json").write_text(json.dumps(report, indent=2, allow_nan=False) + "\n")


if __name__ == "__main__":
    main()
