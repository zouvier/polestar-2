"""Reconstruct the front tower pattern from the exported solids, in mm.

These checks detect a mirrored or re-clocked pattern or a missed cut in
either of the nested parts. Test positions and dimensions are model choices.
"""

import argparse
import json
from pathlib import Path
import numpy as np
from p2_geometry import glb, sha256, require


def inspect(path):
    rows = {
        p.meta["component"]: p
        for p in glb(path)
        if p.meta["component"].startswith(("Front Tower ", "Front damper tower", "Front Mount centre collar"))
    }
    solids = {name: p.solid() for name, p in rows.items()}
    report = dict(
        fit_verified=False,
        source_sha256=sha256(path),
        units="mm",
        basis="Donor photo ratios and assumed R65. No surveyed mount, alignment or vehicle clearance.",
        rays=0,
        hands={},
    )
    roll, pitch = np.deg2rad([14.0, 5.0])
    z = np.array([np.sin(pitch) * np.cos(roll), -np.sin(roll), np.cos(pitch) * np.cos(roll)])
    x = np.array([np.cos(pitch), 0.0, -np.sin(pitch)])
    y = np.cross(z, x)
    origin = np.array([858.0, 660.0, 309.0])
    angles = np.deg2rad(np.arange(48) * 7.5 + 0.344)
    for hand, sign in (("L", -1), ("R", 1)):
        mask = np.array([1.0, sign, 1.0])

        def coord(u, v, w):
            return mask * (origin + u * x + v * y + w * z)

        def cast(what, u, v, lo=516.0, hi=551.0):
            root = coord(u, v, lo)
            report["rays"] += 1
            return np.array(
                [
                    lo + r.distance * (hi - lo)
                    for r in solids["Front " + what + " " + hand].ray_cast(root, coord(u, v, hi))
                ]
            )

        sites = []
        for i, angle in enumerate(np.deg2rad([-40.0, 180.0, 70.0]), 1):
            loc = 65.0 * np.array([np.cos(angle), np.sin(angle)])
            # Fit a centre from the shank tip vertices without using
            # the corresponding holes in the front tower or plate.
            points = rows[f"Front Tower screw {i} {hand}"].vertices * mask - origin
            d = points @ z
            tip = points[np.abs(d - d.min()) < 0.003]
            uv = tip @ np.column_stack([x, y])
            require(
                len(tip) == 48 and abs(d.min() - 518.0) < 0.003, ("Unexpected shank tip", hand, i, len(tip))
            )
            center = uv.mean(axis=0)
            radial = np.linalg.norm(uv - center, axis=1)
            require(
                np.max(np.abs(radial - 3.95)) < 0.004 and np.linalg.norm(center - loc) < 0.003,
                (hand, i, center),
            )
            for item, r, lo, hi in (
                ("Tower insert " + str(i), 4.5, 518.65, 536.7),
                ("Tower backing", 7.67, 520.45, 533.10),
                ("Tower plate", 7.67, 533.55, 537.0),
                ("damper tower", 5.5, 538.30, 541.20),
            ):
                for a in angles:
                    v = np.array([np.cos(a), np.sin(a)])
                    require(not len(cast(item, *(center + (r - 0.07) * v))), (item, "obstructed", i))
                    through = cast(item, *(center + (r + 0.08) * v))
                    require(
                        len(through) == 2 and np.allclose(through, [lo, hi], atol=0.004),
                        (item, i, hand, through),
                    )
            sites.append(center)
        # Mouth of the shell, the former screw sites and three former
        # auxiliary sites discriminate the two design hypotheses.
        for a in angles:
            v = np.array([np.cos(a), np.sin(a)])
            require(not len(cast("damper tower", *(33.68 * v))), "Mount aperture obstructed")
            edge = cast("damper tower", *(33.84 * v))
            require(len(edge) == 2 and np.allclose(edge, [541.8, 544.8], atol=0.006), "Mount mouth thickness")
        old = []
        for k in range(6):
            angle = np.deg2rad(-14.0 - 60.0 * k)
            r = 65.0 if not k % 2 else 61.4
            hits = cast("damper tower", r * np.cos(angle), r * np.sin(angle))
            require(len(hits) == 2 and hits[1] - hits[0] > 2.8, ("Spurious former hole", hand, k))
            old.append(hits.tolist())
        chords = np.linalg.norm(np.diff(sites + [sites[0]], axis=0), axis=1)
        require(np.allclose(chords, [122.16, 106.49, 106.49], atol=0.015), "Pattern reversed")
        report["hands"][hand] = dict(
            centres_aft_outboard_mm=np.array(sites).tolist(),
            pitches_mm=chords.tolist(),
            rejected_sites_mm=old,
        )
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    result = inspect(root / "vehicle.glb")
    (root / "reports").mkdir(exist_ok=True)
    (root / "reports" / "tower-check.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print("Both three-site strut patterns and 12 negative controls passed.", result["rays"], "rays")
