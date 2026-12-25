#!/usr/bin/env python3
"""Assemble the installed P2 STEP products without moving or fusing bodies.

Builds every viewer assembly, checks a completed set or issues a custom selection.
Uses only the Python standard library and the C++ p2_collect / p2_kit_check tools.
"""

import argparse
import collections
import csv
import hashlib
import io
import json
import math
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile


def require(value, message):
    if not value:
        raise ValueError(message)


def key(value):
    require(
        isinstance(value, str) and re.fullmatch(r"[a-z0-9][a-z0-9_-]{0,159}", value), f"Invalid key {value!r}"
    )
    return value


def regular(root, rel):
    file = root / rel
    require(
        file.is_relative_to(root) and file.resolve(strict=True) == file and file.is_file(),
        f"Invalid file {rel}",
    )
    return file


def digest(file):
    sha = hashlib.sha256()
    with file.open("rb") as stream:
        while block := stream.read(2**20):
            sha.update(block)
    return sha.hexdigest()


def encoded(obj):
    return (json.dumps(obj, allow_nan=False, sort_keys=True, separators=(",", ":")) + "\n").encode()


def wheel_members(file):
    """Use the alternate GLB's actual assembly IDs. Its parts need not exist in the production set."""
    with file.open("rb") as stream:
        magic, version, size, n, kind = struct.unpack("<4sIII4s", stream.read(20))
        require(
            magic == b"glTF" and kind == b"JSON" and version == 2 and 20 + n < size == file.stat().st_size,
            f"Invalid wheel layer {file}",
        )
        nodes = json.loads(stream.read(n))["nodes"]
    return [node["extras"] for node in nodes if "mesh" in node]


class Catalogue:
    def __init__(self, root):
        self.root = root
        self.inputs = {}
        self.hashes = {}

        def source(rel):
            path = regular(root, rel)
            self.inputs[rel] = digest(path)
            return path

        singles = json.loads(source("parts/step-index.json").read_bytes())
        require(singles["units"] == "mm" and singles["fit_verified"] is False, "Expected P2 part index in mm")
        self.stock = key(singles["wheel"])
        self.wheels = singles["layers"]
        require(self.stock in self.wheels, "Missing primary layer")
        for name, sha in singles["inputs_sha256"].items():
            require(digest(regular(root, name)) == sha, f"Changed part index input {name}")
        report = json.loads(source("reports/parts.json").read_bytes())
        require(
            report["fit_verified"] is False and report["wheel"] == self.stock,
            "Unexpected installed catalogue",
        )
        with source("parts/step-index.csv").open(newline="", encoding="utf-8") as stream:
            table = list(csv.DictReader(stream))
        self.individual = {(row["layer"], row["component_id"]): row for row in table}
        require(
            len(table) == len(self.individual) == sum(map(len, self.wheels.values())),
            "STEP catalogue counts differ",
        )
        self.groups = {}
        for wheel, parts in self.wheels.items():
            key(wheel)
            rows = (
                report["components"] if wheel == self.stock else wheel_members(source(f"layers/{wheel}.glb"))
            )
            lookup = {key(row["component_id"]): key(row["assembly_id"]) for row in rows}
            require(len(rows) == len(lookup) and lookup.keys() == parts.keys(), f"Parts changed in {wheel}")
            groups = collections.defaultdict(list)
            for ident, group in sorted(lookup.items()):
                ref = self.individual[wheel, ident]
                rec = parts[ident]
                require(
                    ref["product"] == rec["product"]
                    and ref["step"] == rec["file"]
                    and ref["step_sha256"] == rec["sha256"]
                    and ref["representation"] == rec["representation"] in ("native", "faceted")
                    and ref["units"] == "mm"
                    and ref["physical_fit_verified"] == "false"
                    and ref["reused_from"] == rec["reused_from"],
                    f"Inconsistent STEP product {wheel}/{ident}",
                )
                require(
                    ref["step"].startswith(("cad/products/", "cad/faceted/"))
                    and ref["step"].endswith("/" + ident + ".step")
                    and ref["stl"].startswith("parts/")
                    and ref["stl"].endswith("/" + ident + ".stl"),
                    f"Unexpected file for {ident}",
                )
                if rec["reused_from"]:
                    require(
                        wheel != self.stock
                        and rec["reused_from"] == self.stock
                        and self.wheels[self.stock][ident] == {**rec, "reused_from": ""},
                        f"Bad reused STEP product {ident}",
                    )
                groups[group].append(ident)
            self.groups[wheel] = dict(sorted(groups.items()))
        self.static = set(self.groups[self.stock])
        for wheel in self.wheels:
            if wheel != self.stock:
                self.static -= self.groups[wheel].keys()

    def plan(self, name, selections):
        parts = []
        for wheel, ident in selections:
            ref = self.individual[wheel, ident]
            item = dict(id=ident, product=ref["product"], representation=ref["representation"])
            for kind in ("step", "stl"):
                rel = ref[kind]
                if rel not in self.hashes:
                    self.hashes[rel] = digest(regular(self.root, rel))
                require(self.hashes[rel] == ref[kind + "_sha256"], f"Changed {kind.upper()} {rel}")
                item[kind] = str(self.root / rel)
            parts.append(item)
        require(
            parts
            and len({p["product"] for p in parts}) == len(parts)
            and len({p["id"] for p in parts}) == len(parts),
            "Empty or duplicate selection",
        )
        return dict(name=key(name), units="mm", fit_verified=False, parts=parts)

    def available(self, wheel):
        require(wheel in self.groups, "Unknown wheel. Choose " + ", ".join(self.groups))
        if wheel == self.stock:
            return {group: (wheel, ids) for group, ids in self.groups[wheel].items()}
        return {
            **{group: (self.stock, self.groups[self.stock][group]) for group in self.static},
            **{group: (wheel, ids) for group, ids in self.groups[wheel].items()},
        }

    def select(self, wheel, groups, parts):
        tables = self.available(wheel)
        mapping = {ident: layer for layer, members in tables.values() for ident in members}
        chosen = set()
        for group in groups:
            require(group in tables, f"Unknown assembly {group}. Use --list to see assembly IDs.")
            chosen.update(tables[group][1])
        for ident in parts:
            require(ident in mapping, f"Unknown component {ident} for {wheel}")
            chosen.add(ident)
        return [(mapping[ident], ident) for ident in sorted(chosen)]


def write_step(plan, path, writer):
    with path.open("xb") as stream:
        subprocess.run([writer], input=encoded(plan), stdout=stream, check=True)
    require(path.stat().st_size > 1000, "Empty assembly")


def inspect(plan, path, checker):
    run = subprocess.run([checker, path], input=encoded(plan), stdout=subprocess.PIPE, check=True)
    results = [row for row in run.stdout.splitlines() if row.startswith(b"RESULT ")]
    require(len(results) == 1, f"No unique XDE report for {path.name}")
    return json.loads(results[0][7:])


def confirm(plan, result):
    require(set(result) == {p["id"] for p in plan["parts"]}, "Readback member list changed")
    for part in plan["parts"]:
        ident = part["id"]
        test = result[ident]
        native = part["representation"] == "native"
        require(
            all(math.isfinite(d) and d >= 0 for d in test.values())
            and min(test["faces"], test["vertices"], test["volume_mm3"]) > 0
            and test["bound_delta_mm"] <= (1e-3 if native else 1e-6)
            and test["vertex_delta_mm"] <= (1e-4 if native else 1e-8)
            and (not native or test["centroid_delta_mm"] <= 1e-4)
            and test["volume_delta_mm3"]
            <= max(1e-5 if native else 1e-6, (test["volume_mm3"] + test["volume_delta_mm3"]) * 1e-8),
            f"Invalid geometry after import for {ident}",
        )


def issue_set(cat, folder, args):
    """Produce or reconstruct the manifest from component identities and checked files."""
    verify = args.verify
    saved = json.loads(regular(folder, "readback.json").read_bytes()) if verify else {}
    tested = {}
    layers = {}
    manifest = io.StringIO(newline="")
    writer = csv.writer(manifest, lineterminator="\n")
    writer.writerow(
        [
            "layer",
            "assembly_id",
            "solids",
            "native",
            "faceted",
            "step",
            "bytes",
            "sha256",
            "reused_from",
            "units",
            "physical_fit_verified",
        ]
    )
    order = [cat.stock] + sorted(set(cat.groups) - {cat.stock})
    total = sum(map(len, cat.groups.values()))
    index = 0
    for layer in order:
        layer_data = layers[layer] = {}
        for group, ids in cat.groups[layer].items():
            index += 1
            match = cat.groups[cat.stock].get(group) == ids
            shared = (
                layer != cat.stock
                and match
                and all(cat.wheels[layer][i]["reused_from"] == cat.stock for i in ids)
            )
            owner = cat.stock if shared else layer
            rel = f"{owner}/{group}.step"
            if not shared:
                plan = cat.plan(group, [(layer, i) for i in ids])
                if not verify:
                    (folder / owner).mkdir(exist_ok=True)
                    write_step(plan, folder / rel, args.writer)
                file = regular(folder, rel)
                print(f"{index}/{total}  {rel}  {len(ids)} solids", flush=True)
                if verify:
                    stats = saved[rel]
                    if args.reopen:
                        require(stats == inspect(plan, file, args.checker), f"Readback differs for {rel}")
                else:
                    stats = inspect(plan, file, args.checker)
                confirm(plan, stats)
                tested[rel] = stats
                native = sum(x["representation"] == "native" for x in plan["parts"])
                record = dict(
                    file="cad/assemblies/" + rel,
                    bytes=file.stat().st_size,
                    sha256=digest(file),
                    native=native,
                    faceted=len(ids) - native,
                    solids=len(ids),
                    members=ids,
                    reused_from="",
                )
            else:
                record = {**layers[owner][group], "reused_from": owner}
            layer_data[group] = record
            writer.writerow(
                [
                    layer,
                    group,
                    len(ids),
                    record["native"],
                    record["faceted"],
                    record["file"],
                    record["bytes"],
                    record["sha256"],
                    record["reused_from"],
                    "mm",
                    "false",
                ]
            )
    require(
        set(tested) == {p.relative_to(folder).as_posix() for p in folder.rglob("*.step")},
        "Extra or missing STEP assembly",
    )
    files = {"readback.json": encoded(tested), "index.csv": manifest.getvalue().encode()}
    files["index.json"] = encoded(
        dict(
            units="mm",
            fit_verified=False,
            wheel=cat.stock,
            unique_files=len(tested),
            inputs_sha256=cat.inputs,
            results_sha256={k: hashlib.sha256(v).hexdigest() for k, v in files.items()},
            layers=layers,
        )
    )
    for filename, content in files.items():
        if verify:
            require(regular(folder, filename).read_bytes() == content, f"Changed assembly {filename}")
        else:
            with (folder / filename).open("xb") as stream:
                stream.write(content)
    print(
        f"{len(tested)} distinct installed assemblies. {sum(map(len, tested.values()))} individually named solids."
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path, help="Directory containing parts/step-index.json")
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument(
        "--all", action="store_true", help="Write and reopen every assembly for a fresh package"
    )
    mode.add_argument(
        "--verify", action="store_true", help="Check an existing package and every report digest"
    )
    mode.add_argument("--list", action="store_true", help="List available assemblies")
    mode.add_argument("--out", type=Path, help="Custom selection, new .step file")
    parser.add_argument("--wheel", help="Use this wheel layer with the installed body")
    parser.add_argument(
        "--assembly", action="append", default=[], metavar="ID", help="Include a group (repeatable)"
    )
    parser.add_argument(
        "--part", action="append", default=[], metavar="ID", help="Include a component (repeatable)"
    )
    parser.add_argument("--writer", type=Path, default=Path("build/p2_collect"))
    parser.add_argument("--checker", type=Path, default=Path("build/p2_kit_check"))
    parser.add_argument("--reopen", action="store_true", help="Reimport all STEP assemblies when verifying")
    parser.add_argument(
        "--portable", action="store_true", help="Custom export only, omit the Open CASCADE readback"
    )
    args = parser.parse_args()
    require(not (args.portable or args.part or args.assembly) or args.out, "Custom options need --out")
    require(not args.reopen or args.verify, "--reopen requires --verify")
    require(not args.wheel or args.list or args.out, "--wheel is for --list or --out")
    cat = Catalogue(args.model.resolve(strict=True))
    wheel = args.wheel or cat.stock
    if args.list:
        for group, (_, ids) in sorted(cat.available(wheel).items()):
            print(f"{group:36} {len(ids):5} solids")
        return
    if args.out:
        target = args.out.absolute()
        require(
            target.suffix.lower() in (".stp", ".step") and not target.is_symlink() and not target.exists(),
            "Choose a new .step file",
        )
        selection = cat.select(wheel, args.assembly, args.part)
        require(selection, "Select at least one --assembly or --part")
        plan = cat.plan("p2-" + wheel + "-selection", selection)
        with tempfile.TemporaryDirectory(dir=target.parent) as tmp:
            staging = Path(tmp) / target.name
            write_step(plan, staging, args.writer)
            if not args.portable:
                confirm(plan, inspect(plan, staging, args.checker))
            # Link an already complete file without replacing a pre-existing output.
            os.link(staging, target)
        print(
            target,
            len(selection),
            "installed solids in mm.",
            "No extra import test." if args.portable else "XDE readback passed.",
        )
        return
    target = cat.root / "cad/assemblies"
    require(
        target.parent.resolve() == target.parent and not target.is_symlink(), "Expected a local CAD directory"
    )
    if args.verify:
        issue_set(cat, target, args)
    else:
        require(
            not (cat.root / "SHA256SUMS").exists() and not target.exists(),
            "Choose an unsealed model with no cad/assemblies",
        )
        with tempfile.TemporaryDirectory(prefix=".collect-", dir=target.parent) as tmp:
            staging = Path(tmp) / "assemblies"
            staging.mkdir()
            issue_set(cat, staging, args)
            require(not target.exists(), "Output already exists")
            staging.rename(target)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as exc:
        sys.exit(f"assemblies: {exc}")
