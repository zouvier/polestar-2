"""Read the display loom back in vehicle mm. These checks apply to the reconstruction only."""
import argparse
from collections import defaultdict
from itertools import combinations
import json
from pathlib import Path
import struct

import manifold3d as man
import numpy as np
from scipy.spatial.transform import Rotation

from p2_geometry import common, glb, require, sha256

X, Y, Z = np.eye(3)
CONSOLE = "centre-console-"
LOOM = CONSOLE+"loom-"
NAMES = {"sleeve", "charger-plug", "switch-plug", "selector-plug", "charger-lead",
         "switch-lead", "selector-lead", "rear-usb-tail", "rear-switch-tail",
         "pocket-clip", "side-clip", "storage-clip"}
# Independent mouth datums on the existing sockets. Use the actual wall,
# key and plug surfaces below to measure insertion and gaps.
U, _, W = Rotation.from_euler("yz", [38.5, 180.], degrees=True).as_matrix().T
D, _, N = Rotation.from_euler("y", 8., degrees=True).as_matrix().T
FACES = {
    "charger": ("charging-module-header", "charging-module-keyway",
                [1820.58569, -34.35, 748.54141], U, W, 8.85, -.78*W, 4.55),
    "switch": ("audio-switch-socket", "audio-socket-key",
               [1862.26461, 0., 735.39060], N, D, 7.2, 3.2*Y, 4.95),
    "selector": ("selector-socket", "selector-socket-insert",
                 [1896.02733, 0., 730.29010], N, D, 9.1, 2.1*Y, 1.58),
}


def ray(solid, origin, axis, start, stop):
    hits = solid.ray_cast(origin+axis*start, origin+axis*stop)
    require(hits, ("Missing surface", origin, axis))
    return [start+h.distance*(stop-start) for h in hits]


def displaced(a, shift, b, label):
    hit = common(a.translate(shift), b)
    require(hit and hit["volume_mm3"] > .001, ("Missed displacement", label))
    return hit["volume_mm3"]


def gap(a, b, label, low=.20, high=.85):
    d = a.min_gap(b, high+1.)
    require(low < d < high, (label, d))
    return d


def seat(name, plug, socket):
    _, _, p, inward, across, rim, offset, depth = FACES[name]
    p = np.array(p)
    lip = ray(socket, p+rim*Y, inward, -2., 3.)[0]
    tip = ray(plug, p+offset, inward, -3., 7.)[-1]
    require(abs(lip) < .06 and abs(tip-lip-depth) < .08, (name, "depth", lip, tip))
    walls = []
    for direction in (Y, -Y, across, -across):
        # Clear the two different key slots in the side walls.
        point = p+.68*inward
        if name != "charger" and abs(direction[1]) < .1:
            point += 4.4*Y
        edge = ray(plug, point, direction, 0., 12.)[0]
        aperture = ray(socket, point, direction, 0., 12.)[0]
        walls.append(aperture-edge)
    require(.20 < min(walls) and max(walls) < .70, (name, "side walls", walls))
    return dict(insertion_mm=tip-lip, wall_gaps_mm=walls)


def interfaces(loom, stock):
    report = {}
    for name, (housing, insert, _, axis, *_) in FACES.items():
        plug, socket, key = loom[name+"-plug"], stock[housing], stock[insert]
        result = seat(name, plug, socket)
        result.update(socket_mm=gap(plug, socket, name), key_mm=gap(plug, key, insert),
                      side_strike_mm3=displaced(plug, Y, socket, name),
                      overtravel_mm3=displaced(plug, axis, key, insert))
        try:
            seat(name, plug.translate(-8.*axis), socket)
        except ValueError:
            result["withdrawn_rejected"] = True
        else:
            raise ValueError("Lost engagement accepted for "+name)
        report[name] = result
    for name, host, p, axis, distance in [
        ("rear-usb-tail", "rear-port-module", [2498., -44., 561.5], X, 5.),
        ("rear-switch-tail", "seat-heater-surround", [2490., 42., 561.5], .8*X-.6*Y, 7.5),
    ]:
        tail, case, p = loom[name], stock[host], np.array(p)
        tip = ray(tail, p, axis, -2., 2.)[-1]
        wall = ray(case, p, axis, 0., 9.)[0]
        require(abs(tip) < .01 and abs(wall-tip-distance) < .05, ("Rear setback", name))
        report[name] = dict(axial_mm=wall-tip, setback_mm=gap(tail, case, name, 4.7, 5.3),
                            elbow_mm=gap(tail, stock["tunnel-outlet-elbow"], name, 1.5, 5.),
                            strike_mm3=displaced(tail, (distance+2.)*axis, case, name))
    return report


def branches(loom):
    # Five ends inside the breakout cuffs and three at the plug backs.
    joints = [("sleeve", name, np.array(p), axis) for name, p, axis in [
        ("charger-lead", [1837., -42., 682.5], Z),
        ("switch-lead", [1880., -42., 650.], Z),
        ("selector-lead", [1932., -42., 650.], Z),
        ("rear-usb-tail", [2430.5, -55., 539.], X),
        ("rear-switch-tail", [2380., -50., 539.], Y)]]
    for name, (_, _, p, axis, *_) in FACES.items():
        tip = p-6.*U-7.6*W if name == "charger" else p-12.75*axis
        joints.append((name+"-plug", name+"-lead", tip, -W if name == "charger" else -axis))
    rows = []
    for boot, wire, p, axis in joints:
        socket, lead = loom[boot], loom[wire]
        u = Z if abs(axis[2]) < .1 else Y
        v = np.cross(axis, u)
        bottom = ray(socket, p, axis, -2., 1.)[-1]
        tip = ray(lead, p, axis, -1., 1.)[0]
        require(.4 < tip-bottom < .65 and abs(tip) < .02, ("Loose end", wire, tip, bottom))
        radial = []
        for depth in (1., 5.8):
            for angle in (np.arange(12)+.15)*np.pi/6.:
                direction = np.cos(angle)*u+np.sin(angle)*v
                pt = p+depth*axis
                radial.append(ray(socket, pt, direction, 0., 6.)[0]-ray(lead, pt, direction, 0., 5.)[0])
        require(.24 < min(radial) and max(radial) < .8, ("Branch offset", wire, radial))
        rows.append(dict(boot=boot, wire=wire, bottom_gap_mm=tip-bottom,
                         radial_range_mm=[min(radial), max(radial)], gap_mm=gap(socket, lead, wire),
                         strike_mm3=displaced(lead, u, socket, wire)))
    return rows


def clips(loom, stock):
    rows = {}
    for name, host, center, axis in [
        ("pocket-clip", "tunnel-pocket-l", [1906., -42., 645.], -Y),
        ("side-clip", "tunnel-cheek-l", [2145., -55., 539.], -Y),
        ("storage-clip", "storage-cassette", [2330., -55., 539.], Z),
    ]:
        clip, panel = loom[name], stock[host]
        p = np.array(center)
        across = np.cross(axis, X)
        pads = []
        for dx in (-7., 0., 7.):
            for dy in (-4., 0., 4.):
                pt = p+dx*X+dy*across
                back = ray(clip, pt, axis, 8., 32.)[-1]
                skin = ray(panel, pt, axis, 8., 36.)[0]
                pads.append(skin-back)
        require(.3 < min(pads) and max(pads) < .81, ("Pad seat", name, pads))
        bore = []
        for angle in np.linspace(-2., 2., 13):
            radial = axis*np.cos(angle)+across*np.sin(angle)
            bore.append(ray(clip, p, radial, 0., 9.)[0]-ray(loom["sleeve"], p, radial, 0., 9.)[0])
        require(.35 < min(bore) and max(bore) < .72, ("Clip seat", name, bore))
        rows[name] = dict(host=host, pad_range_mm=[min(pads), max(pads)],
                          bore_range_mm=[min(bore), max(bore)], clip_mm=gap(clip, panel, name),
                          sleeve_mm=gap(clip, loom["sleeve"], name),
                          pad_strike_mm3=displaced(clip, axis, panel, name),
                          bore_strike_mm3=displaced(clip, across, loom["sleeve"], name))
    return rows


def separation(box, other):
    return np.linalg.norm(np.maximum(0., np.maximum(box[..., :3]-other[..., 3:],
                                                   other[..., :3]-box[..., 3:])), axis=-1)


def clear(a, b, label):
    # Check volumes as well as distances. A surface-only test can miss a
    # thin member entirely inside another part.
    require(common(a, b) is None, ("Intersection", label))
    d = a.min_gap(b, 25.)
    require(d > .20, ("Clearance", label, d))
    return d


def closed(loom, local):
    pairs = {}
    for k, (box, body) in local.items():
        for name, a in loom.items():
            if separation(box, np.array(a.bounding_box())) < 25.:
                pairs[name, k] = clear(a, body, (name, k))
    nearest = {}
    for n in loom:
        d, host = min((v, k) for (name, k), v in pairs.items() if name == n)
        nearest[n] = dict(component_id=host, gap_mm=d)
    internal = {(n, m): clear(a, b, (n, m)) for (n, a), (m, b) in combinations(loom.items(), 2)}
    return dict(nearest=nearest, nearby_pairs=len(pairs), internal_pairs=len(internal),
                minimum_internal_mm=min(internal.values()))


def check_envelopes(loom, boxes, label):
    # The boxes contain whole swept solids. Where bounds alone do not
    # separate them, test the full envelope against the actual loom mesh.
    best = np.inf
    for name, solid in loom.items():
        distances = separation(boxes, np.array(solid.bounding_box()))
        for i in np.flatnonzero(distances < 25.):
            lo, hi = boxes[i, :3], boxes[i, 3:]
            mask = man.Manifold.cube(hi-lo).translate(lo)
            distances[i] = clear(mask, solid, (name, label, i))
        best = min(best, distances.min())
    require(best > 2., (label, best))
    return float(best)


def keepouts(loom, stock):
    # The shelf has no linkage. Outward translations with nonnegative
    # projection on W retain at least the initial plane separation.
    def heights(s):
        return np.asarray(s.to_mesh64().vert_properties)[:, :3] @ W
    top = max(heights(s).max() for s in loom.values())
    shelves = {k: float(heights(stock[k]).min()-top)
               for k in ("charging-mat", "phone-ledge", "charging-shelf-support")}
    require(min(shelves.values()) > .35, ("Tray", shelves))
    engaged = displaced(stock["charging-module-header"], W, loom["charger-plug"], "Seated header")
    # Include the air space inside the duct and the two outlet approaches,
    # which a collision check against hollow shells alone would miss.
    zones = dict(duct=[1700., -44., 453., 2448., 44., 478.],
                 elbow=[2449., -38., 453., 2487., 38., 679.],
                 vents=[2487., -73., 597., 2565., 73., 691.],
                 rear_ports_and_keys=[2503., -47., 542., 2555., 44., 581.],
                 front_ports=[1778., 20., 710., 1840., 75., 766.],
                 fixed_cup=[2138., -34., 591., 2206., 34., 699.],
                 storage=[2239., -68., 565., 2393., 68., 701.])
    return dict(outward_mm=shelves, seated_header_strike_mm3=engaged,
                lower_bounds_mm={k: check_envelopes(loom, np.array([b]), k) for k, b in zones.items()})


# Only the nearby channels. Seat and insert translations are linear.
# Rotations below must match fixed transverse axes in the exported keys.
TRAVEL = {"armrest-slide": -68.*X, "cup-insert": 160.*Z,
          "front-seat-l": 216.*X, "front-seat-r": 216.*X, "thigh-l": -48.*X, "thigh-r": -48.*X}
ANGLES = {"usb-inner": -104., "usb-outer": -104., "armrest": 99., "backrest-l": -108.,
          "backrest-r": -108., "backrest-r/carpet": -54., "passage": -109.,
          "passage/head": -np.degrees(71./850.), "passage/cover": 71.}


def swept(boxes, track, keys):
    rows = keys[track]
    q = np.array([f["q"] for f in rows])
    shift = np.array([f["mm"] for f in rows])
    require(np.allclose(np.linalg.norm(q, axis=1), 1., atol=1.e-10, rtol=0.), track)
    rot = Rotation.from_quat(q)
    if track in TRAVEL:
        travel = TRAVEL[track]
        require(len(rows) == 101 and np.max(rot.magnitude()) < 1.e-10 and
                np.allclose(shift, np.linspace(np.zeros(3), travel, 101), atol=1.e-6, rtol=0.), track)
        return boxes + np.r_[np.minimum(0., travel), np.maximum(0., travel)]
    angle = np.radians(ANGLES[track])
    steps = 100 if track.startswith("passage") else 108 if track.startswith("backrest") else abs(ANGLES[track])
    require(len(rows) == steps+1 and np.allclose(rot.as_rotvec(),
            np.linspace(np.zeros(3), Y*angle, len(rows)), atol=1.e-9, rtol=0.), track)
    r = rot.as_matrix()
    origin = np.linalg.lstsq(np.eye(3)-r[-1], shift[-1], rcond=None)[0]
    require(np.max(abs(origin-origin@r.transpose(0, 2, 1)-shift)) < 1.e-5, ("Pivot", track))
    center = (boxes[:, :3]+boxes[:, 3:])*.5
    half = (boxes[:, 3:]-boxes[:, :3])*.5
    moved = center@r.transpose(0, 2, 1)+shift[:, None, :]
    extent = half@abs(r.transpose(0, 2, 1))
    # Bound every corner's arc between consecutive keys by its sagitta.
    radius = np.linalg.norm((abs(center-origin)+half)[:, [0, 2]], axis=1)
    extra = radius[:, None]*(1.-np.cos(angle/(2.*steps)))+.001
    return np.column_stack(((moved-extent).min(axis=0)-extra, (moved+extent).max(axis=0)+extra))


def motion(loom, groups, keys):
    result = {}
    for track in sorted(TRAVEL.keys() | ANGLES.keys()):
        boxes = groups[track]
        require(boxes, ("Missing moving parts", track))
        if track == "backrest-r":
            # The closed passage moves with the wide backrest. Its own
            # controls run only with the backrest upright.
            boxes = boxes+[b for k, members in groups.items() if k.startswith("passage") for b in members]
        envelope = swept(np.array(boxes), track, keys)
        parent = "armrest" if track == "armrest-slide" else (
            "front-seat-"+track[-1] if track.startswith("thigh-") else "")
        if parent:
            envelope = swept(envelope, parent, keys)
        result[track] = dict(pieces=len(boxes), keys=len(keys[track]), parent=parent,
                             lower_bound_mm=check_envelopes(loom, envelope, track))
    return result


def stl_check(mesh, path):
    raw = path.read_bytes()
    count, = struct.unpack_from("<I", raw, 80)
    require(count == len(mesh.faces) and len(raw) == 84+50*count, ("STL size", mesh.id))
    data = np.frombuffer(raw, [("n", "<3f4"), ("pts", "<f4", (3, 3)), ("attr", "<u2")], offset=84)
    vertices = data["pts"].astype(float)
    error = abs(vertices-mesh.vertices[mesh.faces]).max()
    require(error < .001, ("STL millimetres", mesh.id, error))
    a, b, c = vertices.transpose(1, 0, 2)
    cross = np.cross(b-a, c-a)
    area2 = np.linalg.norm(cross, axis=1, keepdims=True)
    require(area2.min() > 0. and abs(cross/area2-data["n"]).max() < 1.e-6, ("STL normals", mesh.id))
    return dict(triangles=count, max_position_error_mm=float(error), minimum_area_mm2=float(area2.min()/2.))


def records(path):
    for m in glb(path):
        yield m.meta, np.r_[m.vertices.min(axis=0), m.vertices.max(axis=0)], lambda m=m: m


def check(rows, tracks, stls):
    loom, local, scales, seen = {}, {}, {}, set()
    groups = defaultdict(list)
    bounds = np.array([1800., -90., 520., 2510., 60., 770.])
    for meta, box, load in rows:
        key = meta["component_id"]
        require(key not in seen, ("Duplicate", key))
        seen.add(key)
        track = meta["motion_track"]
        if track:
            groups[track].append(box)
        if key.startswith(LOOM):
            name = key[len(LOOM):]
            require(not track and meta["assembly_id"] == "centre-console" and meta["fit_verified"] is False,
                    ("Unexpected loom assignment", key))
            require(np.all(box[:3] >= bounds[:3]) and np.all(box[3:] <= bounds[3:]), ("Location", key))
            mesh = load()
            loom[name] = mesh.solid()
            require(len(loom[name].decompose()) == 1, ("Disconnected", key))
            scales[name] = stl_check(mesh, stls[key])
        elif key.startswith(CONSOLE) or separation(box, bounds) < 25.:
            require(not track or track in ANGLES or track in TRAVEL, ("Unchecked track near console", key))
            local[key] = (box, load().solid())
    require(loom.keys() == NAMES, ("Loom identity", loom.keys() ^ NAMES))
    stock = {k[len(CONSOLE):]: body for k, (_, body) in local.items() if k.startswith(CONSOLE)}
    require({"tunnel-air-duct", "front-socket-housing", "rear-usb-lower", "rear-usb-upper",
             "rear-vents", "seat-heater-key-l", "seat-heater-key-r", "cup-liner", "storage-cassette",
             "charging-cover-inner", "charging-cover-outer", "removable-cup-frame"} <= stock.keys(),
            "Missing console geometry")
    return dict(fit_verified=False, units="mm", screened_parts=len(seen)-len(loom),
                closed=closed(loom, local), interfaces=interfaces(loom, stock),
                lead_seats=branches(loom), supports=clips(loom, stock), stls=scales,
                access=keepouts(loom, stock), swept=motion(loom, groups, tracks))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    vehicle, reports = args.root/"vehicle.glb", args.root/"reports"
    motion_file = reports/"motion.json"
    parts = json.loads((reports/"parts.json").read_text())["components"]
    paths = {p["component_id"]: args.root/p["stl"] for p in parts if p["component_id"].startswith(LOOM)}
    result = check(records(vehicle), json.loads(motion_file.read_text())["tracks"], paths)
    result.update(glb_sha256=sha256(vehicle), motion_sha256=sha256(motion_file))
    (args.out or reports/"console-loom-check.json").write_text(json.dumps(result, indent=2, allow_nan=False)+"\n")
    print("Console loom checks passed.", result["closed"]["nearby_pairs"], "nearby pairs.")
