"""Measure both fixed windscreen covers against the exported, moving sashes.

The thresholds below guard against regressions in this reconstruction.
They do not specify manufacturing dimensions, clearance or fit.
"""
import json
from pathlib import Path
import sys

import numpy as np
from scipy.spatial import ConvexHull
from scipy.spatial.distance import pdist
from scipy.spatial.transform import Rotation
from shapely.geometry import MultiLineString
from trimesh import Trimesh, intersections

from p2_geometry import glb, require, sha256


PILLAR = "glazing-seals-a-pillar-applique-"
RAIL = "panels-rear-quarter-and-roof-rail-"
GLASS = "greenhouse-windscreen"
SEAL = "glazing-seals-windscreen-seal"
FRAME = "door-frames-front-door-"
MOVING = ("sash-outer-pressing", "sash-closing-plate", "sash-inner-garnish",
          "header-reveal-strip", "mirror-triangle")
RAKE = np.array([732., 0., 392.])
RAKE /= np.linalg.norm(RAKE)
BASIS = np.array([[0., 1., 0.], [-RAKE[2], 0., RAKE[0]]])


def section(mesh, station):
    cut = intersections.mesh_plane(mesh, RAKE, station * RAKE)
    require(len(cut), f"Missing section at {station} mm")
    return cut @ BASIS.T


def sections(trim, sash):
    # Follow the same rake on both sides. Measure the longest chord through
    # the entire section (including the folded return), not the apparent
    # width of the visible band in a photograph.
    stations = trim.vertices @ RAKE
    lo, hi = stations.min(), stations.max()
    rows = []
    for fraction in (.25, .35, .5, .65, .75):
        station = lo + fraction * (hi - lo)
        cover = section(trim, station)
        door = section(sash, station)
        points = cover.reshape(-1, 2)
        width = pdist(points[ConvexHull(points).vertices]).max()
        gap = MultiLineString(cover.tolist()).distance(MultiLineString(door.tolist()))
        require(0 < gap < 5, f"Check door reveal at {fraction}: {gap} mm")
        rows.append(dict(fraction=fraction, chord_mm=float(width), sash_gap_mm=gap))
    ratio = 2 * rows[2]["chord_mm"] / (rows[0]["chord_mm"] + rows[-1]["chord_mm"])
    require(.8 < ratio < 1.15, f"Check cover taper: {ratio}")
    return rows


def check_side(parts, tracks, side):
    cover = parts[PILLAR + side]
    moving = [parts[FRAME + name + "-" + side] for name in MOVING]
    track = "front-door-" + side
    require(not cover.track and all(part.track == track for part in moving), "Misassigned door motion")
    trim = Trimesh(cover.vertices, cover.faces, process=False)
    require(trim.is_volume and trim.euler_number == 2 and trim.body_count == 1, cover.id)
    sash = Trimesh(moving[0].vertices, moving[0].faces, process=False)
    measured = sections(trim, sash)
    solid = cover.solid()
    fixed = {key: solid.min_gap(parts[key].solid(), 5.) for key in [RAIL + side, GLASS, SEAL]}
    require(all(0 < d < 5 for d in fixed.values()), f"Check fixed neighbours: {fixed}")

    poses = tracks[track]
    require(len(poses) == 68, "Expected one sample per degree from 0 through 67")
    solids = {part.id: part.solid() for part in moving}
    closest = {}
    for degree, pose in enumerate(poses):
        matrix = np.column_stack([Rotation.from_quat(pose["q"]).as_matrix(), pose["mm"]])
        for key, body in solids.items():
            gap = solid.min_gap(body.transform(matrix), 5.)
            require(gap > 0, f"Contact at {degree} degrees: {key}")
            if key not in closest or gap < closest[key]["gap_mm"]:
                closest[key] = dict(degree=degree, gap_mm=gap)
    return dict(sections=measured, fixed_mm=fixed, closest=closest, poses=len(poses))


def check(root):
    path = root / "vehicle.glb"
    tracks = json.loads((root / "reports/motion.json").read_text())["tracks"]
    parts = {p.id: p for p in glb(path) if p.id in (GLASS, SEAL)
             or p.id.startswith((PILLAR, RAIL, FRAME))}
    sides = {side: check_side(parts, tracks, side) for side in "lr"}
    for left, right in zip(sides["l"]["sections"], sides["r"]["sections"], strict=True):
        for field in ("chord_mm", "sash_gap_mm"):
            require(abs(left[field] - right[field]) < .1, f"Side mismatch in {field}")
    report = dict(source=sha256(path), sides=sides,
                  scope="Model sections and rigid samples. Distances capped at 5 mm. Physical fit unverified.")
    (root / "reports/pillar-check.json").write_text(json.dumps(report, indent=2) + "\n")
    print("Pillar covers, sections and 68 sash poses per side passed")


if __name__ == "__main__":
    check(Path(sys.argv[1]))
