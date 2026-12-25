"""Exercise the C++ survey commands against synthetic data and the exported model."""

from pathlib import Path
import argparse
import json
import csv
import hashlib

import pymupdf as pdf
import worksheet
import subprocess
import tempfile

from OCP.BRepBndLib import BRepBndLib
from OCP.Bnd import Bnd_Box
from OCP.IFSelect import IFSelect_RetDone
from OCP.STEPControl import STEPControl_Reader


def read(path):
    return json.loads(path.read_text())


def save(path, record):
    path.write_text(json.dumps(record, indent=2, allow_nan=False) + "\n")


def run(cli, *args):
    return subprocess.run([cli, *args], check=True, capture_output=True, text=True).stdout


def check_patch(cli, dest, fixtures, scratch):
    run(
        cli,
        "patch",
        "--points",
        fixtures / "synthetic-surface.csv",
        "--frame",
        fixtures / "synthetic-datums.json",
        "--out",
        scratch,
    )
    meta = read(scratch / "survey-patch.json")
    file = scratch / meta["cad"]["file"]
    reader = STEPControl_Reader()
    if reader.ReadFile(str(file)) != IFSelect_RetDone or not reader.TransferRoots():
        raise ValueError("Could not reimport bilinear test surface")
    box = Bnd_Box()
    BRepBndLib.AddOptimal_s(reader.OneShape(), box, False, False)
    coords = box.Get()
    reference_z = [p["point_mm"][2] for p in meta["points"]]
    record = {
        "scope": "Synthetic grid in tests/fixtures. No car measurements.",
        "sample_count": meta["cad"]["sample_points_checked"],
        "max_error_at_knots_mm": meta["cad"]["sample_max_error_mm_after_reopen"],
        "sample_z_span_mm": max(reference_z) - min(reference_z),
        "occt_addoptimal_only_z_span_mm": coords[5] - coords[2],
        "cpp_reopened_z_span_mm": json.loads(run(cli, "inspect-step", "--file", file))["spans_mm"][2],
    }
    if (
        record["sample_count"] != 9
        or record["max_error_at_knots_mm"] > 1e-6
        or abs(record["sample_z_span_mm"] - 3) > 1e-6
        or abs(record["cpp_reopened_z_span_mm"] - 3) > 1e-6
        or meta["fit_verified"]
    ):
        raise ValueError(record)
    save(dest / "synthetic-patch-test.json", meta)
    (dest / file.name).write_bytes(file.read_bytes())
    save(dest / "knot-extrema.json", record)
    print(record)


def check_mounts(cli, dest, fixtures):
    out = dest / "synthetic-mount-comparison.json"
    run(
        cli,
        "compare-mounts",
        "--baseline",
        fixtures / "synthetic-circles.csv",
        "--baseline-frame",
        fixtures / "synthetic-hub-frame.json",
        "--candidate",
        fixtures / "synthetic-variant.csv",
        "--out",
        out,
    )
    result = read(out)
    if (
        result["matched_count"] != 2
        or result["candidate_only"] != ["extra"]
        or result["spacing_deltas_mm"]["max_absolute"] > 1e-8
        or result["centre_distances_mm"]["max_absolute"] < 349
        or result["diameter_deltas_mm"]["max_absolute"] != 0.5
        or result["fit_verified"]
    ):
        raise ValueError(result)


def check_gauges(cli, root, scratch):
    summary = {"scope": "Reimport each selected panel STL as a scan. Digital agreement only."}
    stls = {
        p["component_id"]: p["stl"]
        for p in read(root / "reports/parts.json")["components"]
        if p.get("individual_stl")
    }
    for folder in ["door-right", "hood-right"]:
        original = read(root / "gauges" / folder / "profile.json")
        name = original["selection"]["id"]
        if name != {"door-right": "panels-front-door-r", "hood-right": "panels-hood"}[folder]:
            raise ValueError("Wrong gauge panel")
        run(
            cli,
            "gauge",
            "--view",
            original["view"],
            "--station",
            str(original["station_mm"]),
            "--start",
            str(original["start_mm"]),
            "--end",
            str(original["end_mm"]),
            "--scan",
            root / stls[name],
            "--out",
            scratch / folder,
        )
        scan = read(scratch / folder / "profile.json")
        rows = list(zip(original["samples"], scan["samples"], strict=True))
        if (
            scan["fit_verified"]
            or len(rows) != 361 + original["edge"]["additional_knots"]
            or any(a["travel_mm"] != b["travel_mm"] for a, b in rows)
        ):
            raise ValueError("Scan changed a gauge station")
        errors = [abs(a["outermost_mm"] - b["outermost_mm"]) for a, b in rows]
        summary[folder] = {"part": name, "stations": len(rows), "max_depth_difference_mm": max(errors)}
        if max(errors) > 0.001:
            raise ValueError(summary)
    print(summary)
    save(root / "reports/tests/gauge-reimport.json", summary)


def check_worksheet(cli, root, scratch, fixtures):
    empty = root / "gauges/print-at-100-percent.pdf"
    stamp = hashlib.sha256(empty.read_bytes()).hexdigest()
    logs = {
        "scope": "Synthetic PDF forms through the C++ mount comparison. No vehicle measurements.",
        "sha256": stamp,
        "files": [],
        "rejections": [],
    }
    for key, fixture in (("A", "synthetic-circles.csv"), ("B", "synthetic-variant.csv")):
        with (fixtures / fixture).open() as f:
            rows = list(csv.DictReader(f))
        path = scratch / (key + ".pdf")
        with pdf.open(empty) as doc:
            page = doc[1]
            sample = worksheet.fields(page)
            if any(sample.values()):
                raise ValueError("Measurement form must be blank")
            for i, row in enumerate(rows, 1):
                for k, v in row.items():
                    sample[worksheet.cell(i, k)] = v
                sample[worksheet.cell(i, "notes")] = "test " + str(i)
            for field in worksheet.META:
                sample[field] = key + " " + field
            for widget in page.widgets():
                widget.field_value = sample[widget.field_name]
                widget.update()
            doc.save(path)
        output = scratch / key
        saved = worksheet.export(path, output)
        if len(saved) != len(rows) or saved[0]["notes"] != "test 1":
            raise ValueError("Lost worksheet row or annotation")
        with pdf.open(path) as doc:
            if worksheet.fields(doc[1]) != sample:
                raise ValueError("Altered PDF input")
        logs["files"].append(
            {"sheet": key, "rows": len(saved), "filled": sum(bool(v) for v in sample.values())}
        )
    result = scratch / "comparison.json"
    run(
        cli,
        "compare-mounts",
        "--baseline",
        scratch / "A/mounts.csv",
        "--baseline-frame",
        fixtures / "synthetic-hub-frame.json",
        "--candidate",
        scratch / "B/mounts.csv",
        "--out",
        result,
    )
    if read(result) != read(root / "reports/tests/synthetic-mount-comparison.json"):
        raise ValueError("PDF input changed C++ mount comparison")
    for name, change in (
        ("incomplete", {"feature_1_nz": ""}),
        ("duplicate", {"feature_2_id": sample["feature_1_id"]}),
        ("zero normal", {f"feature_1_n{k}": "0" for k in "xyz"}),
        ("invalid XYZ", {"feature_1_z_mm": "NaN"}),
        ("missing hole", {"feature_1_diameter_mm": "0"}),
        ("partial note", {"feature_6_notes": "unfinished"}),
        ("all empty", {k: "" for k in sample}),
    ):
        try:
            worksheet.parse(sample | change)
        except ValueError:
            logs["rejections"].append(name)
        else:
            raise ValueError("Accepted invalid measurement " + name)
    save(root / "reports/tests/worksheet.json", logs)
    print("Verified PDF to mounting CSV and C++ results. Rejected", len(logs["rejections"]), "invalid forms")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("cli", type=Path)
    parser.add_argument("folder", type=Path)
    args = parser.parse_args()
    fixtures = Path("tests/fixtures")
    dest = args.folder / "reports/tests"
    dest.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory() as tmp:
        check_patch(args.cli, dest, fixtures, Path(tmp))
        check_mounts(args.cli, dest, fixtures)
        check_gauges(args.cli, args.folder, Path(tmp))
        check_worksheet(args.cli, args.folder, Path(tmp), fixtures)


if __name__ == "__main__":
    main()
