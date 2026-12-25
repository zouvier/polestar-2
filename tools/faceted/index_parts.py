#!/usr/bin/env python3
"""Link each exact part ID in the selected car and alternate wheel sets to a single-solid STEP file."""

import argparse
import csv
import io
import json
from pathlib import Path
import zlib

from complete import digest, inventory, local, require, safe, verify


def build(root):
    files, layers, jobs = inventory(root)
    verify(root, root / "cad/faceted", files, layers, jobs)
    report = json.loads(local(root, "reports/parts.json").read_bytes())
    chosen = safe(report["wheel"])
    parts = {
        chosen: {row["component_id"]: row for row in report["components"]},
        **report.get("alternate_wheel_stl", {}),
    }
    product_base = root / "cad/products"
    manifest = local(root, "cad/products/index.json")
    native = json.loads(manifest.read_bytes())
    require(
        native["units"] == "mm"
        and native["fit_verified"] is False
        and native["selection"] == "all"
        and native["layers"].keys() <= layers.keys(),
        "Expected the complete native product export",
    )
    files.update({f: digest(local(root, f)) for f in ("cad/products/index.json", "cad/faceted/index.json")})
    remaining = {(layer, key) for layer, rows in native["layers"].items() for key in rows}
    seen = set()
    csv_buffer = io.StringIO(newline="")
    writer = csv.writer(csv_buffer, lineterminator="\n")
    writer.writerow(
        [
            "layer",
            "component_id",
            "product",
            "representation",
            "step",
            "step_sha256",
            "stl",
            "stl_sha256",
            "reused_from",
            "units",
            "physical_fit_verified",
        ]
    )
    indexed, hashes = {}, {}

    def hash_file(file):
        if file not in hashes:
            hashes[file] = digest(local(root, file))
        return hashes[file]

    for layer, components in layers.items():
        require(components.keys() == parts[layer].keys(), f"Incomplete component list for {layer}")
        indexed[layer] = {}
        for key, ref in components.items():
            product = ref["product"]
            source = parts[layer][key]["stl"]
            shared = layer != chosen and ref == layers[chosen].get(key)
            reuse = chosen if shared else ""
            if shared:
                require(
                    hash_file(source) == hash_file(parts[chosen][key]["stl"]), f"Changed shared STL {key}"
                )
            if ref["scope"] == "component":
                kind = "native"
                owner = reuse or layer
                row = native["layers"][owner][key]
                name = f"{owner}/{key}.step"
                path = local(product_base, name)
                file = "cad/products/" + name
                require(
                    row["path"] == name
                    and row["product"] == product
                    and row["source"]
                    == ("cad/vehicle.step" if owner == chosen else f"cad/{owner}-wheels.step")
                    and row["bytes"] == path.stat().st_size
                    and row["faces"] > 0
                    and row["shells"] > 0
                    and zlib.crc32(path.read_bytes()) == row["crc32"]
                    and row["volume_mm3"] > 0
                    and 0 <= row["max_bound_delta_mm"] <= 1e-3
                    and 0 <= row["max_vertex_delta_mm"] <= 1e-4
                    and 0 <= row["centroid_delta_mm"] <= 1e-4
                    and 0 <= row["volume_delta_mm3"] <= max(1e-5, row["volume_mm3"] * 1e-8),
                    f"Native readback mismatch for {layer}/{key}",
                )
                if not shared:
                    remaining.remove((layer, key))
                    seen.add(name)
            else:
                kind = "faceted"
                file = ref["file"]
                require(
                    ref["scope"] == "faceted"
                    and product == key
                    and file.removeprefix("cad/faceted/") in jobs,
                    f"Bad faceted reference {file}",
                )
            indexed[layer][key] = dict(
                file=file, product=product, representation=kind, sha256=hash_file(file), reused_from=reuse
            )
            writer.writerow(
                [
                    layer,
                    key,
                    product,
                    kind,
                    file,
                    hash_file(file),
                    source,
                    hash_file(source),
                    reuse,
                    "mm",
                    "false",
                ]
            )
    require(
        not remaining
        and seen == {p.relative_to(product_base).as_posix() for p in product_base.rglob("*.step")},
        "Extra or unreferenced native products",
    )
    count = sum(map(len, indexed.values()))
    num_files = len(seen) + len(jobs)
    require(
        num_files == len({row["file"] for entries in indexed.values() for row in entries.values()}),
        "Inconsistent file count",
    )
    print(
        f"{count} rows, {num_files} separate files, {len(seen)} native and {len(jobs)} faceted. "
        f"{count - num_files} references reuse identical geometry."
    )
    doc = dict(
        units="mm",
        wheel=chosen,
        fit_verified=False,
        inputs_sha256=files,
        unique_files=num_files,
        native_files=len(seen),
        faceted_files=len(jobs),
        layers=indexed,
    )
    return {
        "parts/step-index.csv": csv_buffer.getvalue().encode(),
        "parts/step-index.json": (json.dumps(doc, indent=2, allow_nan=False) + "\n").encode(),
    }


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("model", type=Path)
    cli.add_argument("--verify", action="store_true")
    args = cli.parse_args()
    root = args.model.resolve(strict=True)
    outputs = build(root)
    if args.verify:
        for path, data in outputs.items():
            require(local(root, path).read_bytes() == data, f"Changed index {path}")
    else:
        require(all(not (root / path).exists() for path in outputs), "Index already exists. Use --verify")
        for path, data in outputs.items():
            with (root / path).open("xb") as target:
                target.write(data)


if __name__ == "__main__":
    main()
