"""Check the phone ledge in the installed frame, including a continuous straight slide.

The test block is a virtual control. There is no claim about any physical
phone, the vehicle's coil, cover removal, installation or interchangeability.
"""

import argparse
import json
from pathlib import Path

import manifold3d as man
import numpy as np
import trimesh as tr
from scipy.spatial.transform import Rotation

from p2_geometry import glb, require, sha256

# Independently reconstruct an LHD tray frame from the intended design.
pitch = np.deg2rad(38.5)
c, s = np.cos(pitch), np.sin(pitch)
base = np.array([1864.0 - 45.03 * c - 8.695 * s, 0.0, 792.0 - 45.03 * s + 8.695 * c])
front, left, up = basis = np.array([[-c, 0.0, -s], [0.0, -1.0, 0.0], [-s, 0.0, c]])


def point(u, v, h):
    return base + u * front + v * left + h * up


def gauge(start, tip, y=-3.0, height=0.4, width=72.0, depth=9.6):
    frame = np.column_stack([basis.T, point(start, y, height)])
    return man.Manifold.cube([tip - start, width, depth]).transform(frame)


def check(path):
    require(np.isclose(np.linalg.det(basis), 1.0), "Expected right handed axes")
    report = dict(
        fit_verified=False,
        glb_sha256=sha256(path),
        units="mm",
        scope="Synthetic solid box in this digital LHD tray only. No wireless performance or on-car fit data.",
        origin_mm=base.tolist(),
        axes=basis.tolist(),
    )
    pieces = {}
    # Include the approach and both USB flap sweeps. Keep this envelope
    # fixed in the inclined tray frame when the cockpit moves.
    extent = np.array([point(u, v, h) for u in (-230, 220) for v in (-120, 120) for h in (-70, 140)])
    lo, hi = extent.min(axis=0), extent.max(axis=0)
    total = 0
    for p in glb(path):
        v = p.vertices
        total += 1
        if np.all(v.max(axis=0) > lo) and np.all(v.min(axis=0) < hi):
            pieces[p.meta["component"]] = p
    bodies = {k: p.solid() for k, p in pieces.items()}

    def bounds(k):
        v = (pieces[k].vertices - base) @ basis.T
        return np.array([v.min(axis=0), v.max(axis=0)])

    def depth(name, u, v):
        hits = bodies[name].ray_cast(point(u, v, 15.0), point(u, v, -22.0))
        return [15.0 - 37.0 * x.distance for x in hits]

    require(
        np.allclose(bounds("Charging mat"), [[0.0, -85.0, -8.4], [171.0, 85.0, 3.8]], atol=0.002),
        "Tray tipped or reversed",
    )
    require(
        np.allclose(bounds("Phone ledge")[:, :2], [[3.0, -7.4], [151.0, 72.4]], atol=0.002), "Ledge moved"
    )
    dot = []
    for i in range(9):
        for j in range(6):
            u, v = 20.25 + 15.75 * i, -4.5 + 15.0 * j
            hits = depth("Phone ledge", u, v)
            require(len(hits) == 2 and abs(hits[0] + 0.41) < 0.002, (i, j, hits))
            dot.append(point(u, v, hits[0]))
    require(len(dot) == 54, "Contact pad coverage")
    fall = dot[0] - dot[-6]
    observed = np.degrees(np.arctan2(fall[2], fall[0]))
    require(98.55 < fall[0] < 98.68 and 78.38 < fall[2] < 78.49 and 38.49 < observed < 38.51, "Pad must drop toward nose")
    report.update(dot_count=len(dot), front_drop_between_dots_mm=fall[2], observed_pitch_deg=observed)
    for name in ("Phone symbol", "Phone outline"):
        b = bounds(name).mean(axis=0)
        require(np.linalg.norm(b[:2] - [28.0, 33.0]) < 0.2 and (base + b @ basis)[1] < 0, (name, b))
    sockets = {}
    motion = json.loads((path.parent / "reports" / "motion.json").read_text())
    for d, y, hinge_y in (("outer", -58.0, -60.0), ("inner", -36.0, -34.0)):
        track, cap = "usb-" + d, "Charging cover " + d
        rim = "Charging socket rim " + d
        require(
            pieces[cap].track == track and [k for k, p in pieces.items() if p.track == track] == [cap],
            "Fold only the moving half of each cover",
        )
        require(pieces[rim].finish == ("Performance white" if d == "inner" else "Gloss black"), "Media ring")
        for v in [y - 3.0, y, y + 3.0]:
            u = 27.5
            for name in [
                "Charging mat",
                "Charging shelf support",
                "Front socket carrier",
                "Charging socket trim " + d,
                rim,
            ]:
                require(not depth(name, u, v), ("Blocked mouth", name, v))
            require(depth(cap, u, v)[0] > 0.7, "Cover missing")
            throat = depth("Charging socket " + d, u, v)
            require(len(throat) == 2 and abs(throat[0] + 15.7) < 0.002, "Socket body")
            require(abs(depth("Charging contact " + d, u, v)[0] + 4.65) < 0.002, "Tongue below mouth")
        for v in [y - 5.74, y + 5.74]:
            require(abs(depth(rim, 27.5, v)[0] + 3.38) < 0.002, "Port trim")
        ctr = bounds("Charging contact " + d).mean(axis=0)
        require(
            np.allclose(ctr[:2], [27.5, y], atol=0.002) and (base + ctr @ basis)[1] > 0,
            "Wrong direction or socket side",
        )
        keys = motion["tracks"][track]
        require(len(keys) == 105, "Expected cover control from 0 to 104 degrees")
        hinge = point(45.0, hinge_y, -0.85)
        # Probe with a nominal rectangular approach block, kept above
        # the connector tongue. This is a visibility test, not a plug.
        probe = gauge(24.8, 30.2, y - 5.1, -3.1, 10.2, 35.0)
        require((probe ^ bodies[cap]).volume() > 100.0, "Should be blocked while closed")
        for name, body in bodies.items():
            if name != cap:
                require((probe ^ body).is_empty(), ("Covered access", name))
        smallest = 50.0
        for angle, key in enumerate(keys):
            matrix = Rotation.from_quat(key["q"]).as_matrix()
            expected = Rotation.from_rotvec(left * np.deg2rad(angle)).as_matrix()
            require(np.allclose(matrix, expected, atol=1.0e-9), ("Wrong fold", d, angle))
            require(np.linalg.norm(matrix @ hinge + key["mm"] - hinge) < 1.0e-6, "Cover leaves pin")
            if angle < 90:
                continue
            raised = bodies[cap].transform(np.column_stack([matrix, key["mm"]]))
            smallest = min(smallest, raised.min_gap(probe, 50.0))
        require(smallest > 10.0, ("Cover obstructs approach", smallest))
        sockets[d] = dict(
            center_mm=(base + ctr @ basis).tolist(),
            pivot_mm=hinge.tolist(),
            open_probe_gap_mm=smallest,
            media=d == "inner",
            settings=len(keys),
        )
    report["passenger_side_sockets"] = sockets
    # Independent stack at the centre passes through the mat, air,
    # the module's top skin, cavity, floor, then a separate backplate.
    levels = {}
    for part, pair in [
        ("lid", [-9.05, -11.1]),
        ("enclosure", [-19.05, -20.6]),
        ("backplate", [-21.0, -21.35]),
    ]:
        z = depth("Charging module " + part, 83.0, 37.0)
        require(len(z) == 2 and np.allclose(z, pair, atol=0.002), ("Module stack", part, z))
        levels[part] = z
    for u, v in [(83.0, 37.0), (23.0, -4.0), (154.0, 73.0)]:
        require(not depth("Charging shelf support", u, v), "Shelf blocks module")
    require(len([k for k in bodies if k.startswith("Charging module ")]) == 9, "Module separation")
    report["module_section_depths_mm"] = levels

    def near(tool):
        lo, hi = np.array(tool.bounding_box()).reshape(2, 3)
        for k, m in bodies.items():
            a, b = np.array(m.bounding_box()).reshape(2, 3)
            if (a < hi + 3).all() and (b > lo - 3).all():
                yield k, m

    def hits(tool):
        return {k: (tool ^ m).volume() for k, m in near(tool) if not (tool ^ m).is_empty()}

    # An extruded box translated along its length sweeps a single longer
    # box. This tests the whole segment, including both endpoints.
    envelope = gauge(-12.0, 152.0)
    contacts = hits(envelope)
    require(not contacts, contacts)
    old_approach = man.Manifold.batch_hull([gauge(-49.0,99.0,height=60.4),gauge(-12.0,136.0)])
    blocked=hits(old_approach)
    require("Display console shroud" in blocked,"Vertical insertion must meet the shroud in this study")
    report["previous_approach_obstructions_mm3"]=blocked
    approach = man.Manifold.batch_hull([gauge(-167.0, -19.0, height=45.0), gauge(-12.0, 136.0)])
    require(not hits(approach), "The lowering path crosses a console or dashboard part")
    block_dir = path.parent / "references" / "phone"
    data = json.loads((block_dir / "path.json").read_text())
    require(data["fit_verified"] is False and data["units"] == "mm", "Missing scope")
    require(np.allclose(data["size_mm"], [148.0, 72.0, 9.6]), "Unexpected block")
    require(np.allclose([data[k] for k in ("forward", "left", "normal")], basis, atol=1.0e-8), "Tray axes")
    expected = [point(-167.0, -3.0, 45.0), point(-12.0, -3.0, 0.4), point(4.0, -3.0, 0.4)]
    require(np.allclose(data["path_mm"], expected, rtol=0, atol=1.0e-6), "Wrong insertion direction")

    def sample(name):
        shape = tr.load_mesh(block_dir / (name + ".stl"))
        require(shape.is_volume and len(shape.split()) == 1, name + " exchange")
        return shape

    block = sample("block")
    installed = sample("installed")
    require(np.allclose(block.bounds, [[0.0, 0.0, 0.0], [148.0, 72.0, 9.6]], atol=0.0005), "Print size")
    require(len(block.vertices) == len(installed.vertices), "Registration vertex count")
    from scipy.spatial import cKDTree

    measured = max(cKDTree(installed.vertices).query(block.vertices @ basis + expected[-1])[0])
    require(measured < 0.00032, "Registered block differs from print")
    for label, tool in [("lowering", approach), ("slide", envelope)]:
        model = sample(label)
        lo, hi = np.array(tool.bounding_box()).reshape(2, 3)
        require(np.allclose(model.bounds, [lo, hi], atol=0.0003, rtol=0), label + " sweep shifted")
        require(abs(model.volume / tool.volume() - 1.0) < 1.0e-5, label + " sweep volume")
    report.update(
        approach_gap_mm=min(approach.min_gap(m, 3.0) for _, m in near(approach)),
        registration_mm=measured,
        sample_3mf_sha256=sha256(block_dir / "block.3mf"),
        drop_mm=expected[1][2] - expected[2][2],
    )
    clearances = {k: envelope.min_gap(m, 3.0) for k, m in near(envelope)}
    stop = hits(gauge(7.0, 155.0))
    require("Charging mat" in stop and stop["Charging mat"] > 0.1, "Forward stop should obstruct the control")
    side = hits(gauge(4.0, 152.0, y=-13.0))
    require("Charging mat" in side and side["Charging mat"] > 0.1, "Side guide should obstruct the control")
    report.update(
        parts=total,
        nearby=len(bodies),
        block_mm=[148.0, 72.0, 9.6],
        stroke_mm=16.0,
        start_mm=point(-12.0, -3.0, 0.4).tolist(),
        end_mm=point(4.0, -3.0, 0.4).tolist(),
        minimum_mm=min(clearances.values()),
        near_gaps_below_3_mm={k: g for k, g in clearances.items() if g < 3.0},
        controls_volume_mm3=dict(forward=stop, right=side),
    )
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    result = check(root / "vehicle.glb")
    (root / "reports").mkdir(exist_ok=True)
    (root / "reports" / "pad-check.json").write_text(json.dumps(result, indent=2, allow_nan=False) + "\n")
    print(
        f"{result['dot_count']} points, {result['observed_pitch_deg']:.3f} degrees down, sweep gap {result['minimum_mm']:.3f} mm"
    )
