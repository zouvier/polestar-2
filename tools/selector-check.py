"""Replay fixed photo projections against the *exported* tray and the audio dial.

No photographs, model-adjusted camera fits, distance scale or vehicle datums
are inferred here. The camera poses were fitted on dots alone. Compare the old
16 degree assembly in the exact same coordinate system as a negative control.
"""

import argparse
import json
from pathlib import Path

import numpy as np
from scipy.spatial import cKDTree

from p2_geometry import glb, require, sha256

REF = Path(__file__).resolve().parents[1] / "config/reference/selector.json"


def unit(v):
    return v / np.linalg.norm(v)


def points(item):
    return np.unique(item.vertices.astype(float), axis=0)


def grid(item):
    # The 54 upper rings stand 0.59 mm proud of the neighbouring relief.
    v = points(item)
    a = np.radians(38.5)
    z = v @ [-np.sin(a), 0, np.cos(a)]
    rims = v[z > z.max() - 0.07]
    require(len(rims) == 54 * 16, "Missing or tilted cap")
    # Sort into rows by X, then columns across the vehicle by Y.
    rows = rims[np.argsort(-rims[:, 0])].reshape(9, 96, 3)
    g = np.array([r[np.argsort(r[:, 1])].reshape(6, 16, 3).mean(1) for r in rows])
    p = g[0].mean(0)
    right = unit((g[:, -1] - g[:, 0]).mean(0))
    front = unit(g[-1].mean(0) - p)
    up = unit(np.cross(right, front))
    axes = np.array([right, np.cross(up, right), up])
    local = (g - p) @ axes.T
    expect = np.array([[[15 * (j - 2.5), 15.75 * i, 0] for j in range(6)] for i in range(9)])
    require(np.max(np.abs(local - expect)) < 0.001, "Irregular tray grid")
    require(up[2] > 0.7 and front[2] < -0.5, "Forward must be downhill")
    return p, axes, local


def dial(item):
    v = points(item)
    a = np.radians(8)
    z = v @ [np.sin(a), 0, np.cos(a)]
    outer = v[np.abs(z.max() - z - 0.90) < 0.002]
    require(len(outer) == 104, "Missing dark edge at dial bevel")
    c = outer.mean(0)
    _, _, vt = np.linalg.svd(outer - c, full_matrices=False)
    n = vt[-1] if vt[-1, 2] > 0 else -vt[-1]
    radius = np.linalg.norm(outer - c, axis=1)
    require(np.ptp(radius) < 0.001 and np.ptp(outer @ n) < 0.001, "Noncircular dial lip")
    return c, n, radius.mean()


def contour(center, normal, radius):
    u = unit(np.cross([0.0, 1.0, 0.0], normal))
    v = np.cross(normal, u)
    t = np.linspace(0, 2 * np.pi, 8192, endpoint=False)[:, None]
    return center + radius * (np.cos(t) * u + np.sin(t) * v)


def negative():
    # Earlier flat selector and shallow tray, registered solely to the cap plane.
    a = np.radians(16)
    s, c = np.sin(a), np.cos(a)
    return contour(
        [33.0, -37.5 * c - 15.6 * s - 20.25, -37.5 * s + 15.6 * c + 0.41], np.array([0, -s, c]), 15.15
    )


def rms(error):
    return float(np.sqrt(np.mean(error**2)))


def project(view, xyz):
    q = xyz / 15 @ np.asarray(view["axes"]) + view["t"]
    require(q[:, 2].min() > 0, "Photo projects behind the camera")
    return q[:, :2] / q[:, 2:] * view["f"] + view["pp"]


def evaluate(view, g, ring):
    j, i, x, y = np.array(view["dots"]).T
    pred = project(view, g[i.astype(int), j.astype(int)])
    dots = rms(np.linalg.norm(pred - np.stack([x, y], axis=1), axis=1))

    def residual(xyz):
        return rms(cKDTree(project(view, xyz)).query(view["rim"])[0])

    new = residual(ring)
    old = residual(negative())
    return dict(
        dot_count=len(j),
        rim_picks=len(view["rim"]),
        grid_rms_px=dots,
        rim_rms_px=new,
        previous_rim_rms_px=old,
        source=view["image"],
    )


def marks(items):
    for k, finish in (
        ("Shift bezel", "Gloss black"),
        ("Selector panel", "Gloss black"),
        ("Selector surround", "Light ash"),
    ):
        require(items[k].finish == finish, k + " finish changed")
    a = np.radians(8)
    axes = np.array([[np.cos(a), 0, -np.sin(a)], [0, 1, 0], [np.sin(a), 0, np.cos(a)]])

    def box(k):
        p = points(items[k]) @ axes.T
        return np.stack([p.min(0), p.max(0)])

    labels = np.array([box("Gear mark " + k) for k in "RND"])
    key = box("Park letter")
    centers = labels.mean(1)
    require(np.all(labels[1:, 0, 0] > labels[:-1, 1, 0]), "Gear order or overlap")
    require(
        key[1, 1] < 0 < labels[:, 0, 1].min() and np.ptp(centers[:, 1]) < 0.6,
        "Marks must line up beside Park",
    )
    require(np.abs(centers[1, 0] - key[:, 0].mean()) < 0.1, "N must line up with Park")
    return np.diff(centers[:, 0]).tolist()


SLEEVES = ["Selector sleeve " + end + " " + side for end in ("front", "rear") for side in ("L", "R")]
PLACED = np.array([1864.0, 0.0, 792.0])
JOINT = np.array([1782.5, 0.0, 619.7])
SCALE = 0.88
ANGLE = np.deg2rad(8.0)
C, S = np.cos(ANGLE), np.sin(ANGLE)
AXES = np.array([[C, 0.0, -S], [0.0, 1.0, 0.0], [S, 0.0, C]])


def fitted(point):
    return (np.array(point) - JOINT) @ AXES + PLACED


def native(path, probes):
    from OCP.gp import gp_Pnt, gp_Dir, gp_Lin
    from OCP.STEPControl import STEPControl_Reader
    from OCP.IFSelect import IFSelect_RetDone
    from OCP.IntCurvesFace import IntCurvesFace_ShapeIntersector

    reader = STEPControl_Reader()
    require(
        reader.ReadFile(str(path)) == IFSelect_RetDone and reader.TransferRoots() > 0,
        "Cannot read selector STEP",
    )
    caster = IntCurvesFace_ShapeIntersector()
    caster.Load(reader.OneShape(), 1e-7)
    offsets = []
    for origin, axis, span, hits, limit in probes:
        caster.Perform(gp_Lin(gp_Pnt(*origin), gp_Dir(*axis)), 0.0, span)
        require(caster.IsDone(), "Incomplete native sleeve intersection")
        native_hits = sorted({round(caster.WParameter(i + 1), 7) for i in range(caster.NbPnt())})
        require(
            len(native_hits) == len(hits), f"{path.name} changed probe {origin} {axis} {native_hits} {hits}"
        )
        if not hits:
            continue
        err = np.max(np.abs(np.array(native_hits) - hits))
        require(err < limit, f"Selector sleeve offset {err} at {origin}")
        offsets.append((limit, err))
    return dict(
        file=path.name,
        sha256=sha256(path),
        probes=len(probes),
        axial_max_delta_mm=max(err for limit, err in offsets if limit < 0.001),
        radial_max_delta_mm=max(err for limit, err in offsets if limit > 0.001),
    )


def sleeves(items, folder):
    from selector_photos import check_plate

    center = []
    bodies = [items[n].solid() for n in [*SLEEVES, "Selector carrier"]]
    probes = []

    # Intersect the exported surfaces rather than trusting their catalogue boxes.
    def cast(start, axis, length, limit):
        origin = fitted(start)
        hits = sorted(
            length * hit.distance for obj in bodies for hit in obj.ray_cast(origin, origin + length * axis)
        )
        probes.append((origin, axis, length, hits, limit))
        return np.asarray(hits)

    for i, key in enumerate(SLEEVES):
        local = (points(items[key]) - PLACED) @ AXES.T + JOINT
        end = local[local[:, 2] < local[:, 2].min() + 0.002]
        # Edge cleanup can remove individual coincident vertices. Fit the
        # outer circle independently of the sample density on the inner edge.
        mid = (end.max(0) + end.min(0)) * 0.5
        xy = (end - mid)[:, :2]
        xy = xy[np.linalg.norm(xy, axis=1) > 5.0]
        center_fit, _, rank, _ = np.linalg.lstsq(
            np.c_[2 * xy, np.ones(len(xy))], np.sum(xy**2, axis=1), rcond=None
        )
        p = mid + np.r_[center_fit[:2], 0.0]
        require(
            rank == 3
            and len(xy) >= 48
            and np.ptp(end[:, 2]) < 0.001
            and np.abs(np.linalg.norm(xy - center_fit[:2], axis=1) - 6.52 * SCALE).max() < 0.005,
            "Incomplete lower sleeve shoulder",
        )
        require(
            np.linalg.norm(p - ([1823.86 + 96.8 * (i // 2), 28.336 * (2 * (i % 2) - 1), 575.06])) < 0.001,
            "Sleeve axis drift",
        )
        center.append(p)
        for a in np.arange(12) * np.pi / 6 + 0.0181:
            xy = np.array([np.cos(a), np.sin(a), 0])
            # At mid-height, traverse both walls of the bushing and its seat.
            radial = cast(p + [0, 0, 4.32], xy @ AXES, 8.0, 0.011)
            require(
                len(radial) == 3 and np.max(abs(radial - SCALE * np.array([3.6, 5.08, 5.29]))) < 0.011,
                f"Wrong carrier bore or bush clearance at {key} {a} {radial}",
            )
            # Clear axis, a displaced gauge on the shaft, and the outer shoulder.
            for offset, expected in (
                (3.52, []),
                (4.51, [575.06, 581.4928]),
                (6.13, [575.06, 577.26, 577.568, 581.22]),
            ):
                axial = cast(np.r_[p[:2], 574.0] + SCALE * offset * xy, AXES[2], 9.0, 0.0006) + 574.0
                require(
                    len(axial) == len(expected) and np.allclose(axial, expected, atol=0.0006, rtol=0),
                    f"Selector sleeve axial fit {i} at {a} radius {offset} {axial} expected {expected}",
                )
    require(len(probes) == 192, "Incomplete sleeve coverage")
    return dict(
        deck_centers_mm=np.array(center).tolist(),
        installed_centers_mm=fitted(center).tolist(),
        probes=len(probes),
        negative_controls="All 48 probes at a 3.969 mm offset struck the sleeve. All 48 at 3.098 mm passed inside the model bore.",
        photo=check_plate(np.asarray(center)),
        native=[
            native(folder / f, probes)
            for f in ("console-inserts.step", "selector-support.step")
            if (folder / f).is_file()
        ],
    )


def check(path):
    keys = {
        "Knob",
        "Phone ledge",
        *SLEEVES,
        "Selector carrier",
        "Selector panel",
        "Shift bezel",
        "Selector surround",
        "Park letter",
        *("Gear mark " + k for k in "RND"),
    }
    items = {}
    for item in glb(path):
        k = item.meta["component"]
        if k in keys:
            require(k not in items, "Ambiguous selector component " + k)
            items[k] = item
    require(items.keys() == keys, "Incomplete tray or selector")
    p, axes, g = grid(items["Phone ledge"])
    c, n, r = dial(items["Knob"])
    bend = np.degrees(np.arccos(n @ axes[2]))
    ring = (contour(c, n, r) - p) @ axes.T
    require(46.0 < bend < 48.5, "Mat-to-dial angle outside photo study")
    views = json.loads(REF.read_text())["views"]
    errors = {k: evaluate(v, g, ring) for k, v in views.items()}
    for k, v in errors.items():
        print(
            k,
            "dot RMS %.2f px, dial %.2f px, previous %.2f px"
            % (v["grid_rms_px"], v["rim_rms_px"], v["previous_rim_rms_px"]),
        )
    require(set(errors) == {"sc65", "sc88", "cn9", "te", "ca10"}, "Missing reference")
    # Regression bounds in original pixels, with 30% headroom on the more
    # uncertain partial arc. These are visual checks, never fit tolerances.
    for k, v in errors.items():
        require(v["grid_rms_px"] < 4.5 and v["dot_count"] >= 15, "Grid or photo pose changed in " + k)
        require(v["rim_rms_px"] < (12.0 if k == "sc88" else 8.0), "Dial projection moved in " + k)
        require(
            v["rim_rms_px"] < 0.2 * v["previous_rim_rms_px"], "Previous assembly no longer rejected in " + k
        )
    return dict(
        fit_verified=False,
        scope="Photo regression for relative shape only. Pixel errors do not measure physical fit. The second US view shows a partial arc.",
        glb_sha256=sha256(path),
        reference_sha256=sha256(REF),
        center_in_grid_mm=((c - p) @ axes.T).tolist(),
        radius_mm=r,
        bend_deg=bend,
        mark_steps_mm=marks(items),
        carrier=sleeves(items, path.parent / "cad"),
        views=errors,
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    result = check(root / "vehicle.glb")
    (root / "reports").mkdir(exist_ok=True)
    (root / "reports" / "selector-check.json").write_text(
        json.dumps(result, indent=2, allow_nan=False) + "\n"
    )
    print(
        "Tray to dial %.3f degrees, dark lip centre" % result["bend_deg"],
        np.round(result["center_in_grid_mm"], 3),
    )
