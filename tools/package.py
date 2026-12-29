"""Package a checked full project, or the reproducible sources alone.

Run tools/verify-set.sh first. The manifest action prints the verified seal
digest. Pass that reviewed digest with --expected-manifest to pack or check.
Existing files must match byte for byte and are never overwritten.
"""

import argparse
from hashlib import sha256
import shutil
from pathlib import Path, PurePosixPath
from zipfile import ZIP_DEFLATED, ZIP_STORED, BadZipFile, ZipFile, ZipInfo

from project_set_check import RECEIPT, check, descriptor, read, require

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


def files(folder, *, strict=False):
    if folder.is_symlink() or not folder.is_dir():
        raise ValueError(f"Expected a project directory at {folder}")
    for path in sorted(folder.iterdir()):
        if not strict and (path.name in EXCLUDE or path.suffix in {".pyc", ".blend1"}):
            continue
        if path.is_symlink():
            raise ValueError(f"Refusing to follow {path}")
        if path.is_file():
            yield path
        elif path.is_dir():
            yield from files(path, strict=strict)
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


def tree(root):
    return {path.relative_to(root).as_posix(): path for path in files(root, strict=True)}


def products(base, full, native):
    entries = tree(base)
    entries.pop(SEAL, None)
    entries.pop(RECEIPT, None)
    for key, path in entries.items():
        if not path.stat().st_size:
            raise ValueError(f"Empty product {key}")
    table = manifest(entries)
    hashes = {line[66:]: line[:64] for line in table.decode().splitlines()}
    check(base, hashes, full, native)
    return entries, digest(table)


def release(base, *, verified=True):
    # A manifest command must never bless an arbitrary tree, even one that
    # contains old checks, valid STL files and a plausible viewer.
    require(not any(path.is_symlink() for path in (base, base / "reports", base / RECEIPT)), "Linked project or report")
    stamp = read(base / RECEIPT)
    full = stamp["mode"] == "full"
    require(stamp["version"] == 1 and stamp["mode"] in ("preview", "full"), "Unknown project set")
    require(not verified or full, "Release packaging needs the full project")
    require(stamp["source_sha256"] == source_digest(), "Different project source. Rebuild before packaging.")
    entries, current = products(base, full, stamp["technical_inputs_sha256"])
    require(stamp["products_sha256"] == current, "Project changed since generation")
    entries[RECEIPT] = base / RECEIPT
    if verified or (base / SEAL).exists():
        require(digest(base / SEAL) == digest(manifest(entries)), "Changed or unverified project seal")
    return entries


def source():
    roots = ("README.md", "CHANGELOG.md", "CONTRIBUTING.md", "LICENSE", "CMakeLists.txt", ".gitignore")
    src = [Path(p) for p in roots]
    for folder in ("config", "docs", "examples", "include", "src", "tests", "tools", "viewer"):
        src.extend(files(Path(folder)))
    # Keep tooling and reviewed documentation. Only the converted project
    # package may supply binary geometry. Never take arbitrary local assets.
    _, blocks = descriptor(Path("viewer/project-exterior"))
    media = {"viewer/project-exterior/blocks/" + k + ".bin" for k in blocks}
    media.update({"docs/viewer.png", "docs/pillar-review.jpg"})
    media.update(f"docs/joints/{name}-{stage}.png" for stage in ("before", "after")
                 for name in ("center", "front", "lamp"))
    text = {".cpp", ".hpp", ".in", ".md", ".sh", ".py", ".js", ".mjs", ".css", ".html", ".json", ".csv", ".txt"}
    for path in src:
        if path.as_posix() not in roots and path.as_posix() not in media:
            require(path.suffix in text and not any(p.startswith(".") for p in path.parts),
                    f"Review unexpected source file {path}")
    contents = {f.as_posix(): f for f in src}
    for key in ("viewer/project-model.mjs", "viewer/appearance-inputs.mjs", "viewer/package-lock.json",
                "src/main.cpp", "tools/project_cli.py", "tools/project_set.py", "tools/project_solid.py",
                "tools/project_profiles.py", "tools/project_step.py", "tools/project_reference.py",
                "tools/project_draw.py", "tools/requirements-qa.txt", "docs/MODEL-USE.txt", "docs/THIRD-PARTY.md"):
        require(key in contents, "Missing project source " + key)
    return contents


def source_digest():
    return digest(manifest(source()))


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
        # Fix timestamps and permissions. Read multi-hundred MB assets as
        # streams, and verify against the original input digest after close.
        with ZipFile(temp, "x", allowZip64=True) as arc:
            for key, item in sorted({**contents, SEAL: hashes}.items()):
                info = ZipInfo(name + "/" + key)
                info.create_system = 3
                executable = isinstance(item, Path) and item.stat().st_mode & 0o111
                info.external_attr = (0o100755 if executable else 0o100644) << 16
                info.compress_type = ZIP_STORED if Path(key).suffix in PACKED else ZIP_DEFLATED
                if isinstance(item, bytes):
                    arc.writestr(info, item)
                else:
                    info.file_size = item.stat().st_size
                    with item.open("rb") as stream, arc.open(info, "w") as writer:
                        shutil.copyfileobj(stream, writer, READ)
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
CAD_NOTE = HEADER + b"""Use millimetres. X increases towards the rear, Y right and Z up.
X=0 is the nominal front plane. The parked body extends ahead of it.
The five STEP assemblies contain selected installed products only. The
hood includes its locks and linkage. The carpet includes its floor pins.
Do not load those subsets twice. The hood uses flat triangular faces.
Read project-map.json and parts/parts.csv before importing solids. Shared
catalogue IDs refer to an owner. Import its STL once at the installed origin.
Use one wheel set at a time. Alternative wheels are envelope studies.

Read docs/SOURCES.md and docs/MEASUREMENT.md. Local fit, hardware, travel,
safety and clearances are unverified. Never drill or certify wheel, brake,
battery or structural work from these estimates.
"""

PRINT_NOTE = HEADER + b"""Start with print/factory20-1to24.3mf at 100 percent. See reports/prints.json
for digital spans. STL units are millimetres. The display print has a filled
interior, fixed wheels and simplified features. Place tyres down and review
supports under the body, mirrors and arches. Physical printability is unverified.

Keep the remaining samples full size. The two door edges in the 3MF under
parts/door-gap-proof are aligned. In gauges/ choose a gauge.3mf or print
the Letter PDF at actual size. Verify the 100 mm reference and each 180 mm
outline. In coupons/ print positive and negative separately. Use files
labelled in-place only in CAD. The phone samples are inert blocks with no
battery, charging electronics, buttons or camera bump.

See docs/MEASUREMENT.md. Verify interfaces on your own vehicle. Never
drive with samples attached. No measurements of the actual car are implied.
"""


def selected(kind, base, art):
    if kind in ("source", "complete"):
        contents = source()
        if kind == "complete":
            contents.update({"out/P2-v2/" + k: p for k, p in {**art, SEAL: base / SEAL}.items()})
        return contents
    common = {"dimensions.pdf", "dimensions.svg", "project-map.json", "reports/wheels.json",
              "reports/dimensions.json", "reports/prints.json"}
    if kind == "CAD":
        folders = ("cad/", "sections/", "references/", "parts/", "coupons/", "surface-examples/", "reports/", "gauges/")
        contents = {"README.txt": CAD_NOTE, "config/wheels.json": Path("config/wheels.json")}
    elif kind == "print-kit":
        folders = ("print/", "gauges/", "parts/door-gap-proof/", "coupons/", "references/phone/")
        contents = {"README.txt": PRINT_NOTE}
    else:
        raise ValueError(kind)
    contents.update({k: v for k, v in art.items() if k in common or k.startswith(folders)})
    contents.update({k: v for k, v in source().items() if k.startswith("docs/") or k == "LICENSE"})
    return contents


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("action", nargs="?", choices=["manifest", "pack", "check"], default="pack")
    ap.add_argument("--base", type=Path, default=BASE)
    ap.add_argument("--dest", type=Path, default=Path("out"))
    ap.add_argument("--kind", choices=KINDS, help="Only this kit. Source may be packaged before sealing.")
    ap.add_argument("--expected-manifest", help="Previously reviewed SHA-256 of the release manifest")
    args = ap.parse_args()
    base, dest = args.base, args.dest
    if base.is_symlink() or dest.is_symlink() or dest.resolve().is_relative_to(base.resolve()):
        ap.error("Use a V2 release folder and write the archives outside it.")
    art = {}
    if args.kind != "source" or args.action == "manifest":
        art = release(base)
        seal = manifest(art)
        path = base / SEAL
        if args.action == "manifest":
            print(len(art), "artifacts", digest(seal))
            return
        if args.expected_manifest != digest(seal) or digest(path) != digest(seal):
            raise ValueError("Supply the reviewed manifest digest with --expected-manifest")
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
    try:
        main()
    except (BadZipFile, OSError, ValueError, KeyError) as exc:
        raise SystemExit(f"Package: {exc}") from exc
