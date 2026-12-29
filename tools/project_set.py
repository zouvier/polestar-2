"""Build or verify one parked project. Run from the repository root.

The C++ input stays private and separate. --native reuses an existing
factory20 --all-wheels --no-step export. --cad reuses native modules from
the same build's reference_contract test. By default both are built locally.

For integration review only, --stage KIND=DIR takes a reviewed output
directory with a sibling OUTPUT.SHA256SUMS listing exactly its relative
files. --receipt KIND=PATH selects a different listing. A staged shape
also needs a sibling INPUT.SHA256SUMS and staged solids require a sibling
NATIVE.SHA256SUMS listing the corresponding native dependencies.
No released download, remote site or prior working directory is needed.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory

from package import SEAL, digest, manifest, products, record, release, source_digest, tree
from project_set_check import (CAD, MODULES, MOTION, RECEIPT, SHAPE, STAGES, TRIM, WHEELS,
                               descriptor, match, read, require, stage_names, steps)

PYTHON = (sys.executable, "-B", "-u")


def run(*cmd, cwd=None):
    print("+", *cmd, flush=True)
    subprocess.run(cmd, check=True, cwd=cwd)


def separate(outputs, inputs):
    for i, out in enumerate(outputs):
        require(not os.path.lexists(out), f"Use a fresh output, {out} exists")
        for other in [*outputs[:i], *inputs]:
            a, b = out.resolve(), other.resolve()
            require(not a.is_relative_to(b) and not b.is_relative_to(a), "Use separate input, project and site paths")


def pairs(values):
    result = {}
    for value in values:
        key, sep, name = value.partition("=")
        require(sep and name and key in STAGES and key not in result, "Expected one KIND=PATH per stage")
        path = Path(name)
        require(not path.is_symlink(), "Linked stage or receipt")
        result[key] = path.resolve(strict=True)
    return result


def listing(path):
    require(not path.is_symlink(), "Linked receipt")
    if path.suffix == ".json":
        pairs = [(row["path"], row["sha256"]) for row in read(path)["files"]]
    else:
        pairs = []
        for line in path.read_text(encoding="utf-8").splitlines():
            checksum, name = line.split("  ", 1)
            pairs.append((name.removeprefix("./"), checksum))
    result = dict(pairs)
    require(len(result) == len(pairs) and all(re.fullmatch("[0-9a-f]{64}", v) for v in result.values()),
            "Missing, repeated or malformed receipt entries")
    return result


def native_hashes(native, cad):
    require(not (native / "project-map.json").exists(), "Do not reapply the exterior to a parked project")
    dimensions = read(native / "reports/dimensions.json")
    parts = read(native / "reports/parts.json")
    require(dimensions["wheels"]["id"] == "factory20" and dimensions["appearance"]["paint"] == "magnesium"
            and dimensions["appearance"]["seats"] == "zinc" and dimensions["exported_step"] is False
            and parts["wheel"] == "factory20" and parts["component_count"] == len(parts["components"]) == 5634
            and all(p["individual_stl"] and "solid_source" not in p and "native_step" not in p for p in parts["components"])
            and [w["id"] for w in read(native / "reports/wheels.json")] == list(WHEELS),
            "Expected factory20 --paint magnesium --seats zinc --all-wheels --no-step technical input with prints")
    names = (SHAPE - {"project-map.json"}) | MOTION | TRIM | {
        "reports/parts.json", "reports/wheels.json", "reports/dimensions.json", "references/cargo/index.json",
        "parts/parts.csv", "parts/P2-assembled-mm.3mf", *(f"parts/wheels/{k}.3mf" for k in WHEELS[1:])}
    names.update(k for k in stage_names("references", False) if k.startswith(
        ("references/phone/", "references/uk-towbar/", "references/roof-carrier-study.json")))
    result = {k: digest(native / k) for k in sorted(names)}
    if cad:
        result.update({f"cad/{m}.step": digest(cad / (m + ".step")) for m in MODULES})
    return result


def dependencies(receipt, keys, native):
    # Reviewed input lists may name a common root (e.g. model/layers/...).
    # Resolve by the expected relative paths only. Never open a listed path.
    items = listing(receipt)
    for name, checksum in items.items():
        if "/" in name and name not in keys:
            name = name.split("/", 1)[1]
        require(name in keys and digest(native / name) == checksum, "Stale technical input " + name)
        keys.remove(name)
    require(not keys, "Missing technical dependencies in " + receipt.name)


def stage_inputs(kind, directory, copy, hashes, native, project, inputs):
    if kind == "shape":
        required = (SHAPE - {"project-map.json"}) | TRIM | {
            "reports/dimensions.json", "reports/motion.json", "reports/parts.json", "reports/wheels.json"}
        dependencies(directory.parent / "INPUT.SHA256SUMS", required, native)
    elif kind == "solids":
        parts = read(copy / "reports/parts.json")
        required = {"reports/parts.json", "reports/wheels.json", "parts/parts.csv", "parts/P2-assembled-mm.3mf"}
        required.update(k for k in hashes if k.startswith("parts/wheels/"))
        for row in parts["components"]:
            if row["solid_source"] in {"unchanged", "translated", "fitted"}:
                require(re.fullmatch(r"parts/stl/[a-z0-9_-]+/[a-z0-9_-]+\.stl", row["stl"]), "Invalid STL path")
                required.add(row["stl"])
        require(len(required) == 5904, "Technical part count")
        dependencies(directory.parent / "NATIVE.SHA256SUMS", required, native)
        require(parts["vehicle_sha256"] == digest(project / "vehicle.glb")
                and parts["project_map_sha256"] == digest(project / "project-map.json"), "Solids use a different scene")
        for key in ["reports/wheels.json", *(f"parts/wheels/{k}.3mf" for k in WHEELS[1:])]:
            require(inputs[key] == hashes[key], "Different wheels " + key)
    elif kind == "step":
        names = ("vehicle.glb", "project-map.json", "reports/parts.json", "parts/stl/hood/panels-hood.stl")
        steps(read(copy / "reports/project-step.json"), {**hashes, **{k: digest(project / k) for k in names}}, inputs)


def merge(stage, project, kind, full):
    items = tree(stage)
    parts = read(stage / "reports/parts.json") if kind == "solids" else None
    match(items, stage_names(kind, full, parts), kind)
    for key, path in items.items():
        dest = project / key
        dest.parent.mkdir(parents=True, exist_ok=True)
        require(not os.path.lexists(dest), "Overlapping stages " + key)
        path.rename(dest)


def reuse(kind, directory, receipt, work, project, full, native, inputs):
    # Never hardlink back to the input. Check the actual private copy before
    # moving its files into the assembly and checking cross-stage references.
    entries = tree(directory)
    hashes = listing(receipt)
    match(entries, stage_names(kind, full, read(directory / "reports/parts.json") if kind == "solids" else None), kind)
    match(entries, hashes, kind + " receipt")
    copy = work / kind
    if sys.platform == "darwin":
        run("cp", "-cR", directory, copy)
    else:
        shutil.copytree(directory, copy)
    files = tree(copy)
    match(files, hashes, kind + " copy")
    for key, path in files.items():
        require(digest(path) == hashes[key], "Changed stage file " + key)
    stage_inputs(kind, directory, copy, hashes, native, project, inputs)
    merge(copy, project, kind, full)


def compose(args, work, native, cad, stages, receipts):
    root, app = args.output, args.app
    full = args.mode == "full"
    source = source_digest()
    if not args.native:
        run(app, "generate", "--technical-input", "--wheel", "factory20", "--all-wheels", "--paint", "magnesium",
            "--seats", "zinc", "--no-step", "--out", native)
    if full and not cad:
        # Run the stock CAD reference contract outside both the project and
        # the build directory. Only seven modules are used. Never advertise
        # unrelated native STEP paths in the installed CSV or viewer.
        run(app.parent / "p2_tests", Path("config").resolve(strict=True), cwd=work)
        cad = work / "test-output/cad"
    inputs = native_hashes(native, cad)
    for key in MOTION | TRIM:
        path = root / key
        path.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(native / key, path)
    for kind in STAGES:
        if kind == "step" and not full:
            continue
        if kind in stages:
            directory = stages[kind]
            receipt = receipts.get(kind, directory.parent / "OUTPUT.SHA256SUMS")
            reuse(kind, directory, receipt, work, root, full, native, inputs)
        elif kind == "shape":
            run("node", "viewer/project-model.mjs", native, root)
        elif kind == "solids":
            run(*PYTHON, "tools/project_solid.py", native, root, root)
        elif kind == "profiles":
            run(*PYTHON, "tools/project_profiles.py", "--app", app, "--bundle", root, "--project", root,
                "--out", root, *([] if full else ["--no-step"]))
        elif kind == "step":
            run(*PYTHON, "tools/project_step.py", native, root, work / kind, "--build", app.parent, "--cad", cad)
            merge(work / kind, root, kind, full)
        elif kind == "draw":
            run(*PYTHON, "tools/project_draw.py", native, root, work / kind)
            merge(work / kind, root, kind, full)
        elif kind == "references":
            run(*PYTHON, "tools/project_reference.py", "--shape", root, "--solids", root, "--native", native,
                "--out", root, "--app", app)
        if kind == "shape":
            run("node", "viewer/project-model.test.mjs", native, root)
        if kind == "draw":
            run(*PYTHON, "tools/project_draw.py", native, root, root, "--verify-only")
    run("node", "viewer/appearance-inputs.mjs", root, "--references")
    run("node", "viewer/build.mjs", native, root, root)
    run("node", "viewer/glb-check.mjs", root)
    _, fingerprint = products(root, full, inputs)
    require(source == source_digest() and inputs == native_hashes(native, cad), "Inputs changed during generation")
    stamp = dict(version=1, mode=args.mode, fit_verified=False, source_sha256=source,
                 technical_inputs_sha256=inputs, products_sha256=fingerprint)
    record(root / RECEIPT, (json.dumps(stamp, indent=2, sort_keys=True) + "\n").encode())


def stream(root, site):
    site.mkdir(parents=True)
    run("node", "viewer/stream.mjs", root, site)
    page = site / "index.html"
    if not page.exists():
        (site / "fast.html").rename(page)
    text = page.read_bytes()
    body, blocks = descriptor(Path("viewer/project-exterior"))
    require(body in text, "Streamed descriptor differs")
    group = re.search(rb'<script type="application/json" id="groups">([^<]+)</script>', text)
    require(group, "Missing stream index")
    data = json.loads(group[1])
    expected = {*blocks, data["preview"]["hash"], *data["files"]}
    match(tree(site), {"index.html", *(f"blocks/{k}.bin" for k in expected)}, "Streamed site")
    for file in (site / "blocks").iterdir():
        require(file.name == digest(file) + ".bin", "Bad streamed block " + file.name)


def build(args):
    stages, receipts = pairs(args.stage), pairs(args.receipt)
    require(receipts.keys() <= stages.keys(), "Receipt provided for an unused stage")
    require(args.mode == "full" or not (args.cad or "step" in stages), "Preview omits STEP")
    require("step" not in stages or args.cad, "Pass --cad with the modules for a reviewed STEP stage")
    root = args.output
    for path in (args.native, args.cad):
        if path:
            require(path.is_dir() and not path.is_symlink(), "Expected an existing, unlinked input directory")
    native = args.native or root.with_name(root.name + ".native")
    separate([root] + ([] if args.native else [native]) + ([args.site] if args.site else []),
             [p for p in (args.native, args.cad, *stages.values()) if p])
    require(shutil.which("node") and Path("viewer/node_modules").is_dir(), "Install the locked viewer dependencies first")
    if not args.native:
        require("--technical-input" in subprocess.check_output([args.app, "--help"], text=True),
                "Rebuild p2 with project support before generating native inputs")
    if args.mode == "full":
        tools = ([] if args.cad else ["p2_tests"]) + ([] if "step" in stages else [
            "p2_products", "p2_collect", "p2_kit_check", "tools/faceted/p2_faceted_step", "tools/faceted/p2_check_step"])
        for name in tools:
            require(os.access(args.app.parent / name, os.X_OK), "Missing full build tool " + name)
    root.mkdir(parents=True)
    with TemporaryDirectory(prefix=".project-", dir=root.parent) as tmp:
        compose(args, Path(tmp), native, args.cad, stages, receipts)
    if args.site:
        stream(root, args.site)
    print(f"Open {root / 'Open model.html'}. Run sh tools/verify-set.sh before packaging.")


def verify(args):
    root = args.output
    art = release(root, verified=False)
    before = manifest(art)
    full = read(root / RECEIPT)["mode"] == "full"
    run(*PYTHON, "tools/project_solid_check.py", root, root)
    run(*PYTHON, "tools/project_profiles_test.py", "--bundle", root, "--project", root, "--out", root,
        *([] if full else ["--no-step"]))
    run(*PYTHON, "tools/project_reference_test.py", root)
    if full:
        report = read(root / "reports/project-step.json")
        for name, count in CAD.items():
            item = report["assemblies"][name]
            info = json.loads(subprocess.check_output([args.app, "inspect-step", "--file", root / item["file"]]))
            require(info["valid"] and info["solids"] == count and all(
                abs(x-y) < .001 for k in ("min_mm", "max_mm") for x, y in zip(info[k], item[k], strict=True)),
                "STEP placement or count differs for " + name)
    require(before == manifest({k: v for k, v in tree(root).items() if k != SEAL})
            and source_digest() == read(root / RECEIPT)["source_sha256"], "Inputs changed while checking")
    record(root / SEAL, before)
    print(len(art), "verified project files.", SEAL, digest(before))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("action", choices=("build", "verify"))
    ap.add_argument("app", type=Path, nargs="?", default=Path("build/p2"))
    ap.add_argument("output", type=Path, nargs="?", default=Path("out/P2-v2"))
    ap.add_argument("mode", nargs="?", choices=("full", "preview"), default="full")
    ap.add_argument("--native", type=Path, help="Existing read-only technical input")
    ap.add_argument("--cad", type=Path, help="Existing directory of native CAD modules")
    ap.add_argument("--site", type=Path, help="Separate fresh streamed site with index.html")
    ap.add_argument("--stage", action="append", default=[], metavar="KIND=DIR", help=", ".join(STAGES))
    ap.add_argument("--receipt", action="append", default=[], metavar="KIND=FILE")
    args = ap.parse_args()
    args.app = args.app.resolve(strict=True)
    require(os.access(args.app, os.X_OK), "Use a built p2 executable")
    require(not args.output.is_symlink(), "Use a real project directory")
    args.output = args.output.resolve()
    if args.action == "build":
        build(args)
    else:
        require(not any((args.stage, args.receipt, args.native, args.cad, args.site)) and len(sys.argv) <= 4,
                "Verification takes only APP PROJECT")
        verify(args)


if __name__ == "__main__":
    try:
        main()
    except (ValueError, KeyError, OSError, subprocess.CalledProcessError) as exc:
        raise SystemExit(f"Project set: {exc}") from exc
