"""One-piece, filled display model in the parked vehicle's millimetre frame."""
import ctypes as ct
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
from tempfile import TemporaryDirectory

import numpy as np
import manifold3d as man
from scipy import ndimage as nd

from p2_geometry import require, solid
from project_solid_archive import print_archive
from project_solid_mesh import compact, joined, save_json, single, stats, stl_bytes, stl_points, write_file
from project_solid_shell import boundary, contacts


def charts(n, front, rear, y, z):
    for k in range(6):
        side = k < 4
        u = np.arange((3 if side else 1) * n + 1) * (2. / n) - 1
        origin = np.empty((len(u), 3))
        direction = np.zeros_like(origin)
        origin[:] = (front, y, z)
        if side:
            t = np.clip(u, 0, 4)
            origin[:, 0] += (rear-front) * t / 4
            direction[:, 0] = u - t
            direction[:, 1 + k % 2] = 1 if k < 2 else -1
            tangent = np.cross([1., 0., 0.], direction[0])
        else:
            origin[:, 0] = front if k == 4 else rear
            direction[:, 0] = -1 if k == 4 else 1
            direction[:, 1] = u
            tangent = np.array([0., 0., 1.])
        yield origin, direction, tangent


def sample(lib, triangles, n, pose):
    rays = list(charts(n, *pose))
    params = np.vstack([np.vstack((v, np.stack((o, d), axis=1).reshape(-1, 3))) for o, d, v in rays])
    size = (4*(3*n+1)+2*(n+1)) * (n+1)
    values = np.zeros(size)
    b = np.ascontiguousarray(triangles, dtype=np.float64)
    require(0 < len(b) < 2**31 and b.shape == (len(b), 3, 3) and np.isfinite(b).all() and
            n >= 32 and n % 32 == 0, "Bad print input")
    require(lib.cast_surface(ct.c_void_p(b.ctypes.data), len(b), ct.c_void_p(params.ctypes.data),
                             n, ct.c_void_p(values.ctypes.data)) == 0, "Outermost ray intersections")
    return values


def charts_data(values, n):
    start = 0
    for k in range(6):
        w = 3*n + 1 if k < 4 else n+1
        count = w * (n+1)
        yield values[start:start+count].reshape(n+1, w)
        start += count
    require(start == len(values), "Missing samples")


def skin_inputs(scene):
    # Use the actual installed underfloor, liners and external fittings.
    # The one-piece solid fills the cabin and bridges open sheet seams.
    body, mirrors = [], {"r": [], "l": []}
    for s in scene.surfaces:
        key = s["id"]
        if key.startswith("mirrors-"):
            if s["source"] == "project":
                x, f = scene.read(s)
                mirrors[key[-1]].append((key, x[f]))
            continue
        if s["source"] in ("project", "screen") or key.startswith((
                "underbody-", "wheel-wells-front-liner-", "wheel-wells-rear-liner-",
                "handles-", "markings-", "smartzone-", "rear-bumper-plate-",
                "front-bumper-front-tow-eye-cap-", "front-bumper-front-flank-sensor-")):
            x, f = scene.read(s)
            body.append(x[f])
    return np.vstack(body), mirrors


def stitch(z):
    for k in range(4):
        a, b = z[k][-1], z[(k+1) % 4][0]
        a[:] = b[:] = np.maximum(a, b)
    for t, j in [(4, 0), (5, -1)]:
        for k, edge in enumerate((z[t][:,-1], z[t][-1,::-1], z[t][::-1,0], z[t][0])):
            a = z[k][:,j]
            a[:] = edge[:] = np.maximum(a, edge)
    # One final pass makes the three chart corners identical.
    for k in range(4):
        a, b = z[k][-1], z[(k+1) % 4][0]
        a[:] = b[:] = np.maximum(a, b)


def close_depth(raw, radius, relief, blur):
    # Fill the open render sheets just below the recorded edge. A shallow
    # recess preserves panel divides. Larger openings require local infill.
    valid = raw > 0
    require(valid.any(), "No surface crossings")
    if not valid.all():
        index = nd.distance_transform_edt(~valid, return_distances=False, return_indices=True)
        z = raw[tuple(index)]
    else:
        z = raw.copy()
    # A constant exterior for the erosion avoids flattening chart edges.
    top = nd.maximum_filter(z, size=2*radius + 1, mode="nearest")
    top = nd.minimum_filter(top, size=2*radius + 1, mode="constant", cval=0.)
    z = np.maximum(z, top - relief)
    z[~valid] -= relief
    return np.ascontiguousarray(nd.gaussian_filter(z, blur, mode="nearest"))


def mesh(lib, charts_z, pose, tolerance):
    n = charts_z[0].shape[0] - 1
    output = []
    stitch(charts_z)
    for k, (z, (o, d, v)) in enumerate(zip(charts_z, charts(n, *pose))):
        h, w = z.shape
        tri = np.empty((h*w*3, 3), dtype='i4')
        count = lib.tessellate(ct.c_void_p(z.ctypes.data), w, h, ct.c_double(tolerance),
                               ct.c_void_p(tri.ctypes.data), tri.size)
        require(0 < count <= len(tri), "Adaptive triangulation")
        used, f = np.unique(tri[:count], return_inverse=True)
        j, i = np.divmod(used, w)
        x = o[i] + (d[i] + ((j*2./n - 1)[:, None] * v)) * z[j, i, None]
        f = f.reshape(-1, 3)
        output.append((x, f[:, ::-1] if k == 5 else f))
    x, f = compact(*joined(output))
    require(not len(boundary(x, f)), "Unstitched chart")
    return x, f


def axle(x, y0, y1, radius):
    return man.Manifold.cylinder(y1-y0, radius, quality=192).rotate((-90, 0, 0)).translate((x, y0, 345))


def union(parts):
    return man.Manifold.batch_boolean(parts, man.OpType.Add)


def checked(obj):
    require(obj.status() == man.Error.NoError and obj.volume() > 0 and obj.genus() == 0 and
            len(obj.decompose()) == 1, "Expected one filled display solid")
    return obj


def wheel(lib, native, records, profile, axle_name):
    # Sample the profile's actual tyre, forging, cap and fasteners in the
    # vehicle frame. Fill spoke openings and the centre for a solid print.
    x0 = 860. if axle_name == "front" else 3595.
    axis = profile[axle_name]
    y0 = axis["track_mm"] / 2
    parts = []
    for k, rec in records.items():
        if (k.startswith(axle_name+"-wheels-") and k.endswith("-r") and
                any(tag in k for tag in ("-rim-", "-tyre-", "-centre-cap-", "-lug-bolt-"))):
            parts.append(stl_points((native / rec["stl"]).read_bytes()))
    require(len(parts) == 8, "Unexpected wheel references")
    xyz = np.ascontiguousarray(np.vstack(parts), dtype="d")
    # Parallel rays across the face avoid stretching the spokes towards
    # the wheel centre. Turn the rays through the sidewall and tread, then
    # cap the inboard side behind a solid web. All samples come from this
    # wheel profile. The stud supporting the print is separate.
    count, bands = 512, 156
    center = np.array([x0, y0, 345.])
    angle = np.arange(count) * (2*np.pi / count)
    radial = np.column_stack((np.cos(angle), np.zeros(count), np.sin(angle)))
    side = np.array([0., 1., 0.])
    rim = 303.
    radii = np.arange(1, bands+1) * (rim / bands)
    front = center + radii[:, None, None] * radial[None]
    arc = np.linspace(0., np.pi, 125)[1:, None, None]
    turns = np.sin(arc) * radial[None] + np.cos(arc) * side
    origin = np.concatenate((front, np.broadcast_to(front[-1], turns.shape)))
    direction = np.concatenate((np.broadcast_to(side, front.shape), turns))
    rays = np.stack((origin, direction), axis=2)
    depth = np.zeros(rays.shape[:2])
    require(lib.cast_wheel(ct.c_void_p(xyz.ctypes.data), len(xyz), ct.c_void_p(rays.ctypes.data),
                           depth.size, ct.c_void_p(depth.ctypes.data)) == 0, "Wheel sampling")
    depth[:bands] = np.maximum(depth[:bands], 31.)
    require((depth > 0).all(), "Missing tyre profile")
    depth = nd.gaussian_filter(depth, (.82, .85), mode=("nearest", "wrap"))
    surface = origin + direction * depth[:, :, None]
    front_center = center + side * depth[0].mean()
    inner = center - side * 79 + radial * 264
    back_center = center - side * 79
    x = np.vstack((front_center, surface.reshape(-1, 3), inner, back_center))
    rings = np.arange(1, len(x)-1).reshape(-1, count)
    nxt = np.roll(rings, -1, axis=1)
    faces = [np.column_stack((np.zeros(count, dtype=int), nxt[0], rings[0])),
             np.column_stack((np.full(count, len(x)-1), rings[-1], nxt[-1]))]
    a, b, c, d = (q.ravel() for q in (rings[:-1], nxt[:-1], rings[1:], nxt[1:]))
    f = np.vstack((*faces, np.column_stack((a, b, d)), np.column_stack((a, d, c))))
    bottom = float(xyz[:, :, 2].min())
    x[:, 2] = np.maximum(x[:, 2], bottom)
    body = checked(solid(x, f)).simplify(.26)
    return checked(body), bottom


def head(lib, items, hand):
    # Sample each mirror independently to keep the negative space between
    # the cap and door. Only its short pedestal is solid-filled by a hull.
    triangles = np.vstack([p for key, p in items if "pedestal" not in key])
    post = np.vstack([p for key, p in items if "pedestal" in key])
    pose = (1660., 1692., hand*879., 1042.)
    rays = sample(lib, triangles, 96, pose)
    panels = [close_depth(raw, 6, 4, .95) for raw in charts_data(rays, 96)]
    v, f = mesh(lib, panels, pose, .25)
    housing = checked(solid(v, f)).simplify(.19)
    return checked(union([housing, man.Manifold.hull_points(post.reshape(-1, 3))]))


def envelope(lib, scene):
    body, mirrors = skin_inputs(scene)
    n, pose = 1024, (860., 3595., 0., 598.)
    measured = sample(lib, body, n, pose)
    raw = list(charts_data(measured, n))
    surfaces = []
    for depth, (origin, direction, tangent) in zip(raw, charts(n, *pose)):
        z = close_depth(depth, 12, 12, 1.25)
        slope = np.linspace(-1., 1., n+1)[:, None]
        up = direction[:, 2][None] + tangent[2]*slope
        side = abs(direction[:, 1][None] + tangent[1]*slope)
        aft = direction[:, 0][None] + tangent[0]*slope
        # Give each open wheel well a continuous underside before cutting
        # the recess. These hidden floors interpolate the splash shields.
        for center, floor in ((860., 160.), (3595., 199.)):
            radius = 850.
            opening = ((np.abs(origin[:, 0]+aft*radius-center) < 406) &
                       (side > .999) & (up*radius < 102.))
            z[opening] = np.maximum(z[opening], radius)
            below = (598-floor) / np.maximum(-up, .1)
            gap = abs(origin[:, 0]+aft*below-center)
            blend = (np.clip((490.-gap)/65, 0., 1.) * np.clip((side*below-220)/60, 0, 1) *
                     np.clip((-up-.41)/.075, 0, 1))
            z = z*(1-blend) + below*blend
        surfaces.append(np.minimum(z, (598-body[:, :, 2].min()) / np.maximum(-up, .1)))
    x, f = mesh(lib, surfaces, pose, .55)
    cutters = []
    for center in (860., 3595.):
        arch = union([axle(center, 478, 1200, 395), man.Manifold.cube((790, 722, 445))
                      .translate((center-395, 478, -100))])
        cutters.extend([arch, arch.mirror((0, 1, 0))])
    skin = checked(solid(x, f) - union(cutters)).simplify(.35)
    # Quantize only once before the remaining unions.
    m = checked(skin).to_mesh64()
    core = checked(solid(single(m.vert_properties), np.asarray(m.tri_verts)))
    heads = [head(lib, mirrors[k], sign) for k, sign in (("l", -1), ("r", 1))]
    all_surfaces = [body] + [v for hand in mirrors.values() for _, v in hand]
    lo = np.min([q.min((0, 1)) for q in all_surfaces], axis=0)
    hi = np.max([q.max((0, 1)) for q in all_surfaces], axis=0)
    return checked(union([core, *heads])), lo, hi


def restore_limits(v, lo, hi):
    # Ray spacing and simplification can miss a peak by a fraction of a
    # millimetre. Restore only that extremal band. Never scale the vehicle
    # to a nominal dimension, recenter it or move a wheel hub.
    x = v.copy()
    for j in range(3):
        for sign, limit in ((1, hi[j]), (-1, lo[j])):
            peak = (sign*x[:, j]).max() * sign
            shift = limit - peak
            require(abs(shift) < 1., "Sampled extremum out of bounds")
            t = np.clip(1. - abs(x[:, j]-peak)/8., 0, 1)
            x[:, j] += shift * t*t*(3.-2.*t)
    return single(x)


def finish_mesh(obj, lo, hi, scaled=True):
    for epsilon in (2e-7, 4e-7, 1e-6, 2e-6):
        value = checked(obj.with_precision(epsilon).remove_degenerates()).to_mesh64()
        v = restore_limits(value.vert_properties, lo, hi)
        f = np.asarray(value.tri_verts, dtype=np.int64)
        if len(contacts(v, f)) or scaled and len(contacts(single(v/24), f)):
            continue
        require(not len(boundary(v, f)), "Open display mesh")
        checked(solid(v, f))
        return v, f
    raise ValueError("Print did not survive binary32 conversion")


def print_set(lib, native, scene, out):
    doc = json.loads((out / "reports/parts.json").read_bytes())
    wheels = json.loads((out / "reports/wheels.json").read_bytes())
    records = doc["alternate_wheel_stl"]
    records["factory20"] = {r["component_id"]: r for r in doc["components"]}
    require([w["id"] for w in wheels] == ["factory20", "square20", "study19", "study21"],
            "Unexpected wheel variants")
    base, lo, hi = envelope(lib, scene)
    x, f = finish_mesh(base, lo, hi, scaled=False)
    write_file(out / "layers/base-envelope-mm.stl", stl_bytes(x, f))
    print("Body envelope", len(f), "triangles", flush=True)
    reports = {}
    for profile in wheels:
        name = profile["id"]
        lower = lo.copy()
        parts = [base]
        for axle_name, station in (("front", 860.), ("rear", 3595.)):
            # Both wheel studies use a symmetric parked axle. Mirror across
            # the vehicle centre plane only after applying the specific track.
            rim, ground = wheel(lib, native, records[name], profile, axle_name)
            lower[2] = min(lower[2], ground)
            hub = checked(rim + axle(station, 390, 815, 91.25))
            parts.extend([hub, hub.mirror((0, 1, 0))])
        x, f = finish_mesh(checked(union(parts)), lower, hi)
        scaled = single(x/24)
        detail = stats(x, f, check=False)
        require(detail["shells"] == 1 and detail["genus"] == 0, "Print topology")
        detail.update(scale_denominator=24, scaled_spans_mm=np.ptp(scaled, axis=0).tolist(),
                      fit_verified=False, source="Parked project surfaces and installed wheel study",
                      method="Filled display solid from outer ray intersections, adaptive triangulation and "
                             "estimated seam closure. Filled cabin, wheel backing, hidden webs, convex mirror "
                             "pedestals and simplified relief. No validated print, joint or physical fit.")
        reports[name] = detail
        if name == "factory20":
            write_file(out / "print/factory20-full-mm.stl", stl_bytes(x, f))
            write_file(out / "print/factory20-1to24.stl", stl_bytes(scaled, f))
            print_archive(native, out / "print/factory20-full-mm.3mf", x, f, 1)
        print_archive(native, out / "print" / (name+"-1to24.3mf"), scaled, f, 24)
        print(name, detail["triangles"], detail["scaled_spans_mm"], flush=True)
    save_json(out / "reports/prints.json", reports)


def prints(native, scene, out):
    with TemporaryDirectory(prefix="print-", dir=out) as temp:
        target = Path(temp) / "rays.so"
        flag = "-dynamiclib" if sys.platform == "darwin" else "-shared"
        compiler = shlex.split(os.getenv("CXX", "c++"))
        subprocess.run([*compiler, "-std=c++17", "-O3", "-fPIC", "-ffp-contract=off", flag,
                        str(Path(__file__).with_name("project_solid_rays.cpp")), "-o", str(target)],
                       check=True, env={**os.environ, "TMPDIR": str(Path(temp).resolve())})
        print_set(ct.CDLL(str(target.resolve())), native, scene, out)
