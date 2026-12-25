#!/usr/bin/env python3
"""Rectify donor display photos. Estimate separate standoff and case screw patterns.
Uses numeric picks only. No vehicle fit, inter-year identity or tolerance claim.
"""

from pathlib import Path
import json
import numpy as np
from scipy.optimize import least_squares
from scipy.spatial.transform import Rotation

views = json.loads(Path(__file__).with_name("observations.json").read_bytes())
sources = list(views)
initial = np.array(
    [
        # image-space rotation vector, origin xy in camera mm, depth, focal px
        [0.25, 0.0, 0.0, 2.0, 3.0, 982.0, 6132.0],
        [0.18, 0.09, 0.01, 4.0, 1.0, 998.0, 6132.0],
        [-0.21, 0.01, 0.0, 2.0, 7.0, 423.0, 760.0],
        [-0.60, 0.08, 0.02, -8.0, 20.0, 496.0, 1040.0],
    ]
)
fields = (
    "case_width",
    "case_height",
    "active_vertical_offset",
    "standoff_pitch_y",
    "standoff_pitch_z",
    "standoff_center_down",
    "standoff_depth",
    "screw_pitch_y",
    "screw_pitch_z",
    "screw_center_down",
    "screw_depth",
    "screw_center_right",
)


def rect(width, height, centre_down):
    return np.array(
        [
            [-width / 2, centre_down - height / 2],
            [width / 2, centre_down - height / 2],
            [-width / 2, centre_down + height / 2],
            [width / 2, centre_down + height / 2],
        ]
    )


def lines(row, width, height, centre, depth):
    sides = np.asarray(row["sides"])
    ends = np.asarray(row["ends"])
    uv = np.vstack((sides[:, [1, 0]], sides[:, [2, 0]], ends[:, [0, 1]], ends[:, [0, 2]]))
    plane = row["calibrate"](uv, depth)
    n, m = len(sides), len(ends)
    return np.r_[
        plane[: 2 * n, 0] - np.repeat([-width / 2, width / 2], n),
        plane[2 * n :, 1] - np.repeat([centre - height / 2, centre + height / 2], m),
    ]


def camera(source, params, radial):
    cx, cy = np.asarray(source["pixels"]) * 0.5
    rotation = Rotation.from_rotvec(params[:3]).as_matrix()
    translation = params[3:6]
    eye = -rotation.T @ translation

    def calibrate(pixels, depth):
        uv = (np.asarray(pixels) - [cx, cy]) / params[6]
        uv /= 1 + radial * (uv**2).sum(axis=1, keepdims=True)
        rays = np.column_stack([uv, np.ones(len(uv))]) @ rotation
        return eye[:2] + rays[:, :2] * ((-depth - eye[2]) / rays[:, 2:3])

    return dict(source, calibrate=calibrate)


def solve(diagonal=11.15, sensor=23.6, glass=1.3, radial=0.0, delta=0.0, omit=None, start=None):
    aw, ah = diagonal * 25.4 * np.array([0.6, 0.8])
    # Both Nikon views retain EXIF focal length and full 3:2 framing.
    # Let the two other cameras solve their independent effective field of view.
    fpx = np.array(
        [v["pixels"][0] * v["exif_focal_mm"] / sensor if v["exif_focal_mm"] else 0 for v in views.values()]
    )
    indices = [i for i in range(len(sources)) if i != omit]

    def measurements(params, get_views=False):
        w, h, cy, wy, hz, off, d, sw, sh, so, sd, sx = params[:12]
        candidates = {}
        residuals = []
        for k, i in enumerate(indices):
            key = sources[i]
            cam = params[12 + 7 * k : 19 + 7 * k]
            row = camera(views[key], cam, radial if i <= 1 else 0)
            candidates[key] = row
            invert = row["calibrate"]
            if fpx[i]:
                residuals.append(np.array([(cam[-1] - fpx[i]) / (0.015 * fpx[i])]))
            sigma = [0.43, 0.50, 0.95, 1.2][i]
            residuals.append(lines(row, w, h, 0, 0.0 if i == 0 else delta) / sigma)
            if i == 0:
                side = np.asarray(row["active_width"])
                for x, s in ((1, -1), (2, 1)):
                    residuals.append((invert(side[:, [x, 0]], -glass)[:, 0] - s * aw / 2) / 0.33)
                residuals.append((invert(row["active_bottom"], -glass)[:, 1] - ah / 2 - cy) / 0.33)
            else:
                residuals.append(((invert(row["posts"], d) - rect(wy, hz, off)) / sigma).ravel())
                residuals.append(((invert(row["screws"], sd) - rect(sw, sh, so) - [sx, 0.0]) / sigma).ravel())
        return candidates if get_views else np.concatenate(residuals)

    seed = (
        np.r_[[214, 270, 0, 100, 168, 4, 29, 148, 178, 15, 12, -2], initial[indices].flatten()]
        if start is None
        else start
    )
    result = least_squares(measurements, seed, loss="soft_l1", x_scale="jac", max_nfev=280)
    if not result.success:
        raise RuntimeError(result.message)
    return result, measurements(result.x, True)


def main():
    result, maps = solve()
    values = result.x[:12]

    def summarize(arr):
        return dict(zip(fields, np.round(arr[:12], 3).tolist(), strict=True))

    print("Estimates in mm", summarize(values))
    print("RMS of weighted residuals", round(float(np.sqrt(np.mean(result.fun**2))), 3))
    for i, (name, row) in enumerate(maps.items()):
        params = result.x[12 + 7 * i : 19 + 7 * i]
        print(name, "estimated focal pixels", round(params[6], 1))
        for key, d in (
            ("mark", 0.0),
            ("posts", values[6]),
            ("screws", values[10]),
            ("bushings", values[6] - 3.0),
            ("sockets", values[6] - 4.0),
            ("clips", values[6] + 7.0),
            ("arm", values[6]),
        ):
            if key in row:
                q = row["calibrate"](row[key], d)
                print(" ", key, "screen right and down", np.round(q, 2).tolist())
    cases = [values]
    for change in (
        dict(glass=0.0),
        dict(glass=3.0),
        dict(sensor=23.0),
        dict(sensor=24.2),
        dict(radial=-0.25),
        dict(radial=0.25),
        dict(delta=-3.0),
        dict(delta=3.0),
        dict(diagonal=11.10),
        dict(diagonal=11.20),
        dict(omit=2),
        dict(omit=3),
    ):
        q, _ = solve(**change, start=None if "omit" in change else result.x)
        cases.append(q.x[:12])
    print("One-factor sensitivity. Not statistical or manufacturing limits.")
    print("Min", summarize(np.min(cases, axis=0)))
    print("Max", summarize(np.max(cases, axis=0)))


if __name__ == "__main__":
    main()
