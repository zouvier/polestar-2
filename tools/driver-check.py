"""Fixed camera comparisons of separate cabin parts from the exported GLB.

The rim curves are samples of the visible outside, not axis landmarks. Use
the nearest projected border segment. The LCD corners are intersections of
straight extensions, not individual vertices of the rounded glass outline.
The photo cars have different possible wheel, seat and lid settings.
"""

from pathlib import Path
import json
import numpy as np
from scipy.spatial import ConvexHull

from p2_geometry import glb, require, sha256

NAMES = {
    "dial": "Knob",
    "keyP": "Park letter",
    "keyN": "Gear mark N",
    "crown": "Hollow gear selector",
    "lens": "Centre display lens",
    "index": "Centre display lower mark",
    "leftstalk": "Steering left stalk tip",
    "stalkr": "Steering right stalk tip",
    "star": "Steering insignia",
    "star2": "Steering insignia lower",
    "rim": "Steering rim",
    "lid": "Armrest insert",
    "hood": "Instrument binnacle",
}


def mid(x):
    return 0.5 * (x.min(0) + x.max(0))


def landmarks(path, deck, lean):
    parts = {p.meta["component"]: p.vertices for p in glb(path) if p.meta["component"] in NAMES.values()}
    m = {k: parts[name] for k, name in NAMES.items()}
    p = {k: mid(q) for k, q in m.items()}
    p["rim"] = m["rim"]
    p["star"] = mid(np.vstack([m["star"], m["star2"]]))
    p["key"] = 0.5 * (p["keyP"] + p["keyN"])
    d = np.deg2rad(deck)
    for key, h in [("crown", 1.0), ("dial", 0.001)]:
        v = m[key]
        axis = v @ np.array([np.sin(d), 0.0, np.cos(d)])
        p[key] = mid(v[axis > axis.max() - h])
    v = m["lid"]
    v = v[v[:, 0] <= v[:, 0].min() + 50.0]
    p["lidcrest"] = mid(v[v[:, 2] > v[:, 2].max() - 2.0])
    d = np.deg2rad(lean)
    up = np.array([-np.sin(d), 0.0, np.cos(d)])
    v = m["lens"]
    half = 0.5 * np.ptp(v @ up) * up
    span = np.array([0.0, 0.5 * np.ptp(v[:, 1]), 0.0])
    for i, corner in enumerate([half - span, half + span, span - half, -span - half]):
        p[f"corner{i}"] = p["lens"] + corner
    p["lensUpperL"] = p["corner0"]
    return p


def project(view, x):
    v = (np.asarray(x) - view["eye"]) @ np.asarray(view["rotation"]).T
    f, u, v0, k = view["optics"]
    require(np.min(v[..., 2]) > 1, "Behind camera")
    n = v[..., 0:2] / v[..., 2:]
    return np.array([u, v0]) + f * n * (1 + k * np.sum(n * n, axis=-1, keepdims=True))


def offsets(q, points):
    border = q[ConvexHull(q).vertices]
    u = np.roll(border, -1, axis=0) - border
    vec = np.array(points)[:, None, :] - border[None, :, :]
    w = (np.sum(vec * u, axis=2) / np.sum(u * u, axis=1)).clip(0.0, 1.0)
    return np.min(np.linalg.norm(vec - u * w[:, :, None], axis=2), 1)


def rms(x):
    return float(np.sqrt(np.mean(np.square(x))))


def compare(views, p):
    rows = {}
    for tag, view in views.items():
        r = {}
        for name, pt in view["points"].items():
            r[name] = float(np.linalg.norm(project(view, p[name]) - pt))
        for i, e in enumerate(view.get("edges", [])):
            if not e:
                continue
            # Subdivide before radial distortion. Retain the observed normal
            # distance and allow for picks near the corner extensions.
            a, b = p[f"corner{(i - 1) % 4}"], p[f"corner{i}"]
            t = np.linspace(-0.1, 1.1, 81)[:, None]
            q = project(view, a + t * (b - a))
            delta = q[1:] - q[:-1]
            v = np.array(e)[:, None, :] - q[:-1]
            s = (np.sum(v * delta, 2) / np.sum(delta * delta, 1)).clip(0.0, 1.0)
            r[f"edge{i}"] = rms(np.min(np.linalg.norm(v - delta * s[:, :, None], axis=2), 1))
        r["rim"] = rms(offsets(project(view, p["rim"]), view["rim"]))
        rows[tag] = r
    return rows


REFERENCE = Path(__file__).resolve().parents[1] / "config/reference/driver.json"
FAMILIES = {
    "console": ("dial", "crown", "index", "key"),
    "screen": ("lensUpperL", "edge0", "edge1", "edge2", "edge3", "corner0", "corner1", "corner2", "corner3"),
    "wheel": ("rim",),
    "stalks": ("leftstalk", "stalkr"),
    "emblem": ("star",),
    "lid": ("lidcrest",),
}


def statistics(data, views):
    result = {}
    for year, tags in (("US24", ["AW9", "AW5", "G822"]), ("test25", ["door", "glass", "right"])):
        for group, features in FAMILIES.items():
            samples = [
                (value, views[tag]["optics"][0])
                for tag in tags
                for key, value in data[tag].items()
                if key in features
            ]
            if not samples:
                continue
            error, f = np.array(samples).T
            result[year + "_" + group] = dict(
                n=len(error),
                rms_px=rms(error),
                peak_px=float(np.max(error)),
                rms_fraction_of_focal_length=rms(error / f),
            )
    return result


def check(path):
    cfg = json.loads(REFERENCE.read_text())
    views = cfg["views"]
    p = landmarks(path, 8.0, 17.5)
    now = compare(views, p)
    old = cfg["baseline"]["pixel_miss"]
    require(
        {k: sorted(m) for k, m in now.items()} == {k: sorted(m) for k, m in old.items()},
        "Registration coverage",
    )
    require(sum(len(r["rim"]) for r in views.values()) == 143, "Rim point coverage")
    # Recheck all non-rim baseline point residuals using the published poses.
    for tag, view in views.items():
        for name, pt in view["points"].items():
            err = np.linalg.norm(project(view, cfg["baseline"]["points_mm"][name]) - pt)
            require(abs(err - old[tag][name]) < 0.0001, tag + " " + name + " baseline mismatch")
    after = statistics(now, views)
    before = statistics(old, views)
    for k, limit in (
        ("US24_console", 18),
        ("test25_console", 15),
        ("US24_wheel", 8),
        ("test25_wheel", 57),
        ("test25_screen", 22),
        ("US24_screen", 17),
    ):
        v = after[k]["rms_px"]
        u = before[k]["rms_px"]
        print(k, after[k]["n"], "%.2f px vs %.2f" % (v, u))
        require(v < limit and (k == "US24_screen" or v < u), ("Cabin projection", k, v, u))
    # Test the real steering adjustment conflicts as separate diagnostics.
    # The model stays parked at one position for all six comparisons.
    p["rim"] = mid(p["rim"])
    return dict(
        fit_verified=False,
        scope=__doc__,
        glb_sha256=sha256(path),
        reference_sha256=sha256(REFERENCE),
        positions_mm={k: v.tolist() for k, v in p.items()},
        baseline=before,
        current=after,
        projected_px=now,
        increased_rms_px={
            k: v["rms_px"] - before[k]["rms_px"]
            for k, v in after.items()
            if v["rms_px"] > before[k]["rms_px"]
        },
    )


if __name__ == "__main__":
    import argparse

    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("root", type=Path)
    root = cli.parse_args().root
    report = check(root / "vehicle.glb")
    (root / "reports").mkdir(exist_ok=True)
    (root / "reports" / "driver-check.json").write_text(json.dumps(report, indent=2, allow_nan=False) + "\n")
