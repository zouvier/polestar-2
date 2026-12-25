#!/usr/bin/env python3
"""Pre-impact side profiles on an installed P2 mesh. Shape checks only."""
import argparse
import csv
from hashlib import sha256
import json
from itertools import product
import math
from pathlib import Path
import statistics

from section import Sections, engine
from profile_plot import plot
from context import context

HERE = Path(__file__).resolve().parent
FILES = ["tests.json", "lateral.csv", "seam-photo.csv", "p2_transverse.py",
         "section.py", "profile_plot.py", "context.py", "14214.json"]
DX = (-40, -20, 0, 20, 40)
DZ = (-25, -12.5, 0, 12.5, 25)
N = len(DX) * len(DZ)
BASE = DX.index(0) * len(DZ) + DZ.index(0)
GUARD = 12
# Fixed per test, so filtering or moving the pose cannot silently change the anchor.
ANCHOR = {"15802": 0, "14215": 150, "14216": 900}


def digest(path):
    result = sha256()
    with Path(path).open("rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            result.update(chunk)
    return result.hexdigest()


def table(name):
    with (HERE / name).open(encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


def num(value):
    return round(value, 3) if isinstance(value, float) else value


def write(out, name, rows):
    with (out / name).open("w", encoding="utf-8", newline="") as f:
        writer = csv.DictWriter(f, fieldnames=rows[0].keys(), lineterminator="\n")
        writer.writeheader()
        writer.writerows({k: num(v) for k, v in row.items()} for row in rows)


def data():
    specs = json.loads((HERE / "tests.json").read_text(encoding="utf-8"))
    if set(specs) != set(ANCHOR):
        raise ValueError("Unexpected test set")
    raw = {t: {} for t in specs}
    for row in table("lateral.csv"):
        t = row["test"]
        s = int(row["station_mm"])
        if s % 150 or s in raw[t]:
            raise ValueError(f"{t} duplicate or off-grid station {s}")
        raw[t][s] = {i: int(row[f"L{i}_mm"]) if row[f"L{i}_mm"] else None for i in range(1, 6)}
    for t, stations in raw.items():
        if any(stations[ANCHOR[t]][i] is None for i in (2, 3, 4)):
            raise ValueError(f"{t} missing reference")
    return specs, raw


def classify(model, hit, seams, x):
    key = hit["owner"]
    if not key:
        return "miss"
    if key not in model.doors:
        return "occluded" if hit["panel"] in model.doors else "other"
    if key not in seams or min(x - seams[key][0], seams[key][1] - x) < GUARD:
        return "edge"
    return "door"


def station_grid(model, z, xs):
    """Common registration scenarios for each station. Never interpolate across a miss."""
    rows = {s: [None] * N for s in xs}
    profiles = {}
    shifted = [x + dx for x in xs.values() for dx in DX]
    for j, dz in enumerate(DZ):
        hits, seams = model.row(shifted, z + dz)
        profiles[dz] = seams
        for k, s in enumerate(xs):
            for i in range(len(DX)):
                idx = k * len(DX) + i
                hit = hits[idx]
                hit["kind"] = classify(model, hit, seams, shifted[idx])
                rows[s][i * len(DZ) + j] = hit
    return rows, profiles


def seam_at(profile, model, seam):
    a = profile.get(model.front)
    b = profile.get(model.rear)
    if seam == "front":
        return a[0] if a else None
    if seam == "rear":
        return b[1] if b else None
    return (a[1] + b[0]) / 2 if a and b else None


def photo_rows(model, t, base_x, lvl, profiles):
    for r in table("seam-photo.csv"):
        if t != r["test"]:
            continue
        i, key = int(r["level"]), r["seam"]
        a, b, gap, u, v = (int(r[k]) for k in ("tick1_x_px", "tick2_x_px", "gap_x_px",
                                               "tick1_mm", "tick2_mm"))
        if not a < gap < b or v - u != 150:
            raise ValueError("Check photo bracketing")
        x = base_x + u + (gap - a) * (v - u) / (b - a)
        estimates = [seam_at(profiles[i][dz], model, key) for dz in DZ]
        centre = estimates[DZ.index(0)]
        valid = [m for m in estimates if m is not None]
        yield dict(test=t, level=i, seam=key, model_z_mm=lvl[i], photo_x_approx_mm=x,
                   model_x_mm=centre, model_minus_photo_mm=centre - x if centre is not None else None,
                   model_low_x_mm=min(valid, default=None), model_high_x_mm=max(valid, default=None),
                   heights=len(valid), mm_per_px=(v - u) / (b - a))


def compare(t, metric, level, s, xs, levels, observed, tracks, weights, *, anchor=None,
            span=None, same_door=False):
    """Weights sum to zero. No estimate of the lab's absolute lateral datum."""
    valid = all(v is not None for v in observed)
    measured = sum(w * v for w, v in zip(weights, observed)) if valid else None
    keys = [tr[BASE]["owner"] for tr in tracks]
    kinds = [tr[BASE]["kind"] for tr in tracks]
    if not valid:
        status = "blank"
    elif "miss" in kinds:
        status = "miss"
    elif any(kind in ("occluded", "other") for kind in kinds):
        status = "other-hit"
    elif "edge" in kinds:
        status = "edge"
    elif same_door and len(set(keys)) != 1:
        status = "different-doors"
    else:
        status = "ok"
    nominal = None
    errors = []
    if status == "ok":
        for i in range(N):
            if any(tr[i]["kind"] != "door" or tr[i]["owner"] != key
                   for tr, key in zip(tracks, keys)):
                continue
            value = sum(w * tr[i]["outer"] for w, tr in zip(weights, tracks))
            if i == BASE:
                nominal = value
            errors.append(value - measured)
        status = "all" if len(errors) == N else "sensitive"
    # Separate, deliberately more permissive test. Endpoints may change height independently
    # by 25 mm but must remain on their original sheet. Longitudinal offset stays common.
    free, drift = [], []
    if nominal is not None:
        for i in range(len(DX)):
            choices = [[(dz, h["outer"]) for dz, h in zip(DZ, tr[i*len(DZ):(i+1)*len(DZ)])
                        if h["kind"] == "door" and h["owner"] == key]
                       for tr, key in zip(tracks, keys)]
            for trial in product(*choices):
                shifts, readings = zip(*trial)
                error = sum(w * v for w, v in zip(weights, readings)) - measured
                free.append(error)
                if max(shifts) - min(shifts) <= 12.5:
                    drift.append(error)
    return dict(test=t, metric=metric, level=level, station_mm=s, x_mm=xs[s], z_mm=levels[level],
                reference_x_mm=xs[anchor] if anchor is not None else None,
                reference_z_mm=levels[3] if metric == "across" else None,
                half_span_mm=span, lab_change_mm=measured, model_change_mm=nominal,
                residual_mm=nominal - measured if nominal is not None else None,
                status=status, valid_poses=len(errors), min_mm=min(errors, default=None),
                max_mm=max(errors, default=None), independent_z_min_mm=min(free, default=None),
                independent_z_max_mm=max(free, default=None), independent_z_count=len(free) or None,
                drift_min_mm=min(drift, default=None), drift_max_mm=max(drift, default=None),
                drift_count=len(drift) or None)


def comparisons(t, stations, xs, levels, hits):
    for s, values in stations.items():
        for i in (1, 2, 4):
            yield compare(t, "across", i, s, xs, levels, [values[i], values[3]],
                          [hits[i][s], hits[3][s]], (1, -1), same_door=True)
        for i in (1, 2, 3, 4):
            a = ANCHOR[t]
            if s != a:
                yield compare(t, "along", i, s, xs, levels, [values[i], stations[a][i]],
                              [hits[i][s], hits[i][a]], (1, -1), anchor=a)
            for half in (150, 300):
                ss = (s, s - half, s + half)
                if all(u in stations for u in ss):
                    yield compare(t, "bow", i, s, xs, levels, [stations[u][i] for u in ss],
                                  [hits[i][u] for u in ss], (1, -0.5, -0.5), span=half,
                                  same_door=True)


def shoulder(model, samples, levels, grids, xs, t):
    """Equivalent-height diagnostic only. No assumption that the lab measured different Z."""
    key = ANCHOR[t]
    h = grids[3][key][BASE]
    rows = []
    # Heights relative to the reported L4, 5 mm samples. No interpolation through trim.
    for offset in range(-65, 101, 5):
        z = levels[4] + offset
        hits, seams = model.row(list(xs.values()), z)
        rows.append((z, {s: one for (s, x), one in zip(xs.items(), hits)
                         if classify(model, one, seams, x) == "door"}))
    for s, values in samples.items():
        if values[4] is None:
            continue
        target = None
        crossings = []
        if h["kind"] == "door":
            target = h["outer"] + values[4] - samples[key][3]
            for (a, u), (b, v) in zip(rows, rows[1:]):
                if s not in u or s not in v or u[s]["owner"] != v[s]["owner"]:
                    continue
                ya, yb = u[s]["outer"], v[s]["outer"]
                if ya > target >= yb:  # Inboard with height.
                    crossings.append(a + (b - a) * (target - ya) / (yb - ya))
        match = crossings[0] if len(crossings) == 1 else None
        yield dict(test=t, station_mm=s, x_mm=xs[s], z_mm=levels[4],
                   L3_reference_x_mm=xs[key], target_out_mm=target, descending_crossings=len(crossings),
                   equivalent_z_mm=match, equivalent_shift_mm=match - levels[4] if match is not None else None)


def support_rows(model, t, raw, xs, levels, grids):
    """Supplementary trim and rail secants. No bridging of differing first-hit identifiers."""
    suffix = "-l" if model.sign < 0 else "-r"
    owners = {model.quarter, "cladding-front-door-cladding" + suffix,
              "cladding-rear-door-cladding" + suffix}
    for level in (1, 4, 5):
        for s in raw:
            for span in (300, 600):
                tail = s + span
                if tail not in raw:
                    continue
                ss = list(range(s, tail + 1, 150))
                tracks = [grids[level][u] for u in ss]
                owner = tracks[0][BASE]["owner"]
                values = [raw[u][level] for u in ss]
                lab = None if None in values else values[-1] - values[0]
                errors, nominal = [], None
                if lab is not None and owner in owners:
                    for j in range(N):
                        if all(row[j]["owner"] == owner for row in tracks):
                            delta = tracks[-1][j]["outer"] - tracks[0][j]["outer"]
                            if j == BASE:
                                nominal = delta
                            errors.append(delta - lab)
                yield dict(test=t, level=level, first_station_mm=s, x1_mm=xs[s], x2_mm=xs[tail],
                           z_mm=levels[level], nominal_component=owner if nominal is not None else "",
                           lab_change_mm=lab, model_change_mm=nominal,
                           residual_mm=nominal - lab if nominal is not None else None,
                           valid_poses=len(errors), min_mm=min(errors, default=None),
                           max_mm=max(errors, default=None))


def run(model, front_x, shift_x, shift_z, specs, raw):
    surfaces, checks, seams, heights, support = [], [], [], [], []
    for t, spec in specs.items():
        stations = raw[t]
        base_x = front_x + spec["axle_to_line_mm"] + shift_x
        xs = {s: base_x + s for s in stations}
        levels = {i: z + shift_z for i, z in enumerate(spec["levels_mm"], 1)}
        grids, profiles = {}, {}
        for i, z in levels.items():
            grids[i], profiles[i] = station_grid(model, z, xs)
            for s, track in grids[i].items():
                h = track[BASE]
                count = sum(r["owner"] == h["owner"] and r["kind"] == "door" for r in track)
                surfaces.append(dict(test=t, pdf_page=spec["profile_page"], level=i, station_mm=s,
                                     x_mm=xs[s], z_mm=z, lab_mm=stations[s][i], hit=h["kind"],
                                     first=h["owner"], first_out_mm=h["outer"], panel=h["panel"],
                                     panel_out_mm=h["skin"], same_door_poses=count))
        seams.extend(photo_rows(model, t, base_x, levels, profiles))
        checks.extend(comparisons(t, stations, xs, levels, grids))
        heights.extend(shoulder(model, stations, levels, grids, xs, t))
        support.extend(support_rows(model, t, stations, xs, levels, grids))
    return {"surface.csv": surfaces, "shape.csv": checks, "seams.csv": seams,
            "shoulder.csv": heights, "support.csv": support}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--glb", type=Path, required=True, help="Installed C++ exporter GLB in vehicle pose")
    p.add_argument("--tools", type=Path, help="Directory containing p2_geometry.py")
    p.add_argument("--out", type=Path, required=True, help="New or empty result directory")
    p.add_argument("--side", default="left", choices=["left", "right"],
                   help="Right mirrors the left-side evidence, for diagnostic use only")
    p.add_argument("--front-axle-mm", type=float, help="Model X, required when front tyres are absent")
    p.add_argument("--dx", default=0., type=float, help="Extra X registration shift in mm (+ aft)")
    p.add_argument("--dz", default=0., type=float, help="Extra Z registration shift in mm (+ up)")
    args = p.parse_args()
    try:
        if args.out.exists() and (not args.out.is_dir() or any(args.out.iterdir())):
            raise ValueError("Choose a new or empty --out directory")
        if not all(math.isfinite(x) for x in (args.front_axle_mm or 0., args.dx, args.dz)):
            raise ValueError("Non-finite coordinate")
        geom = engine(args.tools)
        specs, raw = data()
        model = Sections(args.glb, args.side, geom)
        front = args.front_axle_mm
        if front is None:
            if not model.axle or max(model.axle) - min(model.axle) > 1:
                raise ValueError("Missing or inconsistent tyre centres. Specify --front-axle-mm")
            front = round(statistics.median(model.axle), 3)
        results = run(model, front, args.dx, args.dz, specs, raw)
        if not any(r["residual_mm"] is not None for r in results["shape.csv"]):
            raise ValueError("No usable door pairs. Check coordinates and component set")
        scope = ("Left reference" if args.side == "left" else "Right model / left reference")
        if model.partial:
            scope += " / partial assembly"
        manifest = {
            "description": "Conditional profile differences. No global Y datum or verified fit.",
            "scope": scope, "fit_verified": False, "glb_sha256": digest(args.glb),
            "components": len(model.records), "model_side": args.side, "partial_hint": model.partial,
            "front_axle_mm": front, "front_tyres_x_mm": model.axle, "offset_x_mm": args.dx,
            "offset_z_mm": args.dz, "scenario_dx_mm": DX, "scenario_dz_mm": DZ,
            "edge_guard_mm": GUARD, "anchor_stations_mm": ANCHOR, "test_config": specs,
            "sha256": {f: digest(HERE / f) for f in FILES} | {"p2_geometry.py": digest(geom.__file__)},
            "nominal_lab_readings": sum(r["lab_mm"] is not None for r in results["surface.csv"]),
            "all_poses_pairs": sum(r["status"] == "all" for r in results["shape.csv"]),
        }
        manifest["frontal_context"] = context(model, front)
        figure = plot(results, manifest)
        args.out.mkdir(exist_ok=True, parents=True)
        for name, rows in results.items():
            write(args.out, name, rows)
        (args.out / "profile.svg").write_text(figure, encoding="utf-8")
        (args.out / "run.json").write_text(json.dumps(manifest, indent=2, allow_nan=False)
                                            + "\n", encoding="utf-8")
        print(f"{scope}, {len(model.records)} parts. {manifest['nominal_lab_readings']} reported values.")
        print(f"Shape diagnostic only. No verified registration or fit. Results in {args.out}")
    except (OSError, ValueError, KeyError) as exc:
        p.error(str(exc))


if __name__ == "__main__":
    main()
