"""Reproduce the charging-tray photo estimates offline from the recorded picks.

The cut edges and the registration grid do not occupy the same plane.
The second and third photographs are normalized to the assumed main
outline. They constrain feature ratios, not independent dimensions.
No installation angle, engagement or tolerance is measured here.
"""

import argparse
import json
from hashlib import sha256
from pathlib import Path

import numpy as np
from scipy.optimize import least_squares
from scipy.spatial.transform import Rotation

# Loose 31689535 bottom, original 1920 x 1080. Points on printed lines
# picked directly in the saved file. Centre is intersection (45,35).
grid = [
    (20, 3, 739, 1),
    (20, 4, 894, 5),
    (20, 5, 1049, 11),
    (20, 6, 1199, 15),
    (20, 7, 1350, 19),
    (20, 8, 1502, 24),
    (20, 9, 1651, 28),
    (20, 10, 1803, 34),
    (25, -1, 47, 72),
    (25, 0, 218, 78),
    (25, 1, 389, 83),
    (25, 2, 556, 88),
    (25, 3, 724, 94),
    (25, 4, 890, 98),
    (25, 5, 1056, 103),
    (25, 6, 1220, 108),
    (25, 7, 1384, 113),
    (25, 8, 1545, 118),
    (25, 9, 1709, 123),
    (25, 10, 1863, 128),
    (30, 0, 157, 186),
    (30, 1, 340, 190),
    (30, 2, 521, 195),
    (30, 4, 885, 204),
    (30, 5, 1063, 209),
    (30, 6, 1240, 212),
    (30, 7, 1416, 217),
    (30, 8, 1591, 221),
    (30, 9, 1766, 226),
    (35, 0, 89, 309),
    (35, 1, 288, 314),
    (35, 2, 487, 319),
    (35, 6, 1266, 337),
    (35, 7, 1456, 340),
    (35, 8, 1641, 344),
    (35, 9, 1830, 350),
    (40, 0, 9, 457),
    (40, 1, 227, 462),
    (40, 2, 442, 465),
    (40, 6, 1292, 480),
    (40, 7, 1501, 486),
    (40, 8, 1706, 492),
    (40, 9, 1908, 496),
    (45, 1, 146, 636),
    (45, 2, 390, 645),
    (45, 6, 1332, 659),
    (45, 7, 1561, 664),
    (45, 8, 1791, 666),
    (50, 1, 56, 860),
    (50, 2, 322, 864),
    (50, 6, 1372, 876),
    (50, 7, 1621, 879),
    (50, 8, 1873, 880),
]
g = np.array(grid, float)
mm = (g[:, [1, 0]] - [4, 35]) * [50, 10]
img = g[:, 2:]
s = np.array([[563.0, 326.0], [1235.0, 339.0], [1331.0, 934.0], [419.0, 925.0]])
tabs = np.array([[475.0, 985.0], [546.0, 986.0], [1201.0, 995.0], [1272.0, 996.0]])
c = np.array([960.0, 540.0])


def fit(lens, p=img, use=slice(None)):
    def reproject(q):
        f, k, t, a = q[0], q[1], q[2:5], q[5:8]
        R = Rotation.from_rotvec(a).as_matrix()
        d = (mm @ R[:, :2].T) + t
        uv = d[:, :2] / d[:, 2:3]
        return f * uv * (1 + k * (uv**2).sum(1, keepdims=True)) + c

    q0 = [1520.0, 0.0, -20.0, -50.0, 380.0, -0.69, 0.0, 0.0]

    def residual(q):
        z = np.array(q)
        z[1] *= int(lens)
        return reproject(z) - p

    o = least_squares(lambda z: residual(z)[use].ravel(), q0, loss="soft_l1", f_scale=2.3)
    q = o.x.copy()
    q[1] *= int(lens)
    d = np.linalg.norm(residual(q).reshape(-1, 2), axis=1)
    return q, d


def rectify(q, p, h=0.0):
    f, k, t, a = q[0], q[1], q[2:5], q[5:8]
    R = Rotation.from_rotvec(a).as_matrix()
    m = R.T @ t
    uv = (p - c) / f
    u = uv
    for _ in range(16):
        u = uv / (1 + k * (u**2).sum(1, keepdims=True))
    ray = np.c_[u, np.ones(len(p))] @ R
    return ray[:, :2] * ((m[2] - h) / ray[:, 2:3]) - m[:2]


def dims(q, h):
    pts = rectify(q, s, h)
    return np.linalg.norm(pts - np.roll(pts, 1, 0), axis=1)


# 1450 pixel preview, using the same pixels for all the landmarks. Fit four
# reference corners in plane only. Face pointing U forward and V left.
corners = np.array([[348.0, 79.0], [1011.0, 93.0], [1031.0, 707.0], [303.0, 700.0]])
nominal = np.array([[0, -85.0], [0, 85.0], [160, 85.0], [160, -85.0]])


def inv(corners, xy):
    def project(p):
        return np.c_[xy, np.ones(len(xy))] @ p.T

    A = []
    for (x0, x1), (y0, y1) in zip(corners, nominal):
        A += [[x0, x1, 1, 0, 0, 0, -x0 * y0, -x1 * y0], [0, 0, 0, x0, x1, 1, -x0 * y1, -x1 * y1]]
    M = np.r_[np.linalg.solve(A, nominal.ravel()), 1.0].reshape(3, 3)
    ans = project(M)
    return ans[:, :2] / ans[:, 2:]


p0 = np.array(
    [
        [659.0, 158.0],
        [960.0, 164.0],
        [960.0, 649.0],
        [650.0, 647.0],
        [809.0, 190.0],
        [381.0, 127.0],
        [593.0, 283.0],
        [625.0, 142.0],
        [980.0, 142.0],
        [621.0, 687.0],
        [995.0, 685.0],
        [357.0, 754.0],
        [419.0, 754.0],
        [919.0, 758.0],
        [976.0, 758.0],
        [487.0, 246.0],
    ]
)

# 800 px wide view of vendor's MY24 listing (image four). Reverse
# row order to map its two clip tabs to the nose side of the tray.
rear = np.array([[203.0, 435.0], [629.0, 432.0], [617.0, 63.0], [215.0, 67.0]])
p1 = np.array(
    [
        [411.0, 67.0],
        [606.0, 370.0],
        [392.0, 66.0],
        [612.0, 385.0],
        [216.0, 398.0],
        [354.0, 304.0],
        [377.0, 336.0],
        [505.0, 381.0],
        [240.0, 39.0],
        [275.0, 39.0],
        [555.0, 35.0],
        [587.0, 35.0],
        [447.0, 55.0],
    ]
)

photos = {
    "matGrid1.jpg": {
        "listing": "https://aletoparts.com/detail/polestar-2-21-25-wireless-charging-center-console-pad/",
        "file": "https://aletoparts.com/uploads/detail-hd/04e/6945699ee904e.jpeg",
        "pixel_size": [1920, 1080],
        "sha256": "f1e6f08fb0c4ccc43a77386c5172233942f71ebaae9221c26c8460bb78dafc40",
    },
    "matGrid2.jpg": {
        "listing": "https://aletoparts.com/detail/polestar-2-21-25-wireless-charging-center-console-pad/",
        "file": "https://aletoparts.com/uploads/detail-hd/892/6945699f40892.jpeg",
        "pixel_size": [1920, 1080],
        "sha256": "8a84f7c89b05e680d9fd3fcf4109684caaad9ecfb10adeb2adbf0e7052464129",
    },
    "matMamo1.jpg": {
        "listing": "https://mamoparts.com/en/polestar-2-rubber-mat-charging-tray-cover-31689535",
        "file": "https://mamoparts.com/media/image/01/08/e4/Polestar-2-Gummimatte-Ladeschalenabdeckung-31689535-b16mCkmp4bjEiyv.jpg",
        "pixel_size": [1280, 1280],
        "sha256": "bbd5e135c5e0b5c96c07496d435ef131f407f6ef853e65d1770c748c9431fffc",
    },
    "qm241.jpg": {
        "listing": "https://www.ebay.com/itm/306598126999",
        "file": "https://i.ebayimg.com/images/g/C4UAAOSwV61mV5q5/s-l1600.jpg",
        "pixel_size": [1600, 1067],
        "sha256": "d4c60529d545f5b97553e83721aa6d2cfb0bfa2f8071ab9c39f29ae5c207ee2f",
    },
    "qm244.jpg": {
        "listing": "https://www.ebay.com/itm/306598126999",
        "file": "https://i.ebayimg.com/images/g/-nQAAOSwikFmV5q4/s-l1600.jpg",
        "pixel_size": [1600, 1067],
        "sha256": "a37591cc2520146c73a7140b72999507d26e845e15952cc7383a7d0ca2cb7e73",
    },
    "qm246.jpg": {
        "listing": "https://www.ebay.com/itm/306598126999",
        "file": "https://i.ebayimg.com/images/g/5PEAAOSwV85mV5qq/s-l1600.jpg",
        "pixel_size": [1600, 1067],
        "sha256": "1a1c499ba86692b69572f0e04df85e7eeab11d0c7238681b778bdcf47ad61201",
    },
    "matUSB1.jpg": {
        "listing": "https://aletoparts.com/detail/polestar-2-charger-type-c-ports-21-/",
        "file": "https://aletoparts.com/uploads/detail-hd/0a8/6645fb11b10a8.jpeg",
        "pixel_size": [3216, 2136],
        "sha256": "4f5ab93b3cebf40f676ca98bcf17f602e45ace406b027db5c0010b7d1e956086",
    },
}


front_labels = [
    "dot00",
    "dot05",
    "dot85",
    "dot80",
    "symbol",
    "port_min",
    "port_max",
    "front_first_wall",
    "front_second_wall",
    "end_first_wall",
    "end_second_wall",
    "tab_edge0",
    "tab_edge1",
    "tab_edge2",
    "tab_edge3",
    "cap_split",
]
underside_labels = [
    "module_low_v",
    "module_high_v",
    "bezel0",
    "bezel1",
    "socket0",
    "socket1",
    "socket_nib",
    "key",
    "tab0",
    "tab1",
    "tab2",
    "tab3",
    "extension",
]


def run(trials, folder):
    if folder:
        for name, meta in photos.items():
            if sha256((folder / name).read_bytes()).hexdigest() != meta["sha256"]:
                raise ValueError(f"Photo changed: {name}")
    hold = np.arange(len(mm)) % 4 == 1
    q, d = fit(True)
    flat, e = fit(False)
    _, withheld = fit(True, use=~hold)
    # A deliberately simple sensitivity trial. Pixel noise and plane
    # height ranges are hypotheses. The quantiles are not tolerances.
    rng = np.random.default_rng(31689535)
    quantiles = [5.0, 50.0, 95.0]
    rows = []
    for i in range(trials):
        pose, _ = fit(True, img + rng.normal(0.0, 1.5, img.shape))
        picked = s + rng.normal(0.0, 3.0, s.shape)
        h = rng.uniform(0.0, 9.0)
        pts = rectify(pose, picked, h)
        delta = pts - np.roll(pts, 1, axis=0)
        edges = np.linalg.norm(delta, axis=1)
        rows.append([edges[1::2].mean(), edges[::2].mean()])
    estimates = np.percentile(rows, quantiles, axis=0)
    front = dict(zip(front_labels, inv(corners, p0).tolist(), strict=True))
    under = dict(zip(underside_labels, inv(rear, p1).tolist(), strict=True))
    falling = front["dot85"][0] - front["dot05"][0]
    if (
        not np.isfinite(estimates).all()
        or np.median(d) > 2.5
        or np.median(withheld[hold]) > 4.0
        or abs(falling - 126.0) > 3.5
        or not (162.0 < estimates[1, 0] < 174.0 and 150.0 < estimates[1, 1] < 162.0)
    ):
        raise ValueError("Registration or scale has changed")
    return dict(
        units="mm",
        fit_verified=False,
        scope="Photo study only. No physical scale bar, VIN match or survey. Grid spacing assumed 50 mm. Placement, tray pitch, depths and pivots unmeasured.",
        photos=photos,
        grid=dict(
            image="matGrid2.jpg",
            landmarks=len(g),
            origin_label_cm=[45, 35],
            assumed_spacing_mm=50,
            principal_point_px=c.tolist(),
            parameters=["f_px", "k1", "tx_mm", "ty_mm", "tz_mm", "rx_rad", "ry_rad", "rz_rad"],
            fitted=q.tolist(),
            no_distortion=flat.tolist(),
            error_levels=[50, 95, 100],
            error_px=np.percentile(d, [50, 95, 100]).tolist(),
            no_distortion_px=np.percentile(e, [50, 95, 100]).tolist(),
            withheld=int(hold.sum()),
            withheld_px=np.percentile(withheld[hold], [50, 95, 100]).tolist(),
            edge_order=["length_left_image", "width_far", "length_right_image", "width_near"],
            by_height_mm={str(h): dims(q, h).tolist() for h in (0, 4, 9, 13, 20)},
            tabs_at_zero_height_mm=rectify(q, tabs).tolist(),
        ),
        sensitivity=dict(
            seed=31689535,
            trials=trials,
            grid_sigma_px=1.5,
            edge_sigma_px=3.0,
            uniform_height_mm=[0, 9],
            quantiles=quantiles,
            mean_width_mm=estimates[:, 0].tolist(),
            mean_length_mm=estimates[:, 1].tolist(),
            excludes="Unknown printed pitch, edge bias, plane tilt, lens-model error and vehicle variation.",
        ),
        adopted_outline_mm=dict(width=170.0, length=160.0, length_with_tips=171.0),
        mapping="U toward nose, V toward driver on LHD. The four main corners are normalized to the adopted outline. Off-plane features can be displaced by parallax.",
        top=dict(image="matGrid1.jpg", pick_width_px=1450, UV=front),
        bottom=dict(image="qm244.jpg", pick_width_px=800, UV=under),
    )


if __name__ == "__main__":
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument(
        "--images", type=Path, help="Optionally check original files, without downloading anything"
    )
    args.add_argument("--trials", type=int, default=256)
    args.add_argument("--out", type=Path)
    ns = args.parse_args()
    if ns.trials < 32:
        args.error("Use at least 32 trials")
    doc = run(ns.trials, ns.images)
    data = json.dumps(doc, indent=2, allow_nan=False) + "\n"
    if ns.out:
        ns.out.write_text(data)
    else:
        print(data, end="")
