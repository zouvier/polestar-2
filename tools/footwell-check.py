"""Inspect the installed driver controls, lower dash and four mat pins in model mm.

Measurements check the exported parts against the reconstruction. They do not
establish dimensions, pedal travel, snap force or retention on a road vehicle.
"""

import argparse
import json
from pathlib import Path
import numpy as np
from p2_geometry import glb, require, common, sha256

KEYS = {
    "left": (
        "decrease distance",
        "increase distance",
        "left arrow",
        "resume and increase",
        "Pilot Assist",
        "reduce speed",
        "cruise",
    ),
    "right": ("voice", "display mode", "next", "volume up", "previous", "volume down", "confirm"),
}


def inspect(root, cad):
    path = root / "layers/cabin.glb"
    bodies = {}
    metadata = {}
    for item in glb(path):
        name = item.meta["component"]
        if name.startswith(
            ("Steering ", "Footwell ", "Foot mat ", "Rear mat ", "Inner mat ", "Outer mat ")
        ) or name in ("Carpet", "Upper footwell", "Brake", "Accelerator", "Footrest"):
            require(name not in bodies, name)
            bodies[name] = item.solid()
            metadata[name] = item.meta
    ids = {k: v["component_id"] for k, v in metadata.items()}
    require(len(set(ids.values())) == len(ids), "Component ID collision")
    report = dict(
        cabin_sha256=sha256(path),
        scope="Digital reference only. Pin centres, snap geometry, trim and column position are estimated.",
    )
    switches = []
    for side, names in KEYS.items():
        prefix = "Steering " + side + " "
        for title in names:
            key = prefix + title
            legend = key + " legend"
            cap, mark = bodies[key], bodies[legend]
            require(
                metadata[key]["assembly_id"] == "steering-wheel"
                and metadata[legend]["assembly_id"] == "steering-wheel",
                key,
            )
            require(not common(cap, mark), key)
            # A ray into the legend backing has to reach the parent switch.
            c = np.asarray(mark.bounding_box()).reshape(2, 3).mean(0)
            a = np.deg2rad(19)
            axis = np.array([np.cos(a), 0.0, np.sin(a)])
            hits = [h.position for h in cap.ray_cast(c + axis * 8, c - axis * 8)]
            require(len(hits) >= 2 and cap.volume() > 60 and mark.volume() > 3, key)
            switches.append([ids[key], ids[legend]])
    require("Steering lower inlay" in ids and "Steering lower spoke" in ids, "Open spoke")
    require(sum(n.endswith(" legend") for n in bodies if n.startswith("Steering ")) == 14, "Switch count")
    report["controls"] = switches
    # Sample both sides from the foot space toward the underside of the dash.
    # Include the service lamp in its opening. Omit the perimeter reveals.
    probes = 0
    for suffix, sign in ((" L", -1), (" R", 1)):
        panel = bodies["Footwell undertray" + suffix]
        require("Footwell lamp frame" + suffix in ids and "Footwell side panel" + suffix in ids, suffix)
        for x in range(1254, 1519, 11):
            for y in range(142, 585, 11):
                if 1358 <= x <= 1378 and 413 <= y <= 460:
                    continue
                ray = panel.ray_cast((x, y * sign, 510.0), (x, y * sign, 610.0))
                require(len(ray) == 2 and ray[1].position[2] - ray[0].position[2] > 4, (x, y, sign))
                probes += 1
        require(
            len(
                bodies["Footwell lamp lens" + suffix].ray_cast(
                    (1368.0, 436.0 * sign, 510.0), (1368.0, 436.0 * sign, 550.0)
                )
            )
            == 2,
            suffix,
        )
        require(
            len(
                bodies["Footwell toe insulator"].ray_cast(
                    (1214.0, 358.0 * sign, 502.0), (1235.0, 358.0 * sign, 502.0)
                )
            )
            == 2,
            suffix,
        )
    report["underside_probes"] = probes
    pair = None
    if cad:
        from p2_paired import shapes, PairedSections

        pins = cad / "cad/floor-pins.step"
        trim = cad / "cad/cabin-trim.step"
        parts = dict(shapes(str(pins)))
        require(len(parts) == 12, "Incomplete retainer STEP")
        parts["Carpet"] = dict(shapes(str(trim)))["Carpet"]
        pair = PairedSections(bodies, parts)
        report["step"] = {p.name: sha256(p) for p in (pins, trim)}
    sites = []
    deviations = []
    for side, sign in (("L", -1), ("R", 1)):
        mat = "Foot mat " + side
        for k in (mat, "Foot mat binding " + side, "Rear mat " + side, "Rear mat binding " + side):
            require(bodies[k].volume() > 500 and len(bodies[k].decompose()) == 1, k)
        for where, y in (("Inner", 216.0), ("Outer", 552.0)):
            x = 1712.0
            pin, socket, ring = [f"{where} mat {k} {side}" for k in ("floor pin", "socket", "backing ring")]
            local = ["Carpet", pin, mat, socket, ring]
            for i, n in enumerate(local):
                if n != "Carpet":
                    require(metadata[n]["assembly_id"] == "front-mat-" + side.lower(), n)
                for q in local[i + 1 :]:
                    require(not common(bodies[n], bodies[q]), (n, q))
            # Walk radially from the empty axis, then the pin, socket wall
            # and carpet. Each trace checks the bore as well as its location.
            for deg in np.arange(2, 360, 30):
                d = np.array([np.cos(np.deg2rad(deg)), np.sin(np.deg2rad(deg)), 0.0])
                for n, z, expected in [
                    (pin, 330.0, [4.31]),
                    ("Carpet", 330.0, [4.86]),
                    (pin, 337.0, [4.64]),
                    (socket, 337.0, [5.36, 9.26]),
                    (mat, 337.0, [9.77]),
                    (ring, 332.5, [9.55, 12.5]),
                    (pin, 340.0, [5.88]),
                    (socket, 340.0, [6.34, 13.1]),
                ]:
                    a = np.array([x, sign * y, z])
                    b = a + 17.0 * d
                    if pair is not None and n != mat:
                        hits = pair.line(n, a, b)[1]
                    else:
                        hits = np.array(
                            [np.linalg.norm(np.asarray(h.position) - a) for h in bodies[n].ray_cast(a, b)]
                        )
                    require(len(hits) == len(expected), (n, z, hits))
                    diff = float(np.max(np.abs(hits - expected)))
                    require(diff < 0.018, (n, z, hits, expected))
                    deviations.append(diff)
            sites.append(
                dict(pin=ids[pin], socket=ids[socket], ring=ids[ring], model_centre_mm=[x, sign * y, 331.0])
            )
    report.update(pins=sites, radial_traces=len(deviations), max_radial_error_mm=max(deviations))
    if pair is not None:
        report.update(paired_lines=len(pair.lines), max_step_delta_mm=max(delta for _, delta in pair.lines))
    (root / "reports/footwell-check.json").write_text(json.dumps(report, indent=2) + "\n")
    print(
        len(switches),
        "key and legend pairs,",
        probes,
        "under-dash rays,",
        len(sites),
        "pins,",
        len(deviations),
        "radial traces,",
        report.get("paired_lines", 0),
        "STEP comparisons",
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--cad-root", type=Path)
    args = parser.parse_args()
    base = args.cad_root or args.root
    inspect(args.root, base if args.cad_root or (base / "reports/step.json").is_file() else None)
