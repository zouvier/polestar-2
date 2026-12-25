#!/usr/bin/env python3
"""Export independent faceted companions for the empty step_file rows only."""
import argparse
import csv
import hashlib
import math
from pathlib import Path, PurePosixPath
import re
import struct
import subprocess
import sys
import tempfile
import time

BOUNDS = [f"{a}_{b}_mm" for a in ("min", "max") for b in "xyz"]
REQUIRED = {"component_id", "stl", "step_file", "triangles", "shells", "volume_mm3", *BOUNDS}
COLUMNS = ["component_id", "status", "stl", "stl_sha256", "faceted_step", "step_sha256",
           "bytes", "triangles", "vertices", "edges", "catalogue_volume_mm3", "stl_volume_mm3",
           "step_volume_mm3", "max_vertex_delta_mm", "max_bound_delta_mm", *BOUNDS, "diagnostic"]


def digest(path):
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def catalogue(root, detailed=False):
    """Preflight identity, selection and paths before making an output directory."""
    path = (root / "parts/parts.csv").resolve(strict=True)
    if not path.is_relative_to(root):
        raise ValueError("catalogue outside model")
    raw = digest(path)
    seen, parts = set(), []
    with path.open(newline="", encoding="utf-8-sig") as f:
        rows = csv.DictReader(f, strict=True)
        headers = rows.fieldnames or []
        if not REQUIRED.issubset(headers) or len(headers) != len(set(headers)):
            raise ValueError("missing or repeated columns in parts.csv")
        for row in rows:
            if None in row or None in row.values():
                raise ValueError(f"malformed CSV row {rows.line_num}")
            key = row["component_id"]
            if not re.fullmatch(r"[A-Za-z0-9_-][A-Za-z0-9_.-]{0,127}", key) or key.lower() in seen:
                raise ValueError(f"invalid or duplicate component ID {key!r}")
            seen.add(key.lower())
            if row["step_file"]:
                if not row["step_file"].strip():
                    raise ValueError(f"{key}: ambiguous blank native STEP field")
                if not detailed or row.get("step_scope") == "component":
                    continue
                if row.get("step_scope") not in {"tyre section", "envelope"}:
                    raise ValueError(f"{key}: unknown STEP scope")
            rel = PurePosixPath(row["stl"])
            if (rel.parts[:2] != ("parts", "stl") or rel.name != key + ".stl"
                    or ".." in rel.parts or "\\" in row["stl"]):
                raise ValueError(f"{key}: unexpected STL path")
            src = root / rel
            if src.resolve(strict=True) != src or not src.is_file():
                raise ValueError(f"{key}: expected a regular installed STL")
            n = int(row["triangles"])
            if n < 4 or src.stat().st_size != 84 + 50*n or row["shells"] != "1":
                raise ValueError(f"{key}: expected one shell and matching STL length")
            if any(not math.isfinite(float(row[k])) for k in BOUNDS + ["volume_mm3"]):
                raise ValueError(f"{key}: nonfinite catalogue metric")
            parts.append((row, src))
    if digest(path) != raw:
        raise ValueError("catalogue changed during preflight")
    return raw, len(seen), parts


def call(argv):
    run = subprocess.run(argv, capture_output=True, text=True, errors="replace")
    if run.returncode:
        raise ValueError(f"{Path(argv[0]).name} exit {run.returncode}: {run.stderr} {run.stdout}")
    return run.stdout.strip().splitlines()


def convert(row, src, dst, writer, checker, result):
    key = row["component_id"]
    result["stl_sha256"] = digest(src)
    with tempfile.TemporaryDirectory(prefix=".stage-", dir=dst) as tmp:
        step = Path(tmp) / (key + ".step")
        info = call([writer, src, step, key])[-1].split()
        if len(info) != 7 or info[0] != key or info[3] != row["triangles"]:
            raise ValueError("writer output differs from requested component")
        result.update(vertices=info[1], stl_volume_mm3=info[5])
        if checker:
            report = call([checker, src, step])[-1].split()
            if (len(report) != 14 or report[0] != "RESULT" or report[1] != info[3]
                    or report[3] != info[1] or report[4] != info[5]):
                raise ValueError("unexpected readback metrics")
            result.update(edges=report[2], step_volume_mm3=report[5],
                          max_vertex_delta_mm=report[6], max_bound_delta_mm=report[7])
            for field, value in zip(BOUNDS, report[8:]):
                # Six-decimal catalogue values were rounded before float32 STL export.
                nominal = float(row[field])
                lo, hi = (struct.unpack("<f", struct.pack("<f", nominal+d))[0]
                          for d in (-0.00000051, 0.00000051))
                if not lo-1e-6 <= float(value) <= hi+1e-6:
                    raise ValueError(f"{field} readback {value} differs from catalogue {nominal}")
                result[field] = value
        if digest(src) != result["stl_sha256"]:
            raise ValueError("input changed during conversion")
        sha, size = digest(step), step.stat().st_size
        step.rename(dst / step.name)
        result.update(faceted_step=step.name, step_sha256=sha, bytes=size,
                      status="verified" if checker else "unverified")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("model", type=Path, help="model directory containing parts/parts.csv")
    p.add_argument("output", type=Path, help="new directory outside model")
    p.add_argument("--writer", type=Path, required=True)
    mode = p.add_mutually_exclusive_group(required=True)
    mode.add_argument("--checker", type=Path, help="OCCT p2_check_step executable")
    mode.add_argument("--write-only", action="store_true", help="skip independent import")
    args = p.parse_args()
    root, dest = args.model.resolve(strict=True), args.output.resolve()
    if dest.is_relative_to(root) or dest.exists() or args.output.is_symlink():
        p.error("output must be a new directory outside the model")
    writer = args.writer.resolve(strict=True)
    checker = args.checker.resolve(strict=True) if args.checker else None
    start = time.monotonic()
    sha, total, parts = catalogue(root)
    print(f"parts.csv {sha}\nrows={total} native_skipped={total-len(parts)} selected={len(parts)}",
          flush=True)
    dest.mkdir(parents=True)
    (dest / "catalogue.sha256").write_text(f"{sha}  parts/parts.csv\n",encoding="ascii")
    failed = triangles = 0
    with (dest / "manifest.csv").open("x", newline="", encoding="utf-8") as f:
        out = csv.DictWriter(f, fieldnames=COLUMNS, lineterminator="\n")
        out.writeheader()
        for i,(row,src) in enumerate(parts,1):
            key = row["component_id"]
            result = dict(component_id=key, stl=row["stl"], triangles=row["triangles"],
                          catalogue_volume_mm3=row["volume_mm3"])
            try:
                convert(row, src, dest, writer, checker, result)
            except (ValueError, OSError, IndexError) as error:
                failed += 1
                detail = " ".join(str(error).split())[:1200]
                result.update(status="failed", diagnostic=detail)
                print(f"FAIL {key}: {detail}", file=sys.stderr, flush=True)
            else:
                triangles += int(row["triangles"])
            out.writerow(result)
            f.flush()
            if i % 100 == 0 or i == len(parts):
                print(f"{i}/{len(parts)} failed={failed} exported_triangles={triangles} "
                      f"elapsed={time.monotonic()-start:.1f}s", flush=True)
    return 1 if failed else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, OSError, csv.Error) as error:
        sys.exit(f"batch: {error}")
