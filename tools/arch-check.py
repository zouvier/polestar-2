"""Check liner coverage and the full rotation envelopes with the exported GLBs.

A temporary C++ library rasterizes the visible materials and finds extrema
on transverse strips. Its finer grid is deliberately out of registration
with the generator. Compare intervals for consistency, not identity.
"""

import argparse
import ctypes as C
import json
import os
import subprocess
import tempfile
from collections import Counter
from dataclasses import replace
from pathlib import Path

import numpy as np
from p2_geometry import glb, require, sha256

STEP, START, COUNT = 0.0625, 300.017, 12800


def compile_audit(folder):
    source = Path(__file__).with_name("arch-scan.cpp")
    dll = Path(folder) / "arch.so"
    subprocess.run(
        [
            os.environ.get("CXX", "c++"),
            "-std=c++17",
            "-O3",
            "-fPIC",
            "-shared",
            str(source),
            "-o",
            str(dll),
        ],
        check=True,
    )
    lib = C.CDLL(str(dll))
    a = np.ctypeslib.ndpointer(dtype=np.float64, flags="C_CONTIGUOUS")
    lib.sweep_edges.argtypes = [a, C.c_int, *[C.c_double] * 4, C.c_int, C.c_int, a]
    lib.sweep_edges.restype = C.c_int
    lib.raster.argtypes = [
        a,
        C.c_int,
        a,
        np.ctypeslib.ndpointer(dtype=np.int32, flags="C_CONTIGUOUS"),
        C.c_int,
        C.c_int,
        C.c_int,
    ]
    lib.raster.restype = None
    return lib


def visible(lib, stock, axle, side):
    dims = (364, 860)
    depth = np.full(dims, -np.inf)
    ids = np.zeros(dims, dtype=np.int32)
    names = ["air"]
    start = np.array([axle - 430 + 0.372, 0, 401.139])
    for part in stock:
        low = part.vertices.min(0) - start
        high = part.vertices.max(0) - start
        if low[0] >= dims[1] or low[2] >= dims[0] or high[0] < 0 or high[2] < 0:
            continue
        pts = (part.vertices - start) * [1, 1 if side == "r" else -1, 1]
        tri = np.ascontiguousarray(pts[part.faces])
        lib.raster(tri, len(tri), depth, ids, dims[1], dims[0], len(names))
        names.append(part.finish)
    z, x = np.indices(dims, dtype=float)
    z += start[2] - 345
    x += start[0] - axle
    th = np.degrees(np.arctan2(z, x))
    rad = np.hypot(x, z)
    test = (rad >= 353) & (rad < 400) & (th >= 35) & (th <= 145)
    totals = Counter(names[i] for i in ids[test])
    require(
        sum(totals.values()) > 33000 and totals["Wheel liner"] > 20000,
        (axle, side, totals),
    )
    require(
        not (
            set(totals)
            - {"Wheel liner", "Forged graphite", "Weather seal", "Gloss black"}
        ),
        ("unexpected material", axle, side, totals),
    )
    return dict(totals)


def envelope(lib, parts, axle, moving):
    low = np.full(COUNT, -np.inf if moving else np.inf)
    for part in parts:
        tri = np.ascontiguousarray(part.vertices[part.faces])
        require(
            lib.sweep_edges(
                tri, len(tri), axle, 345.0, STEP, START, COUNT, int(moving), low
            )
            == 0,
            part.id,
        )
    index = np.flatnonzero(np.isfinite(low))
    require(len(index) > 0, "empty envelope")
    return index, low[index]


def interval(fixed, wheel):
    # Establish an upper bound using one feasible pair in the thinnest
    # in-plane section. Only other strips inside that axial range matter.
    u, a = fixed
    v, b = wheel
    i = a.argmin()
    high = np.hypot(a[i] - b, (np.abs(u[i] - v) + 1) * STEP).min()
    low = np.inf
    for start in range(0, len(u), 128):
        s = slice(start, start + 128)
        first, last = v.searchsorted(
            [u[s][0] - high / STEP - 2, u[s][-1] + high / STEP + 2]
        )
        if last <= first:
            continue
        dy = np.abs(u[s, None] - v[first:last]) * STEP
        dr = a[s, None] - b[first:last]
        low = min(
            low, np.sqrt((np.maximum(dy - STEP, 0) ** 2 + np.maximum(dr, 0) ** 2).min())
        )
        high = min(high, np.sqrt(((dy + STEP) ** 2 + dr**2).min()))
    require(0 < low <= high <= low + 2 * STEP + 1.0e-7, (low, high))
    return [float(low), float(high)]


def maximum_case(parts, source, ref, x, side):
    """Rebuild the sensitivity from the exported tyre rather than the C++ radii."""
    pages = {(19, 45): (711, 54), (20, 40): (712, 60), (21, 35): (711, 66)}
    diameter, page = pages[source["rim_diameter_in"], source["aspect_pct"]]
    width = {8: 253, 8.5: 258, 9: 263}[source["bead_width_in"]]
    require(
        source["section_mm"] == 245
        and ref["width_mm"] == width
        and ref["diameter_mm"] == diameter
        and ref["page"] == page,
        ref,
    )
    (tyre,) = (p for p in parts if "-tyre-" in p.id)
    a = tyre.vertices
    centre = np.array([x, (a[:, 1].min() + a[:, 1].max()) * 0.5, 345.0])
    require(
        abs(2 * abs(centre[1]) - source["track_mm"]) < 0.001
        and (centre[1] < 0) == (side == "l"),
        tyre.id,
    )
    outer = abs(centre[1]) + width * 0.5
    require(
        abs(outer - ref["outer_abs_y_mm"]) < 0.001
        and abs(929.5 - outer - ref["inboard_of_body_extreme_mm"]) < 0.001,
        ref,
    )
    d = a - centre
    radial = diameter / (2 * np.hypot(d[:, 0], d[:, 2]).max())
    points = centre + d * [radial, width / np.ptp(a[:, 1]), radial]
    require(abs(np.abs(points[:, 1]).max() - outer) < 0.001, tyre.id)
    return [replace(p, vertices=points) if p is tyre else p for p in parts]


def inspect(root, lib):
    wheels = json.loads((root / "reports" / "wheels.json").read_text())
    stock = list(glb(root / "vehicle.glb"))
    fixed = {}
    masks = {}
    for row, x in (("front", 860), ("rear", 3595)):
        for side in "lr":
            masks[row + "-" + side] = visible(lib, stock, x, side)
            for family, key in (("liner", "liner_assembly"), ("arch", "arch_trim")):
                part_id = f"{row}-{family}-{side}"
                group = [p for p in stock if p.meta["assembly_id"] == part_id]
                fixed[row, x, side, key] = envelope(lib, group, x, False), len(group)
    outputs = []
    expanded = []
    layers = {}
    for setup in wheels:
        layer = setup["id"]
        path = root / "layers" / (layer + ".glb")
        layers[layer] = sha256(path)
        batch = list(glb(path))
        for row, x in (("front", 860), ("rear", 3595)):
            for side in "lr":
                parts = [
                    p for p in batch if p.meta["assembly_id"] == f"{row}-wheel-{side}"
                ]
                axle = setup["model_check"][row]
                full = "left" if side == "l" else "right"
                nominal = axle["wheelhouse"][full]
                cases = [(outputs, parts, nominal)]
                if "maximum_case" in axle:
                    wide = maximum_case(
                        parts, setup[row], axle["maximum_case"], x, side
                    )
                    cases.append((expanded, wide, nominal["maximum_case"]))
                for results, group, reference in cases:
                    moving = envelope(lib, group, x, True)
                    for key in ("liner_assembly", "arch_trim"):
                        ref = reference[key]
                        shape, num = fixed[row, x, side, key]
                        require(
                            ref["state"] == "separated_in_model"
                            and num == ref["fixed_parts"]
                            and len(parts) == ref["rotating_parts"],
                            (layer, row, side, key, num, len(parts)),
                        )
                        alt = interval(shape, moving)
                        src = ref["rotating_surface_gap_bounds_mm"]
                        require(
                            0 < src[0] <= src[1] <= src[0] + 0.20001
                            and max(alt[0], src[0]) <= min(alt[1], src[1]) + 1.0e-6,
                            (layer, row, side, key, src, alt),
                        )
                        results.append(
                            {
                                "setup": layer,
                                "axle": row,
                                "side": side,
                                "group": key,
                                "export_mm": src,
                                "separate_audit_mm": alt,
                                "shared_mm": [max(alt[0], src[0]), min(alt[1], src[1])],
                            }
                        )
    require(len(outputs) == 32 and len(layers) == 4, "requires --all-wheels")
    if expanded:
        require(len(expanded) == 32, "missing casing sensitivity cases")
    return {
        "vehicle_sha256": sha256(root / "vehicle.glb"),
        "layer_sha256": layers,
        "fit_verified": False,
        "scope": "Rigid, installed axes only. No suspension stroke, steering, load or dimensional tolerances.",
        "crown": "1 mm orthographic grid. Radius 353 through 400 exclusive, 35 to 145 degrees above +X.",
        "crown_samples": masks,
        "strip_pitch_mm": STEP,
        "strip_start_abs_y_mm": START,
        "checks": outputs,
        "maximum_in_service_checks": expanded,
    }


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    directory = parser.parse_args().root
    with tempfile.TemporaryDirectory() as tmp:
        report = inspect(directory, compile_audit(tmp))
    (directory / "reports" / "arch-check.json").write_text(
        json.dumps(report, indent=2) + "\n"
    )
    print(report["crown_samples"])
    print(
        len(report["checks"]),
        "wheel envelope checks",
        min(x["shared_mm"] for x in report["checks"]),
    )
    if report["maximum_in_service_checks"]:
        wide = report["maximum_in_service_checks"]
        print(len(wide), "scaled case checks", min(x["shared_mm"] for x in wide))
