"""Measurements on one installed assembly. Never infer volume from a skin."""
from functools import lru_cache
import json
from pathlib import Path
import runpy
import struct

import numpy as np
from scipy.spatial import ConvexHull
import trimesh

import p2_geometry as geo
from project_draw_geometry import chains, dxf, intersect, millimetres, read, require, save, sha256


def crossing_count(xyz, faces, lo, hi):
    """Triangle vs box separating axes. Count contacts, not implied volume."""
    center, radius = (lo+hi)*.5, (hi-lo)*.5
    t = xyz[faces] - center
    t = t[((t.min(1) <= radius) & (t.max(1) >= -radius)).all(1)]
    if not len(t):
        return 0
    edges = t[:, [1, 2, 0]] - t
    axes = [np.cross(edges[:, 0], edges[:, 1])]
    for e in edges.transpose(1, 0, 2):
        axes.extend(np.cross(e, a) for a in np.eye(3))
    inside = np.ones(len(t), dtype=bool)
    for direction in axes:
        limit = np.abs(direction) @ radius
        projection = np.einsum("ijk,ik->ij", t, direction)
        inside &= (projection.min(1) <= limit) & (projection.max(1) >= -limit)
    return int(inside.sum())


def heights(xyz, faces, axis, origin):
    """Two-sided axis ray. Barycentric plane hits also work on open skins."""
    keep = [i for i in range(3) if i != axis]
    delta = xyz[:, keep] - np.array(origin)[keep]
    p = delta[faces]
    mask = ((p.min(axis=1) <= 1.e-9) & (p.max(axis=1) >= -1.e-9)).all(axis=1)
    a, b, c = p[mask].transpose(1, 0, 2)

    def cross(u, v):
        return u[:, 0]*v[:, 1] - u[:, 1]*v[:, 0]

    numerators = np.column_stack([cross(b, c), cross(c, a), cross(a, b)])
    den = numerators.sum(axis=1)
    valid = np.abs(den) > 1.e-12
    w = numerators[valid] / den[valid, None]
    hits = (w * xyz[faces[mask][valid], axis]).sum(axis=1)
    return hits[(w.min(axis=1) >= -1.e-10) & (w.max(axis=1) <= 1.0000000001)]


def ramp(car, front):
    # src/measure.cpp uses the affine support at each vertex. Reduce
    # projected XZ clouds first, retaining the actual witness vertex.
    station, sign, reference, axle = (860., -1, 14.7, "Front") if front else (3595., 1, 21.7, "Rear")
    data = {}
    for tyre in (False, True):
        vertices, indices = [], []
        for i, s in enumerate(car.surfaces):
            wheel = s.meta["class"] in ("Front wheels", "Rear wheels")
            if wheel != tyre or (wheel and not s.meta["component"].startswith(axle + " tyre ")):
                continue
            v = s.vertices
            if not wheel:
                v = v[v[:, 2] <= np.tan(np.pi/6)*sign*(v[:, 0]-station)+50]
            if len(v):
                indices.append(np.full(len(v), i))
                vertices.append(v)
        cloud = np.concatenate(vertices)
        boundary = ConvexHull(cloud[:, [0, 2]]).vertices
        data[tyre] = (cloud[boundary], np.concatenate(indices)[boundary])

    def hit(tyre, angle):
        pts, who = data[tyre]
        intercept = pts[:, 2] - sign*np.tan(np.deg2rad(angle))*(pts[:, 0]-station)
        i = intercept.argmin()
        return dict(part=car.surfaces[who[i]].meta["component"], position_mm=pts[i].tolist(),
                    intercept_at_axle_mm=intercept[i])

    def margin(theta):
        return hit(False, theta)["intercept_at_axle_mm"] - hit(True, theta)["intercept_at_axle_mm"]

    a, b = 0., 30.
    valid = margin(a) > 0 and margin(b) < 0
    if valid:
        for _ in range(32):
            mid = (a+b)/2
            if margin(mid) > 0:
                a = mid
            else:
                b = mid
    return dict(drawing_deg=reference, vertical_difference_mm=margin(reference),
                body=hit(False, reference), tyre=hit(True, reference),
                tangent_contact_deg=b if valid else None, contact=hit(False, b) if valid else None)


def dimensions(car, model):
    nominal = read(model / "reports/dimensions.json")
    report = {k: nominal[k] for k in ("id", "units", "market_assumed", "hub_center_z_mm_assumed",
                                     "appearance", "wheels", "physical_fit_verified")}
    require(report["wheels"]["id"] == "factory20" and report["physical_fit_verified"] is False, "Setup")
    report.update(car.hashes, units="mm", visual_objects=len(car.parts),
                  cabin_objects=sum(p["layer"] == "cabin" for p in car.parts.values()),
                  fit_verified=False, model_use=car.notice, triangles=car.triangles,
                  primitives=len(car.surfaces), shared_ids=len(car.shared),
                  axes=dict(x="Rearward from nominal front plane", y="Right from centre", z="Up from nominal ground"),
                  base_source="Project GLB, parked with the front seats at 55%. No procedural envelope. "
                              "Assembly sections include retained internals. Envelope sections include only "
                              "project exterior and intake screen primitives. An open contour is not a closed solid.",
                  warning="Targets describe published references or stated assumptions. Results are mesh measurements. "
                          "Deltas are model minus target in mm. Surface, load, clearance and mounting errors are unknown.")

    def bounds(mask):
        b = car.bounds[mask]
        low, high = b[:, 0].min(0), b[:, 1].max(0)
        return dict(min_mm=low.tolist(), max_mm=high.tolist(), spans_mm=(high-low).tolist())

    ext = bounds([s.layer != "cabin" for s in car.surfaces])
    body = bounds([s.layer == "exterior" and s.meta["class"] != "Mirrors" for s in car.surfaces])
    report.update(exterior_including_wheels=ext, without_mirrors_or_wheels=body,
                  assembled_bounds_mm=bounds(slice(None)))
    lowest = {}
    for s, b in zip(car.surfaces, car.bounds):
        group = s.meta["class"]
        if group not in ("Front wheels", "Rear wheels") and (group not in lowest or b[0, 2] < lowest[group]["z_mm"]):
            lowest[group] = {"class": group, "lowest_part": s.meta["component"], "z_mm": b[0, 2]}

    def shield(key, x):
        s, = car.by_id[key]
        return min(heights(s.vertices, s.faces, 2, (x, 0, 0)))

    f = shield("underbody-front-service-shield", 860)
    r = shield("underbody-rear-axle-shield", 3595)
    road = nominal["road_reference"]
    report["road_reference"] = dict(setup="factory20", hub_z_mm_assumed=345., fit_verified=False,
                                    shield_samples_mm=dict(front=f, rear=r),
                                    nonwheel_minima=sorted(lowest.values(), key=lambda row: row["z_mm"]),
                                    front=ramp(car, True), rear=ramp(car, False),
                                    assumptions=road["assumptions"], basis=road["basis"])

    def centre(axle, side):
        s, = car.by_id[f"{axle}-wheels-{axle}-tyre-{side}"]
        return s.bounds.mean(0)

    fr, fl, rr, rl = (centre(axle, side) for axle in ("front", "rear") for side in "rl")
    actual = [*body["spans_mm"][:2], ext["spans_mm"][1], ext["max_mm"][2], fr[0]-body["min_mm"][0],
              rr[0]-fr[0], body["max_mm"][0]-rr[0], fr[1]-fl[1], rr[1]-rl[1], f, r]
    references = nominal["geometry_checks"]
    require([q["target_mm"] for q in references] == [4606, 1859, 1985, 1473, 860, 2735, 1011,
                                                     1602, 1601, 146, 161], "Unexpected reference set")
    rows = []
    for i, (ref, value) in enumerate(zip(references, actual, strict=True)):
        name = ref["dimension"]
        if i == 3:
            name = "Overall height from ground, including antenna"
        rows.append(dict(dimension=name, basis=ref["basis"], target_mm=ref["target_mm"],
                         result_mm=value, delta_mm=value-ref["target_mm"]))
    report["geometry_checks"] = rows
    report["highest_part"] = car.surfaces[car.bounds[:, 1, 2].argmax()].id
    report["antenna_z_mm"] = max(s.bounds[1, 2] for s in car.by_id["body-roof-antenna"])
    return report


def clearance_rays(car, pose, folded):
    def span(axis, origin, extent, settings):
        point = np.asarray(origin)
        low, high = point - np.eye(3)[axis]*extent, point + np.eye(3)[axis]*extent
        lower, upper = [], []
        for s, b in zip(car.surfaces, car.bounds):
            mat = pose(s.track, settings)
            centre = mat[:3, :3] @ b.mean(0) + mat[:3, 3]
            half = np.abs(mat[:3, :3]) @ ((b[1]-b[0])*.5)
            if (centre+half < low).any() or (centre-half > high).any():
                continue
            v = s.vertices @ mat[:3, :3].T + mat[:3, 3]
            for val in heights(v, s.faces, axis, point):
                if low[axis] <= val <= high[axis]:
                    (lower if val < point[axis] else upper).append((val, s.id))
        require(lower and upper, ("Unbounded ray", origin))
        hits = []
        for val, name in (max(lower), min(upper)):
            q = point.astype(float)
            q[axis] = val
            hits.append(dict(part=name, hit_mm=q.tolist()))
        width = min(upper)[0]-max(lower)[0]
        return dict(pose="folded" if settings else "stowed", axis="XYZ"[axis],
                    span_mm=width, surfaces=hits)

    rays = {key: span(1, (x, 0, z), 754, {}) for key, x, z in
            (("liner", 3710, 669), ("pockets", 4100, 669), ("net", 4030, 732))}
    for key, y in (("shelf", 0), ("shelf_insert", 118)):
        rays[key] = span(2, (3700, y, 800), 503, {})
    for x in (2615, 2620):
        for y in (0, 323, -323):
            rays[f"back_{x}_{y}"] = span(2, (x, y, 1100), 557, folded)
    return rays


def cargo_gauges(car, pose, folded):
    """Retest the original five blocks. Some former passes hit the new
    hatch. Preserve these observations instead of shrinking the gauges.
    """
    trials = []
    for name, x, z, h, settings, control in (
        ("Short flat blank", 3370, 667.3, 100, {}, None),
        ("Lifted divider", 3370, 667.3, 100, {"divider": 86}, "cargo-grocery-divider"),
        ("Below deck", 3370, 666.8, 100, {}, "cargo-load-floor"),
        ("Folded backs at carpet level", 2614, 667.3, 100, folded, "backrest-r-backrest-load-face-r"),
        ("Above folded backs", 2614, 801., 45, folded, None),
    ):
        low, high = np.array([x, -469.5, z]), np.array([4390, 469.5, z+h])
        block = geo.man.Manifold.cube(tuple(high-low)).translate(tuple(low))
        common = {}
        for s, b in zip(car.surfaces, car.bounds):
            t = pose(s.track, settings)
            centre = t[:3, :3] @ b.mean(0) + t[:3, 3]
            half = np.abs(t[:3, :3]) @ ((b[1]-b[0])*.5)
            if (centre+half < low).any() or (centre-half > high).any():
                continue
            v = s.vertices @ t[:3, :3].T + t[:3, 3]
            count = crossing_count(v, s.faces, low, high)
            if count:
                hit = common.setdefault(s.id, dict(contact_triangles=0))
                hit["contact_triangles"] += count
                if s.entry["source"] == "native":
                    # Preserve volume only where a closed component exists.
                    unique, remap = np.unique(s.vertices, axis=0, return_inverse=True)
                    solid = geo.solid(unique, remap.reshape(-1)[s.faces]).transform(t[:3])
                    result = geo.common(block, solid)
                    if result:
                        hit.update(result)
        require(control is None or control in common, (name, control))
        trials.append(dict(test=name, low_mm=low.tolist(), high_mm=high.tolist(), settings=settings,
                           expected_overlap=bool(control), intersects=bool(common), common=common,
                           nearest_mm=0. if common else None, closest=min(common) if common else None))
    return trials


def cargo(model, car, output):
    check = runpy.run_path(str(Path(__file__).with_name("cargo-check.py")))
    motion = read(model / "reports/motion.json")
    frames = check["frames"](motion)
    parked = car.map["parked"]
    fold = 108
    folded = {"backrest-l": fold, "backrest-r": fold, "front-seat-l": 40, "front-seat-r": 40}

    @lru_cache(None)
    def relative(track, case):
        # The input vertices already include the 55% front-seat position.
        # Apply the change to 40% for the fold, not an extra 40% of travel.
        return frames(track, {**parked, **dict(case)}) @ np.linalg.inv(frames(track, parked))

    def pose(track, settings):
        return relative(track, tuple(settings.items()))

    folder = output / "references/cargo"
    table = read(model / "references/cargo/index.json")
    require(table["fit_verified"] is False and table["units"] == "mm" and
            set(table["sections"]) == {"floor", "folded", "stowed", "divider"}, "Cargo stations")
    selected = {s.id: geo.Mesh(s.meta, s.vertices, s.faces) for s in car.surfaces
                if s.meta["class"] in check["SEAT_GROUPS"] | {"Cargo"}}
    results = []
    for name, row in table["sections"].items():
        axis, level = "xyz".index(row["axis"]), row["station_mm"]
        require(row["file"] == name + ".dxf" and (axis, level) == ((2, 658.25) if name == "floor" else (1, 323)),
                name)
        layers = {}
        for k, p in selected.items():
            if axis == 2 and p.meta["class"] != "Cargo":
                continue
            t = pose(p.track, row["settings"])
            v = p.vertices @ t[:3, :3].T + t[:3, 3]
            if v[:, axis].min() <= level <= v[:, axis].max():
                paths = chains(intersect(v, p.faces, axis, level))
                if paths:
                    layers[k] = paths
        path = folder / row["file"]
        counts = dxf(path, f"P2 component sections in mm at {row['axis']}={level:.8f}. Fit unverified.",
                     dict(sorted(layers.items())))
        require(counts["open"] == 0, "Broken cargo path")
        results.append(check["drawing"](path, row, selected, pose))

    deck = selected["cargo-load-floor"].vertices
    end = deck.max(0)
    leading = []
    for side in "lr":
        p, = car.by_id[f"backrest-{side}-backrest-load-face-{side}"]
        t = pose(p.track, folded)
        v = p.vertices @ t[:3, :3].T + t[:3, 3]
        leading.append(dict(side=side, length_mm=end[0]-v[:, 0].min(), height_mm=v[:, 2].max()-end[2]))
    rays = clearance_rays(car, pose, folded)
    gauges = cargo_gauges(car, pose, folded)
    table["gauge_warning"] = ("The flat and raised cargo gauges intersect the closed liftback area in this model. "
                              "Verify space on the vehicle.")
    require(all("closure-structure-liftback-inner-pressing" in q["common"] for q in (gauges[0], gauges[-1])),
            "Review cargo warning after geometry changes")
    table["gauges"] = [dict(test=q["test"], intersects=q["intersects"], parts=sorted(q["common"])) for q in gauges]
    save(folder / "index.json", table)
    save(output / "reports/cargo-check.json",
         dict(**car.hashes, units="mm", fit_verified=False, motion_sha256=sha256(model / "reports/motion.json"),
              scope="Installed mesh, liftback shut. Gauges test triangle contacts, not load capacity or access. "
                    "expected_overlap records the original controls, intersects reports observed contacts. "
                    "Volumes apply only to closed native components. No inferred thickness on project skins.",
              gauge_warning=table["gauge_warning"], floor_bounds_mm=[deck.min(0).tolist(), end.tolist()],
              seat_load_surfaces=leading, clearance_rays=rays, sections=results, gauges=gauges))


def phone_check(model, car):
    """Bound each swept block by the union of its endpoints plus 2 mm.
    Every possible limiting neighbour must be the exact unchanged mesh.
    This transfers the existing local study, not a new whole-car sweep.
    """
    roots = model / "references/phone"
    native = np.memmap(model / "vehicle.glb", mode="r", dtype="u1")
    n = struct.unpack_from("<I", native, 12)[0]
    g = json.loads(native[20:20+n].tobytes())

    def values(index, dtype):
        a = g["accessors"][index]
        view = g["bufferViews"][a["bufferView"]]
        require(not view.get("byteStride") and not a.get("byteOffset"), "Native console layout")
        return np.frombuffer(native, dtype, view["byteLength"]//4,
                             n+28+view.get("byteOffset", 0)).reshape(-1, 3)

    verified = set()
    cases = []
    for name in ("", "large"):
        folder = roots / name
        table = read(folder / "path.json")
        require(table["fit_verified"] is False and table["complete_in_model"] == (not name), name)
        for move in table["moves"]:
            require(move["stl"] in ("approach.stl", "landed.stl"), "Phone input")
            block = trimesh.load_mesh(folder / move["stl"])
            low, high = block.bounds
            lo = low + np.minimum(move["travel_mm"], 0) - 2.
            hi = high + np.maximum(move["travel_mm"], 0) + 2.
            possible = np.flatnonzero(((car.bounds[:, 1] >= lo) & (car.bounds[:, 0] <= hi)).all(1))
            near = [car.surfaces[i] for i in possible]
            pair = move["critical_pair"]
            require(pair["component_id"] in {s.id for s in near} and pair["minimum_material_gap_mm"] < 2,
                    "Inconsistent phone witness")
            cases.append(dict(size_mm=table["size_mm"], start=move["stl"], neighbours=len(near),
                              limiting_part=pair["component_id"], state=pair["state"]))
            for s in near:
                if s.id in verified:
                    continue
                node = g["nodes"][s.entry["node"]]
                p, = g["meshes"][node["mesh"]]["primitives"]
                require(not any(s.entry["translation"]) and s.entry["source"] == "native" and
                        node["extras"]["component_id"] == s.id and len(car.by_id[s.id]) == 1 and
                        np.array_equal(millimetres(values(p["attributes"]["POSITION"], "<f4")), s.vertices) and
                        np.array_equal(values(p["indices"], "<u4"), s.faces), "Recheck phone study for " + s.id)
                verified.add(s.id)
    return dict(scope="Retained console only. Every posed mesh within the 2 mm padded swept boxes "
                      "has identical vertex and index data to the reference study. No new sweep or charging claim.",
                unique_neighbours=len(verified), cases=cases)
