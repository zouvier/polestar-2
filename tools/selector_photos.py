"""Selector plate ratios in two views of the same MY24 part. All lengths use
a 244.64 mm panel length and 156.64 mm front width. The listing has no
ruler or vehicle datums. Range across camera choices is not a tolerance.
"""

import numpy as np
from scipy.optimize import least_squares
from scipy.spatial.transform import Rotation
from p2_geometry import require

# Left to right screen u, outer edges at top and bottom, in original pixels.
upper = np.array(
    [
        [680, 48, 490],
        [640, 52, 486],
        [590, 57, 482],
        [540, 62, 476],
        [490, 68, 470],
        [440, 74, 464],
        [390, 81, 456],
        [340, 88, 449],
        [290, 97, 442],
        [240, 105, 433],
        [190, 115, 423],
        [140, 125, 412],
        [90, 138, 399],
        [65, 147, 388],
    ]
)
lower = np.array(
    [
        [83, 35, 477],
        [125, 39, 471],
        [175, 44, 465],
        [225, 51, 459],
        [275, 57, 452],
        [325, 64, 443],
        [375, 72, 435],
        [425, 80, 427],
        [475, 88, 417],
        [525, 97, 407],
        [575, 106, 397],
        [625, 116, 385],
        [675, 126, 373],
        [705, 135, 364],
    ]
)


# Uniform drawing factor from the dial-to-letter and tail observations.
# Control coordinates for the pinhole camera are in pre-scale sketch units.
SCALE = 0.88
CENTRE = np.array([1782.5 + 107.5 * SCALE, 0.0])


def pose(which, f):
    direction = 1 if which == "under" else -1
    control = lower if direction > 0 else upper
    front = np.array([[66, 33], [72, 480]]) if direction > 0 else np.array([[719, 50], [713, 488]])
    rear = np.array([746, 246]) if direction > 0 else np.array([29, 266])
    origin = np.array([400.0, 266.5])
    start = [0, 0, 0, (control[6, 0] - 400) / 2.44, (control[6, 1:].mean() - 266) / 2.44, f / 2.44]

    def mount(unknown):
        r = Rotation.from_rotvec(unknown[:3]).as_matrix() @ np.diag([direction, 1, direction])

        def project(x, y, z=0.0):
            v = np.stack(np.broadcast_arrays(x, y, z), -1) @ r.T + unknown[3:]
            p = v[..., :2] / v[..., 2, None]
            return origin + f * p

        return project

    def cost(unknown):
        project = mount(unknown)
        x = np.linspace(-139, 139, 281)
        # Use the centreline, not an assumed taper, to register lateral position.
        mid = project(x, x * 0)[::direction]
        measure = control[:, 1:].mean(1)
        return np.r_[
            (project(-139, np.array([-89, 89])) - front).ravel(),
            (project(139, 0) - rear),
            (np.interp(control[:, 0], *mid.T) - measure),
            np.array(unknown[:2]) * 6,
        ]

    opt = least_squares(cost, start)
    pr = mount(opt.x)

    def recover(u, v, z=0):
        return least_squares(lambda xy: pr(*xy, z / SCALE) - [u, v], [0, 0]).x * SCALE + CENTRE

    require(opt.success and np.sqrt(np.mean(opt.fun**2)) < 1.0, "Selector outline pose failed")
    return pr, recover


# Original underside image, in order front left, front right, rear left, rear right.
holes = np.array([[264, 165], [265, 331], [546, 165], [547, 329]])
photo = "https://cdn.pacificmotors.com/parts/306598125625/transmission-shifter-gear-selector-lever-switch-w-trim-32335832-polestar-2-2024-"
refs = [
    {"url": photo + "5.jpg", "sha256": "7cc602e91ac221b15192b2daa2edcb4625fc4df4f12c258a896d8d398781af11"},
    {"url": photo + "6.jpg", "sha256": "d26e0effa0c8eab07cd821582d5f7acb7f24d5dd10763deb4a74d9240662ae27"},
]


def check_plate(centers):
    """The centreline and extremities constrain the pose, not the sleeve positions."""
    results = []
    spans = []
    old = np.array([[x, y, 568.0] for x in [1838.0, 1938.0] for y in [-44.0, 44.0]])
    for f in [640, 880, 1200, 1600]:
        project, recover = pose("under", f)

        def error(xyz, previous=False):
            midpoint = np.array([1890.0, 0.0, 597.0]) if previous else np.r_[CENTRE, 597.72]
            pred = project(*((xyz - midpoint) / (1.0 if previous else SCALE)).T)
            return float(np.sqrt(np.mean(np.sum((pred - holes) ** 2, 1))))

        before, after = error(old, True), error(centers)
        require(after < 11 and before > 33 and 3 * after < before, "Sleeve registration inconsistent")
        # No scale or direct depth information. Move the observed plane
        # through a range of trial recesses before inspecting its span.
        for depth in [13, 21, 29]:
            points = np.array([recover(u, v, -depth) for u, v in holes])
            spans.append([(points[2:, 0] - points[:2, 0]).mean(), (points[1::2, 1] - points[::2, 1]).mean()])
        _, above = pose("top", f)
        dial = above(656, 270, 20)
        letters = np.array([above(u, 306, 3) for u in (318, 301, 284)])
        require(1776 < dial[0] < 1786 and np.abs(dial[1]) < 2, "Incorrect top orientation")
        require(np.all(np.diff(letters[:, 0]) > 5.0) and np.all(letters[:, 1] > 10), "Letter layout reversed")
        results.append(
            dict(
                focal_px=f,
                updated_rms_px=after,
                previous_rms_px=before,
                dial_xy_mm=dial.tolist(),
                letter_x_mm=letters[:, 0].tolist(),
            )
        )
    return dict(
        sources=refs,
        length_assumed_mm=278.0 * SCALE,
        width_assumed_mm=178.0 * SCALE,
        depth_trials_mm=[13.0, 21.0, 29.0],
        span_xy_min_mm=np.min(spans, 0).tolist(),
        span_xy_max_mm=np.max(spans, 0).tolist(),
        projections=results,
        scope="Sensitivity to focal length and recess depth. Same loose part, observed points used in design. No vehicle datum or independent scale.",
    )
