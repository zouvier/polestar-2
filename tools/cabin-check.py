"""Compare exported controls with fixed image landmarks and an earlier design.

These camera poses were estimated with many of the same observations.
Pixel errors describe agreement with those photographs. They cannot be
converted into manufacturing tolerances or proof of absolute height.
"""

from pathlib import Path
from argparse import ArgumentParser
import json
import numpy as np

from p2_geometry import glb, require, sha256

REF = Path(__file__).resolve().parents[1] / "config/reference/cabin-frame.json"
PARTS = {
    "P": "Park letter",
    "R": "Gear mark R",
    "N": "Gear mark N",
    "D": "Gear mark D",
    "haz": "Hazard triangle",
    "def": "Windscreen demister legend",
    "rear": "Rear demister legend",
    "gate": "Shift bezel",
    "tail": "Selector panel",
    "dial": "Knob",
    "cup": "Cup trim",
    "crown": "Hollow gear selector",
    "mat": "Phone ledge",
    "index": "Centre display lower mark",
    "lens": "Centre display lens",
}


def deck(degrees):
    a = np.deg2rad(degrees)
    c, s = np.cos(a), np.sin(a)
    return np.array([[0.0, 1.0, 0.0], [-c, 0.0, s], [s, 0.0, c]])


def mid(vertices):
    return 0.5 * (vertices.max(0) + vertices.min(0))


def markers(path, deck_angle, mat_angle, display_angle):
    # Compare equivalent points on two models without transferring either
    # mesh's pose, triangle numbers or sampling density into the other.
    parts = {
        p.meta["component"]: np.unique(p.vertices, axis=0)
        for p in glb(path)
        if p.meta["component"] in PARTS.values()
    }
    require(set(PARTS.values()) == set(parts), set(PARTS.values()) - parts.keys())
    G = {k: parts[name] for k, name in PARTS.items()}
    mat = G["mat"]
    z = mat @ deck(-mat_angle)[2]
    caps = mat[z > z.max() - 0.07]
    require(len(caps) == 864, "Expected 54 contact points")
    rows = caps[np.argsort(-caps[:, 0])].reshape(9, 96, 3)
    grid = np.array([r[np.argsort(r[:, 1])].reshape(6, 16, 3).mean(1) for r in rows])
    q = {f"dot_{i}_{j}": a for i, row in enumerate(grid) for j, a in enumerate(row)}
    q["G0"], q["G8"] = grid[[0, 8]].mean(1)
    face = deck(deck_angle)
    knob = G["dial"] @ face.T
    ring = knob[np.abs(knob[:, 2].max() - knob[:, 2] - 0.9) < 0.002]
    require(len(ring) == 104, "Unrecognized dial bevel")
    q["dial"] = ring.mean(0) @ face
    q["lens"] = mid(G["lens"])
    q["index"] = mid(G["index"])
    for k in ("P", "R", "N", "D", "haz", "rear", "def"):
        q[k] = mid(G[k] @ face.T) @ face
    for k in ("gate", "tail"):
        # Outermost intersection on the top surface in the centre plane.
        v = G[k] @ face.T
        q[k] = np.array([0, v[:, 1].min(), v[:, 2].max()]) @ face
    cup = G["cup"]
    q["cup"] = np.array([*mid(cup)[:2], cup[:, 2].max()])
    selector = G["crown"]
    q["crown"] = mid(selector[selector[:, 2] >= selector[:, 2].max() - 0.10])
    # Infinite lines on the cover lens in its own plane. A partial visible
    # edge does not provide a physical corner or the length of that edge.
    a = np.radians(display_angle)
    up = np.array([-np.sin(a), 0, np.cos(a)])
    h = (np.ptp(G["lens"] @ up) / 2) * up
    w = np.array([0.0, np.ptp(G["lens"][:, 1]) / 2, 0.0])
    q["top"] = q["lens"] + h + [-w, w]
    q["left"] = q["lens"] - w + [-h, h]
    q["right"] = q["lens"] + w + [-h, h]
    return q


def project(view, xyz):
    p = xyz @ np.array(view["rotation"]).T + view["translation"]
    require(np.all(p[..., 2] > 1.0), "Landmark behind camera")
    fx, fy, cx, cy = view["camera"]
    return np.array([cx, cy]) + p[..., :2] * [fx, fy] / p[..., 2:]


def compare(obs, markers, angle):
    result = {}
    for name, view in obs["views"].items():

        def pixel(k):
            x = np.asarray(markers[k])
            if view["frame"] == "dial":
                x = (x - markers["dial"]) @ deck(angle).T
            return project(view, x)

        values = {}
        for k, xy in view["points"].items():
            values[k] = float(np.linalg.norm(pixel(k) - xy))
        for k, ends in view["edges"].items():
            a, b = pixel(k)
            v = b - a
            normal = np.array([-v[1], v[0]]) / np.linalg.norm(v)
            values[k] = float(np.sqrt(np.mean(((np.array(ends) - a) @ normal) ** 2)))
        for k, trace in view["traces"].items():
            # A hand-picked pixel anywhere along a sloping seam is not a
            # centre point. Measure normal error at the projected station.
            curve = np.asarray(trace["points"])
            a, b, c = np.polyfit(curve[:, 0], curve[:, 1], 2)
            point = pixel(k)
            u, v = point if trace["axis"] == "x" else point[::-1]
            values[k] = float(abs(v - (c + u * (b + a * u))) / np.hypot(1.0, b + 2 * a * u))
        result[name] = values
    return result


def summary(data):
    def rms(rows):
        return float(np.sqrt(np.mean(np.square(rows))))

    groups = {"controls": [], "tray": [], "index": [], "screen": [], "tail": [], "wide": []}
    for view, block in data.items():
        for k, error in block.items():
            key = (
                "wide"
                if view == "ie10"
                else "screen"
                if k in ("top", "left", "right")
                else "index"
                if k == "index"
                else "tray"
                if k.startswith("dot_")
                else "tail"
                if k in ("gate", "tail")
                else "controls"
            )
            groups[key].append(error)
    return {k: dict(count=len(v), rms_px=rms(v), max_px=max(v)) for k, v in groups.items()}


def check(path):
    obs = json.loads(REF.read_text())
    q = markers(path, obs["deck_deg"], 38.5, 17.5)
    expected = obs["target_mm"]
    delta = {k: q[k] - v for k, v in expected.items()}
    errors = compare(obs, q, obs["deck_deg"])
    reference = obs["previous"]
    control = compare(obs, reference["points"], reference["deck_deg"])
    before, after = summary(control), summary(errors)
    require(set(errors) == {"sc65", "x4", "x10", "x0", "sc85", "ie6", "fx3", "ie10"}, "Coverage")
    for k, v in after.items():
        print(k, v["count"], "%.2f px vs %.2f" % (v["rms_px"], before[k]["rms_px"]))
    # The first seven cameras are tied to the dial. Retain a separate
    # check for the earlier single wide view. Its absolute pose disagrees
    # with the newer six fixed views checked by driver-check.py.
    limits = {"controls": 12.5, "screen": 2.5, "tail": 23.0, "tray": 15.5, "index": 10.0, "wide": 6.0}
    for k, t in limits.items():
        require(after[k]["rms_px"] < t, ("Unexpected pixel residual", k, after[k]))
        if k != "tray":
            require(after[k]["rms_px"] < before[k]["rms_px"] * 0.40, ("Lost improvement", k))
    require(
        np.linalg.norm(delta["lens"] - delta["dial"]) < 4.0
        and np.linalg.norm(q["dial"] - [1864.0, 0.0, 792.0]) < 0.05,
        "Relative lens and installed dial registration",
    )
    require(q["G8"][0] < q["G0"][0] and q["G8"][2] < q["G0"][2], "Reversed phone placement")
    return dict(
        fit_verified=False,
        scope=__doc__,
        glb_sha256=sha256(path),
        reference_sha256=sha256(REF),
        baseline_glb_sha256=reference["hash"],
        baseline=before,
        current=after,
        projected_px=errors,
        previous_px=control,
        positions_mm={k: q[k].tolist() for k in expected},
        earlier_wide_rms_px=3.47,
        difference_from_photo_estimate_mm={k: v.tolist() for k, v in delta.items()},
        independent_pose_checks_on_photo_fit=obs["validation"],
    )


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    result = check(root / "vehicle.glb")
    (root / "reports").mkdir(exist_ok=True)
    (root / "reports" / "cabin-check.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
