#!/usr/bin/env python3
"""Complete the installed and alternate part index with checked, faceted STEP solids.

Keep all existing native files and their original product names. Where a
native file models only an envelope or a tyre section, retain it and supply
a separate full-detail solid. Reuse a stock solid only for an identical STL.
"""
import argparse
import csv
import json
import math
from pathlib import Path
import re
import struct
import time
import zlib

from batch import BOUNDS, COLUMNS, catalogue, convert, digest


def require(value, reason):
    if not value:
        raise ValueError(reason)


def safe(value):
    require(isinstance(value, str) and re.fullmatch("[A-Za-z0-9_-][A-Za-z0-9_.-]{0,127}", value),
            f"Invalid part or layer name {value!r}")
    return value


def local(root, relative):
    path = root / relative
    require(path.is_relative_to(root) and path.resolve(strict=True) == path and path.is_file(),
            f"Expected a regular file inside the model at {relative}")
    return path


def alternate_row(key, path, rel):
    """Measure the alternate STL, which has no stock catalogue row."""
    data = path.read_bytes()
    n = struct.unpack_from("<I", data, 80)[0]
    require(n >= 4 and len(data) == 84+50*n, f"Inconsistent STL size for {rel}")
    lo, hi = [math.inf]*3, [-math.inf]*3
    for tri in struct.iter_unpack("<12x9f2x", memoryview(data)[84:]):
        for axis in range(3):
            coords = tri[axis::3]
            lo[axis] = min(lo[axis], *coords)
            hi[axis] = max(hi[axis], *coords)
    return dict(component_id=key, triangles=str(n), stl=rel,
                **dict(zip(BOUNDS, lo+hi, strict=True)))


def inventory(root):
    sha, total, want = catalogue(root, detailed=True)
    parts = local(root, "reports/parts.json")
    native = local(root, "reports/step.json")
    files = {"parts/parts.csv": sha, "reports/parts.json": digest(parts),
             "reports/step.json": digest(native)}
    report = json.loads(parts.read_bytes())
    products = {"cad/"+entry["file"]: set(entry["products"]) for entry in json.loads(native.read_bytes())}
    primary = safe(report["wheel"])
    stock = report["components"]
    require(total == len(stock) == len({row["component_id"] for row in stock}), "Stock counts differ")
    stock_paths = {}
    jobs = {}
    index = {primary: {}}
    requested = {row["component_id"]: (row, path) for row, path in want}

    def stl(row):
        path = local(root, row["stl"])
        require(zlib.crc32(path.read_bytes()) == row["stl_crc32"], f"STL changed {path}")
        return path

    def entry(layer, key, src, ref, row):
        if ref:
            path = ref["file"]
            require(ref["product"] in products[path], f"Unlisted product for {key}")
            local(root, path)
            if ref["scope"] == "component":
                require(not row, f"Duplicate native and faceted assignment for {key}")
                return dict(ref)
            require(ref["scope"] in {"envelope", "tyre section"}, f"Unknown representation for {key}")
        require(row and row["component_id"] == key, f"Missing detailed STL for {key}")
        folder = "" if layer == primary else layer+"/"
        name = folder+key+".step"
        require(name not in jobs, f"Duplicate file assignment {name}")
        jobs[name] = (layer, row, src)
        return {"file": "cad/faceted/"+name, "product": key, "scope": "faceted"}

    for part in stock:
        k = safe(part["component_id"])
        path = stl(part)
        stock_paths[k] = path
        row, expected = requested.pop(k, (None, path))
        require(path == expected, f"Catalogue and STL paths differ for {k}")
        index[primary][k] = entry(primary, k, path, part.get("native_step"), row)
    require(not requested, "Unmatched parts in CSV")
    for layer, parts_by_id in report.get("alternate_wheel_stl", {}).items():
        safe(layer)
        require(layer not in index and parts_by_id, f"Invalid wheel layer {layer}")
        index[layer] = {}
        refs = report["alternate_wheel_step"][layer]
        require(set(refs) <= parts_by_id.keys(), "Extra alternate wheel product")
        for k, part in sorted(parts_by_id.items()):
            safe(k)
            require(part["stl"] == f"parts/wheels/{layer}/{k}.stl", "Wrong alternate STL path")
            path = stl(part)
            ref = refs.get(k)
            if k in stock_paths and digest(path) == digest(stock_paths[k]) and (
                    not ref or ref["scope"] != "component"):
                index[layer][k] = index[primary][k]
            else:
                row = None
                if not ref or ref["scope"] != "component":
                    row = alternate_row(k, path, part["stl"])
                index[layer][k] = entry(layer, k, path, ref, row)
    return files, index, jobs


def verify(root, base, files, layers, jobs):
    doc = json.loads(local(base, "index.json").read_bytes())
    require(doc["layers"] == layers and doc["inputs_sha256"] == files
            and doc["fit_verified"] is False and doc["units"] == "mm", "Changed component index")
    manifest = local(base, "manifest.csv")
    require(digest(manifest) == doc["manifest_sha256"], "Manifest digest changed")
    pending, count = set(jobs), 0
    with manifest.open(newline="", encoding="utf-8") as handle:
        for row in csv.DictReader(handle, strict=True):
            rel = row["faceted_step"]
            require(rel in pending, f"Unexpected faceted product {rel}")
            pending.remove(rel)
            layer, source, path = jobs[rel]
            step = local(base, rel)
            require(row["status"] == "verified" and layer == row["layer"]
                    and row["component_id"] == source["component_id"]
                    and row["stl"] == source["stl"] and row["triangles"] == source["triangles"]
                    and int(row["bytes"]) == step.stat().st_size
                    and digest(step) == row["step_sha256"] and digest(path) == row["stl_sha256"]
                    and float(row["max_vertex_delta_mm"]) == 0.
                    and 0 <= float(row["max_bound_delta_mm"]) <= 1e-6, f"Mismatch for {rel}")
            count += int(row["triangles"])
    require(not pending and {p.relative_to(base).as_posix() for p in base.rglob("*.step")} == set(jobs),
            "Missing or extra faceted files")
    print(f"{len(jobs)} faceted solids, {count} unchanged triangles, "
          f"{sum(map(len,layers.values()))} total STEP references")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("model", type=Path)
    cli.add_argument("--verify", action="store_true", help="check the existing package without writing")
    cli.add_argument("--writer", type=Path)
    cli.add_argument("--checker", type=Path)
    args = cli.parse_args()
    root = args.model.resolve(strict=True)
    base = root/"cad/faceted"
    require(base.resolve() == base, "No symbolic links allowed in faceted destination")
    files, layers, jobs = inventory(root)
    if not args.verify:
        if not args.writer or not args.checker:
            cli.error("Supply --writer and --checker, or use --verify")
        writer, reader = (t.resolve(strict=True) for t in (args.writer, args.checker))
        require(jobs, "No missing or reduced products")
        base.mkdir()
        start = time.monotonic()
        manifest = base/"manifest.csv"
        with manifest.open("x", newline="", encoding="utf-8") as handle:
            out = csv.DictWriter(handle, fieldnames=["layer", *COLUMNS], lineterminator="\n")
            out.writeheader()
            for i, (rel, (layer, row, path)) in enumerate(jobs.items(), 1):
                result = dict(layer=layer, component_id=row["component_id"], stl=row["stl"],
                              triangles=row["triangles"], catalogue_volume_mm3=row.get("volume_mm3", ""))
                folder = (base/rel).parent
                folder.mkdir(exist_ok=True)
                try:
                    convert(row, path, folder, writer, reader, result)
                except (OSError, ValueError, IndexError) as exc:
                    raise ValueError(f"Unable to round-trip {rel} after {i-1} successes") from exc
                require(result["faceted_step"] == Path(rel).name, f"Wrong writer output {rel}")
                result["faceted_step"] = rel
                out.writerow(result)
                handle.flush()
                if i % 100 == 0 or i == len(jobs) or int(row["triangles"]) > 50000:
                    print(f"{i}/{len(jobs)} {rel} {time.monotonic()-start:.1f}s", flush=True)
        require(files == {s: digest(root/s) for s in files}, "Input changed while converting")
        doc = dict(units="mm", fit_verified=False, inputs_sha256=files,
                   manifest_sha256=digest(manifest), layers=layers,
                   scope="Installed stock car plus replacement wheel layers. Faceted solids preserve the STL triangles.")
        (base/"index.json").write_text(json.dumps(doc, indent=2, allow_nan=False)+"\n",encoding="utf-8")
    verify(root, base, files, layers, jobs)


if __name__ == "__main__":
    main()
