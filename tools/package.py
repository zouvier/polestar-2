"""Seal and verify the V2 release from the project root.

manifest writes the first checksum file for a complete, unsealed directory.
pack builds the selected archives, verifies each by streaming it back and writes
ARCHIVES-v2.sha256 when all four pass. check repeats verification against disk.
An existing archive or seal is never replaced.
"""

import argparse
from hashlib import sha256
from pathlib import Path, PurePosixPath
from zipfile import ZIP_DEFLATED, ZIP_STORED, ZipFile

BASE = Path("out/P2-v2")
PRODUCT = "Polestar-2-MY24-PPP-v2"
SEAL = "SHA256SUMS"
CATALOG = "ARCHIVES-v2.sha256"
KINDS = ("source", "print-kit", "CAD", "complete")
PACKED = {".3mf", ".png", ".pdf", ".jpg", ".jpeg"}
EXCLUDE = {
    ".DS_Store",
    "node_modules",
    "__pycache__",
    "private",
    ".git",
    ".deps",
    ".venv",
    "tmp",
    ".pytest_cache",
    ".ruff_cache",
    "playwright-report",
    "test-results",
}
READ = 2**20


def files(folder):
    if folder.is_symlink() or not folder.is_dir():
        raise ValueError(f"Expected a project directory at {folder}")
    for path in sorted(folder.iterdir()):
        if path.name in EXCLUDE or path.suffix in {".pyc", ".blend1"}:
            continue
        if path.is_symlink():
            raise ValueError(f"Refusing to follow {path}")
        if path.is_file():
            yield path
        elif path.is_dir():
            yield from files(path)
        else:
            raise ValueError(f"Unsupported entry {path}")


def stream_digest(reader):
    ctx = sha256()
    while data := reader.read(READ):
        ctx.update(data)
    return ctx.hexdigest()


def digest(item):
    if isinstance(item, bytes):
        return sha256(item).hexdigest()
    if item.is_symlink() or not item.is_file():
        raise ValueError(f"Expected a file at {item}")
    with item.open("rb") as reader:
        return stream_digest(reader)


def paths(contents):
    if not contents:
        raise ValueError("Empty archive")
    unique = set()
    for key in sorted(contents):
        path = PurePosixPath(key)
        if (
            not path.parts
            or path.as_posix() != key
            or path.is_absolute()
            or any(c in key for c in "\r\n\0:\\")
            or EXCLUDE.intersection(path.parts)
            or ".." in path.parts
            or key.casefold() in unique
        ):
            raise ValueError(f"Unsafe or duplicate name {key!r}")
        unique.add(key.casefold())
        yield key


def manifest(contents):
    return "".join(f"{digest(contents[key])}  {key}\n" for key in paths(contents)).encode()


def record(path, data):
    if path.is_symlink():
        raise ValueError(path)
    if path.exists():
        if path.read_bytes() != data:
            raise ValueError(f"Existing file differs at {path}. Choose a fresh destination.")
        return
    with path.open("xb") as f:
        f.write(data)


def release(base):
    entries = {p.relative_to(base).as_posix(): p for p in files(base) if p != base / SEAL}
    allowed = {
        "Open model.html",
        "dimensions.pdf",
        "dimensions.svg",
        "START-HERE.txt",
        "vehicle.glb",
        "P2-reference.blend",
        "bin",
        "cad",
        "gauges",
        "coupons",
        "layers",
        "parts",
        "references",
        "previews",
        "print",
        "reports",
        "sections",
        "surface-examples",
    }
    found = {k.split("/")[0] for k in entries}
    if found != allowed:
        raise ValueError(f"Review top-level entries. Missing {allowed - found}, extra {found - allowed}")
    needs = {
        "bin/p2-macos-arm64",
        "bin/wheels.json",
        "cad/vehicle.step",
        "parts/P2-assembled-mm.3mf",
        "parts/step-index.json",
        "parts/step-index.csv",
        "parts/parts.csv",
        "reports/readback.json",
        "reports/parts-check.json",
        "reports/native-static.json",
        "reports/tests/motion-check.json",
        "reports/controls-check.json",
        "reports/representation.json",
        "reports/cargo-check.json",
        "reports/blender-check.json",
        "reports/slicing.txt",
        "reports/tests/ctest.log",
        "previews/front34.png",
        "print/factory20-1to24.3mf",
        "gauges/print-at-100-percent.pdf",
        "references/phone/block.3mf",
        "parts/door-gap-proof/both-edges-mm.3mf",
    }
    if missing := needs - entries.keys():
        raise ValueError(f"Missing release files {missing}")
    for key, path in entries.items():
        if path.stat().st_size == 0 or path.suffix in {".tmp", ".partial", ".gcode"}:
            raise ValueError(f"Check {key} before sealing")
    return entries


def source():
    roots = ("README.md", "CHANGELOG.md", "CONTRIBUTING.md", "LICENSE", "CMakeLists.txt", ".gitignore")
    src = [Path(p) for p in roots]
    for folder in ("config", "docs", "examples", "include", "src", "tests", "tools", "viewer"):
        src.extend(files(Path(folder)))
    return {f.as_posix(): f for f in src}


def check_zip(file, name, contents, hashes):
    # Exhausting each reader validates the CRC in addition to the SHA-256.
    folder = name + "/"
    with ZipFile(file) as arc:
        expected = {folder + k for k in contents} | {folder + SEAL}
        names = arc.namelist()
        if len(names) != len(expected) or set(names) != expected:
            raise ValueError("Archive table of contents mismatch")
        if arc.read(folder + SEAL) != hashes:
            raise ValueError("Manifest changed")
        for line in hashes.decode().splitlines():
            key = line[66:]
            with arc.open(folder + key) as member:
                if stream_digest(member) != line[:64]:
                    raise ValueError(f"Archive member differs from input at {key}")
            item = contents[key]
            if isinstance(item, Path) and (item.stat().st_mode & 0o111):
                if not (arc.getinfo(folder + key).external_attr >> 16) & 0o111:
                    raise ValueError(f"Execute bits missing at {key}")


def archive(dest, name, contents, create):
    filename = dest / (name + ".zip")
    temp = filename.with_suffix(".zip.partial")
    if SEAL in contents or filename.is_symlink() or temp.is_symlink():
        raise ValueError(filename)
    hashes = manifest(contents)
    if create and not filename.exists():
        with ZipFile(
            temp, "x", compression=ZIP_DEFLATED, compresslevel=5, allowZip64=True, strict_timestamps=False
        ) as arc:
            arc.writestr(name + "/" + SEAL, hashes)
            for key, item in sorted(contents.items()):
                member = name + "/" + key
                if isinstance(item, bytes):
                    arc.writestr(member, item)
                else:
                    arc.write(
                        item, member, compress_type=ZIP_STORED if item.suffix in PACKED else ZIP_DEFLATED
                    )
        check_zip(temp, name, contents, hashes)
        # Exclusive creation. A racing writer cannot replace a prior verified delivery.
        filename.hardlink_to(temp)
        temp.unlink()
    else:
        check_zip(filename, name, contents, hashes)
    print(filename, len(contents) + 1, "members", filename.stat().st_size, "bytes verified", flush=True)
    return filename


USE_NOTICE = (Path(__file__).resolve().parents[1] / "docs" / "MODEL-USE.txt").read_bytes()
HEADER = b"POLESTAR 2 / MY24 / LONG RANGE DUAL MOTOR / PILOT + PLUS + PERFORMANCE\n\n" + USE_NOTICE + b"\n"
CAD_NOTE = HEADER + b"""Use millimeters. X increases from nose to tail, Y to vehicle right and Z upward.
Stock layout: cad/vehicle.step contains the native subset. It omits components.
Use parts/step-index.csv for the individual STEP paths. Filter by vehicle or
selected wheel set. Import each required part once, at the existing origin.
Keep alternatives out of the installed assembly. The faceted STEP solids
preserve the meshes. Their polygon edges are not design curves.
The base envelope is an alternate reference surface. It fills the interior.

Check sections/assembly and references for cuts and estimated opening travel.
The geometry is full size. Local fit, hardware and clearances are unverified.
Never drill or certify wheel, brake, battery or structural work from this model.
Consult docs/SOURCES.md and docs/MEASUREMENT.md before using an interface.
"""

PRINT_NOTE = HEADER + b"""Start with print/factory20-1to24.3mf at 100 percent. It is 191.917 mm long.
The full-mm display is 4,606 mm long. STL units are millimeters.
The display uses fixed wheels and reinforced features in one solid.
Place tires down. Review supports under the body, mirrors and arches.
The layer tests are software checks. No physical print or car was measured.

Keep the remaining samples full size. Use parts/door-gap-proof for the two
separate door edges. The two pieces in that 3MF are already aligned.
In gauges/ choose a gauge.3mf or print the Letter PDF at actual size.
Verify the 100 mm reference and each 180 mm outline. In coupons/ print
positive and negative separately. Use files labelled in-place only in CAD.
The phone samples under references/phone are inert blocks, with no battery,
charging electronics, buttons or camera bump. Use the assembled vehicle
from the complete archive for component-level work.

See docs/MEASUREMENT.md. These files are for comparison and prototypes only.
Verify interfaces on your own car. Never drive with samples attached.
"""


def selected(kind, base, art):
    if kind == "source":
        return source()
    if kind == "complete":
        contents = source()
        for key, item in {**art, SEAL: base / SEAL}.items():
            contents["out/P2-v2/" + key] = item
        return contents
    core = {
        "dimensions.pdf",
        "dimensions.svg",
        "previews/front34.png",
        "reports/wheels.json",
        "reports/dimensions.json",
        "reports/readback.json",
    }
    common = {k: v for k, v in art.items() if k in core or k.startswith("gauges/")}
    common.update({p.as_posix(): p for p in files(Path("docs"))})
    if kind == "CAD":
        common["README.txt"] = CAD_NOTE
        common["config/wheels.json"] = Path("config/wheels.json")
        common.update(
            {
                k: v
                for k, v in art.items()
                if k.startswith(
                    (
                        "cad/",
                        "sections/",
                        "surface-examples/",
                        "references/",
                        "parts/",
                        "coupons/",
                    )
                )
                or k
                in {
                    "reports/step.json",
                    "reports/representation.json",
                    "reports/parts.json",
                    "reports/motion.json",
                    "reports/native-static.json",
                    "reports/native-sections.json",
                    "reports/section-comparison.json",
                }
            }
        )
    elif kind == "print-kit":
        common["README.txt"] = PRINT_NOTE
        common.update(
            {
                k: v
                for k, v in art.items()
                if k.startswith(
                    ("print/", "previews/display/", "parts/door-gap-proof/", "coupons/", "references/phone/")
                )
                or k
                in {
                    "reports/prints.json",
                    "reports/slicing.txt",
                    "reports/coupon-check.json",
                    "reports/travel-check.json",
                }
            }
        )
    else:
        raise ValueError(kind)
    return common


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("action", nargs="?", choices=["manifest", "pack", "check"], default="pack")
    ap.add_argument("--base", type=Path, default=BASE)
    ap.add_argument("--dest", type=Path, default=Path("out"))
    ap.add_argument("--kind", choices=KINDS, help="Only this kit. Source may be packaged before sealing.")
    ap.add_argument("--expected-manifest", help="Previously reviewed SHA-256 of the release manifest")
    args = ap.parse_args()
    base, dest = args.base, args.dest
    if base.resolve() == Path("out/P2").resolve() or dest.resolve().is_relative_to(base.resolve()):
        ap.error("Use a V2 release folder and write the archives outside it.")
    art = {}
    if args.kind != "source" or args.action == "manifest":
        art = release(base)
        seal = manifest(art)
        path = base / SEAL
        if args.action == "manifest":
            record(path, seal)
            print(len(art), "artifacts", digest(seal))
            return
        handoff = Path("HANDOFF.md")
        reviewed = (args.expected_manifest == digest(seal) if args.expected_manifest else
                    handoff.is_file() and digest(seal) in handoff.read_text())
        if digest(path) != digest(seal) or not reviewed:
            raise ValueError("Release changed. Check the files and the reviewed manifest digest.")
    create = args.action == "pack"
    if create:
        dest.mkdir(exist_ok=True, parents=True)
    outputs = {}
    for kind in (args.kind,) if args.kind else KINDS:
        p = archive(dest, PRODUCT + "-" + kind, selected(kind, base, art), create)
        outputs[p.name] = p
    if not args.kind:
        table = manifest(outputs)
        if create:
            record(dest / CATALOG, table)
        elif digest(dest / CATALOG) != digest(table):
            raise ValueError("Archive checksum file differs")
        print(dest / CATALOG, digest(table))


if __name__ == "__main__":
    main()
