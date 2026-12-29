"""Build or check the public downloads against a sealed full project."""

import argparse
from pathlib import Path
import shutil
from zipfile import BadZipFile

from package import SEAL, archive, digest, manifest, record, release, tree
from project_set_check import CAD, match, require


SINGLE = {
    "Polestar-2-offline.html": "Open model.html",
    "Polestar-2.glb": "vehicle.glb",
    "Polestar-2-assembly-mm.3mf": "parts/P2-assembled-mm.3mf",
    "Polestar-2-1to24.3mf": "print/factory20-1to24.3mf",
    "dimensions.pdf": "dimensions.pdf",
    "print-at-100-percent.pdf": "gauges/print-at-100-percent.pdf",
    "door-creases.pdf": "gauges/door-creases.pdf",
}
SETS = {
    "Polestar-2-STEP.zip": ("reports/project-step.json", *(f"cad/{key}.step" for key in CAD)),
    "Polestar-2-print-kit.zip": ("print/", "gauges/", "coupons/", "parts/door-gap-proof/", "reports/prints.json"),
    "Polestar-2-parts.zip": ("parts/stl/", "parts/wheels/", "parts/parts.csv", "reports/parts.json", "reports/wheels.json"),
    "Polestar-2-layers.zip": ("layers/", "reports/motion.json", "reports/wheels.json", "reports/playback.json"),
    "Polestar-2-reference.zip": ("dimensions.svg", "dimensions.pdf", "reports/", "sections/", "surface-examples/", "references/"),
}
TABLE = "SHA256SUMS.txt"
USE_NOTICE = (Path(__file__).resolve().parents[1] / "docs" / "MODEL-USE.txt").read_text(encoding="utf-8")
NOTE = f"""Polestar 2 MY24 | Long range Dual motor | Pilot, Plus and Performance

{USE_NOTICE}
Independent reconstruction. Estimated dimensions and interfaces. Check your
actual vehicle before designing parts. Physical fit and safety are unverified.
Never use the model to approve safety-critical vehicle modifications.

Keep installed transforms. STEP, STL, 3MF and DXF use millimetres. GLB uses
metres. X increases aft from the nominal front plane. The parked body
projects ahead of X=0. Y is right of centre, Z up from nominal ground.
Read project-map.json for owner links. A shared reference has no separate
mesh or STL. Count each owner once. Use the parked seats at 55 percent.
Use a GLB reader with KHR_materials_transmission for the glazing.
Use only one wheel set at a time. The alternative sets are envelope studies.
For the display print choose factory20-1to24.3mf at 100 percent.
The 119-piece hood and carpet-and-pins STEP assemblies include hardware also
available in smaller subsets. Do not duplicate those components.

https://github.com/zouvier/polestar-2
https://zouvier.github.io/polestar-2/
"""

def members(name, art):
    selected = {"README.txt": NOTE.encode(), "project-map.json": art["project-map.json"]}
    for path in SETS[name]:
        group = {key: item for key, item in art.items() if key == path or path.endswith("/") and key.startswith(path)}
        require(group, "Missing project content " + path)
        selected.update(group)
    return selected


def download_files(art, dest, create):
    outputs = {}
    for name in sorted([*SINGLE, *SETS]):
        target = dest / name
        if name in SINGLE:
            entry = art[SINGLE[name]]
            if create:
                with entry.open("rb") as source, target.open("xb") as writer:
                    shutil.copyfileobj(source, writer, 2**20)
            require(digest(target) == digest(entry), "Changed single file " + name)
        else:
            archive(dest, target.stem, members(name, art), create)
        require(0 < target.stat().st_size < 2**31, "Asset size outside release limit " + name)
        outputs[name] = target
    table = manifest(outputs)
    if create:
        record(dest / TABLE, table)
    require(digest(dest / TABLE) == digest(table), "Download checksum file differs")
    match(tree(dest), {*outputs, TABLE}, "Download directory")
    print(len(outputs), "verified downloads.", TABLE, digest(table))


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("model", type=Path)
    ap.add_argument("destination", type=Path)
    ap.add_argument("--check", action="store_true", help="Read back existing files without changing them")
    ap.add_argument("--expected-manifest", help="Require a previously reviewed project SHA256SUMS digest")
    args = ap.parse_args()
    if args.model.is_symlink() or args.destination.is_symlink():
        ap.error("Use real directories")
    root = args.model.resolve(strict=True)
    dest = args.destination.resolve()
    if dest.is_relative_to(root) or root.is_relative_to(dest):
        ap.error("Choose a separate destination outside the project")
    if args.check:
        match(tree(dest), {*SINGLE, *SETS, TABLE}, "Download directory")
    elif dest.exists() and any(dest.iterdir()):
        ap.error("Choose an empty or new folder")
    if args.expected_manifest and digest(root / SEAL) != args.expected_manifest:
        ap.error("Reviewed project checksum does not match")
    art = release(root)
    if not args.check:
        dest.mkdir(parents=True, exist_ok=True)
    download_files(art, dest, not args.check)
    require(digest(root / SEAL) == digest(manifest(art)), "Project changed during packaging")


if __name__ == "__main__":
    try:
        main()
    except (BadZipFile, OSError, ValueError, KeyError) as exc:
        raise SystemExit(f"Downloads: {exc}") from exc
