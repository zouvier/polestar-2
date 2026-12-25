"""Read a filled copy of page 2 into the exact p2 compare-mounts CSV schema.

Coordinates are as entered. The numeric file contains no datums or context.
Keep the accompanying record private and register each frame before comparison.
"""

import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import re

import pymupdf as pdf

HEADER = ("id", "x_mm", "y_mm", "z_mm", "nx", "ny", "nz", "diameter_mm")
COLUMNS = HEADER + ("notes",)
META = ("vehicle", "part", "date_operator", "instrument", "datums", "checks")


def cell(row, key):
    return f"feature_{row}_{key}"


def names():
    return set(META) | {cell(row, k) for row in range(1, 7) for k in COLUMNS}


def fields(page):
    entries = list(page.widgets())
    result = {w.field_name: (w.field_value or "").strip() for w in entries}
    if set(result) != names() or len(entries) != len(result):
        raise ValueError("Use the original editable worksheet. A flattened PDF cannot supply typed fields.")
    return result


def numeric(value, row, key):
    s = value.replace("−", "-")
    if not re.fullmatch(r"[+-]?(?:\d+(?:\.\d*)?|\.\d+)(?:[eE][+-]?\d+)?", s, re.ASCII):
        raise ValueError(f"Row {row}, {key} requires a number with a decimal point where needed")
    n = float(s)
    if not math.isfinite(n):
        raise ValueError(f"Row {row}, {key} is outside the numeric range")
    return n


def parse(values):
    rows, seen = [], set()
    for i in range(1, 7):
        row = {k: values[cell(i, k)] for k in COLUMNS}
        if not any(row.values()):
            continue
        id = row["id"]
        if not re.fullmatch(r"[A-Za-z0-9._-]{1,100}", id):
            raise ValueError(
                f"Row {i} needs a feature ID using letters, numbers, underscores, periods or hyphens"
            )
        if id in seen:
            raise ValueError(f"Duplicate feature ID {id}")
        seen.add(id)
        for key in HEADER[1:]:
            row[key] = numeric(row[key], i, key)
        if not 1e-10 < math.hypot(row["nx"], row["ny"], row["nz"]) < 1e6:
            raise ValueError(f"Row {i} needs an outward axis with a nonzero length")
        if not 0 < row["diameter_mm"] < 1000:
            raise ValueError(f"Row {i} diameter outside 0 to 1000 mm")
        rows.append(row)
    if not rows:
        raise ValueError("The worksheet has no complete features")
    return rows


def export(path, dest):
    with pdf.open(path) as doc:
        if len(doc) not in (1, 2):
            raise ValueError("Choose one completed worksheet")
        values = fields(doc[-1])
    rows = parse(values)
    record = {
        "source_sha256": hashlib.sha256(path.read_bytes()).hexdigest(),
        "scope": "Entered values only. No frame conversion, validation against the vehicle or fit approval.",
        "fit_verified": False,
        "context": {k: values[k] for k in META},
        "features": rows,
    }
    dest.mkdir(parents=True, exist_ok=False)
    with (dest / "mounts.csv").open("x", newline="", encoding="ascii") as f:
        writer = csv.DictWriter(f, fieldnames=HEADER, extrasaction="ignore", lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
    (dest / "field-notes.json").write_text(
        json.dumps(record, ensure_ascii=False, indent=2, allow_nan=False) + "\n", encoding="utf8"
    )
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("filled_pdf", type=Path)
    parser.add_argument("--out", type=Path, required=True, help="New private output folder")
    args = parser.parse_args()
    rows = export(args.filled_pdf, args.out)
    print(len(rows), "features written to", args.out / "mounts.csv")
    print("Keep field-notes.json with the source PDF. Supply the measured frame to p2 for each survey.")
