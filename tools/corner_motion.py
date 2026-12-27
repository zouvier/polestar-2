"""Audit source-frame hood and liftback motion records, without inspection offsets.

Run python3 tools/corner_motion.py MODEL or --self-test. No output files.
This optional regression covers the stock linkage prescription and the listed
part registrations. It does not measure clearances or validate physical fit.
"""
import argparse
import json
from math import cos, sin, radians, sqrt, dist
from pathlib import Path
import struct

A, B = (1130., 0., 874.), (1232., 0., 878.)
C, D = (1275.25, 0., 928.), (1326., 0., 941.)
GATE = (3488., 0., 1387.)
LIMITS = {"hood": 58, "liftback": 60}
ORIGIN = (0., 0., 0.)


def require(ok, detail):
    if not ok:
        raise ValueError(detail)


def sub(x, y):
    return tuple(a - b for a, b in zip(x, y))


def add(x, y):
    return tuple(a + b for a, b in zip(x, y))


def scale(x, a):
    return tuple(t * a for t in x)


def cross(a, b):
    x, y, z = a
    i, j, k = b
    return y*k-z*j, z*i-x*k, x*j-y*i


def pose(driver, angle):
    """Return signed Y angle in radians, then translation in source mm."""
    require(0 <= angle <= LIMITS[driver], (driver, angle))
    if angle == 0:
        return 0., ORIGIN
    t = radians(angle if driver == "hood" else -angle)

    def rotate(p):
        x, y, z = p
        return cos(t)*x + sin(t)*z, y, cos(t)*z - sin(t)*x

    if driver == "liftback":
        return t, sub(GATE, rotate(GATE))
    # Two circle intersection, choosing the branch through the closed joint.
    vec = sub(sub(B, A), rotate(sub(D, C)))
    d = dist(vec, ORIGIN)
    u = scale(vec, 1/d)
    v = (-u[2], 0., u[0])
    r, s = dist(A, C), dist(B, D)
    x = (d*d + r*r - s*s)/(2*d)
    y = sqrt(r*r - x*x)
    new_c = add(A, add(scale(u, x), scale(v, y)))
    return t, sub(new_c, rotate(C))


def apply(row, p):
    q = row[:3]
    return add(add(p, row[4:]), scale(cross(q, add(cross(q, p), scale(p, row[3]))), 2))


def expected():
    core = {"panels-hood": "hood", "panels-liftback": "liftback",
            "panels-rear-bumper-cover": "",
            "closure-structure-liftback-bottom-return": "liftback"}
    for side in ("-l", "-r"):
        for part in ("headlights-headlamp-cover", "tail-lamps-inboard-lamp-return",
                     "tail-lamps-outer-tail-lamp-cover", "panels-front-fender",
                     "hatch-linkage-gate-hinge-fork", "hatch-linkage-gate-hinge-pivot"):
            core[part+side] = ""
        for part in ("tail-lamps-liftback-light-return", "tail-lamps-liftback-light-edge",
                     "hatch-linkage-gate-hinge-upper-leaf", "hatch-linkage-gate-hinge-upper-bush"):
            core[part+side] = "liftback"
    return core


def check_parts(parts, nodes):
    require(parts.keys() == nodes.keys(), "different GLB and report IDs")
    for key, track in expected().items():
        for source in (parts, nodes):
            part = source[key]
            require(part["motion_track"] == track and part["fit_verified"] is False, key)


def check_tables(motion, playback):
    require(playback["steps_per_unit"] == 10 and playback["fit_verified"] is False and
            motion["fit_verified"] is False, "playback metadata")
    checks = motion["checks"]
    joint_list = {"base-a": A, "base-b": B, "end-a": C, "end-b": D, "gate": GATE}
    for key, anchor in joint_list.items():
        require(tuple(checks["joints"][key]["point_mm"]) == anchor, key)
    summary = {}
    for driver, limit in LIMITS.items():
        channel = motion["channels"][driver]
        require((channel["max"], channel["unit"], channel["parent"]) == (limit, "deg", ""), driver)
        fine = "gate_passage" if driver == "liftback" else "hood_passage"
        tables = [("integer", motion["tracks"], 1, limit+1),
                  ("playback", playback["tracks"], 10, 10*limit+1),
                  ("release", checks[fine], 100, 351)]
        owned = {k for k in motion["tracks"] if k.split("/")[0] == driver}
        joints = {k: j for k, j in checks["joints"].items()
                  if any(j[s].split("/")[0] == driver for s in ("a", "b"))}
        audit = summary[driver] = {"basis": channel["basis"], "limits_deg": [0, limit]}
        for name, table, step, count in tables:
            tracks = {key: rows for key, rows in table.items() if key.split("/")[0] == driver}
            require(set(tracks) == owned and driver in tracks, name)
            require(all(len(rows) == count for rows in tracks.values()), name)
            peak_q = peak_t = 0.
            for key in owned:
                key0 = tracks[key][0]
                flat = key0 if name == "playback" else key0["q"] + key0["mm"]
                require(flat == [0., 0., 0., 1., 0., 0., 0.], key+" closed")
            errs = {k: 0. for k in joints}
            for i in range(count):
                def read(key):
                    if not key:
                        return [0., 0., 0., 1., 0., 0., 0.]
                    row = tracks[key][i]
                    row = row if name == "playback" else row["q"] + row["mm"]
                    require(len(row) == 7 and all(abs(x) < 1.e5 for x in row), key)
                    require(abs(dist(row[:4], [0]*4)-1.) < 1.e-10, key)
                    return row
                theta, shift = pose(driver, i/step)
                row = read(driver)
                peak_q = max(peak_q, dist(row[:4], (0., sin(theta/2), 0., cos(theta/2))))
                peak_t = max(peak_t, dist(row[4:], shift))
                for key, joint in joints.items():
                    p = joint["point_mm"]
                    err = dist(apply(read(joint["a"]), p), apply(read(joint["b"]), p))
                    errs[key] = max(errs[key], err)
            require(peak_q < 1.e-10 and peak_t < 1.e-7 and max(errs.values()) < 1.e-7,
                    (name, driver, peak_q, peak_t, errs))
            audit[name] = dict(keys=count, max_delta_q=peak_q, max_delta_mm=peak_t,
                               max_joint_error_mm=errs)
    return summary


def audit(root):
    reports = root/"reports"
    motion, playback, parts = (json.loads((reports/(f+".json")).read_bytes())
                               for f in ("motion", "playback", "parts"))
    with (root/"vehicle.glb").open("rb") as f:
        magic, version, _, length, kind = struct.unpack("<4sIII4s", f.read(20))
        require((magic, version, kind) == (b"glTF", 2, b"JSON"), "GLB")
        data = json.loads(f.read(length))
    nodes = [n["extras"] for n in data["nodes"] if "mesh" in n]
    listed = parts["components"]
    by_id = lambda rows: {p["component_id"]: p for p in rows}
    require(len(by_id(nodes)) == len(nodes) == len(listed) == len(by_id(listed)), "duplicate ID")
    check_parts(by_id(listed), by_id(nodes))
    return dict(corner_tracks=expected(), tables=check_tables(motion, playback))


def selftest():
    for driver, limit in LIMITS.items():
        require(pose(driver, 0) == (0., ORIGIN), driver)
        for angle in (0.01, 1., limit/2, limit):
            t, shift = pose(driver, angle)
            row = (0., sin(t/2), 0., cos(t/2), *shift)
            if driver == "hood":
                for a, b in ((A, C), (B, D)):
                    require(abs(dist(a, apply(row, b))-dist(a, b)) < 1.e-8, b)
                require(apply(row, (268., 767., 802.))[2] > 802., "hood direction")
            else:
                require(dist(apply(row, GATE), GATE) < 1.e-8, driver)
                require(apply(row, (4445., 625., 972.))[2] > 972., "gate direction")
        for value in (-0.01, limit+0.01):
            try:
                pose(driver, value)
            except ValueError:
                continue
            raise AssertionError("out of range angle accepted")
    test = {k: dict(motion_track=v, fit_verified=False) for k, v in expected().items()}
    check_parts(test, test)
    altered = dict(test, **{"tail-lamps-inboard-lamp-return-r":
                            dict(motion_track="liftback", fit_verified=False)})
    try:
        check_parts(test, altered)
    except ValueError:
        return
    raise AssertionError("moving fixed lamp accepted")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", nargs="?", type=Path)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        selftest()
        print("PASS corner motion analytic controls")
    if args.model:
        print(json.dumps(audit(args.model), indent=2, allow_nan=False))
    elif not args.self_test:
        parser.error("specify MODEL or --self-test")
