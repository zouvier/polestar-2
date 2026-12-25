"""Package the public review downloads. Never include the local workspace or private handoff."""
import argparse
import concurrent.futures
import hashlib
from pathlib import Path
import shutil
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED

# This snapshot predates a full per-part STEP release. Only the selected sets
# below belong in the CAD download. Work from a fresh, reviewed model folder.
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
    "Polestar-2-STEP.zip": [
        "cad/hood-assembly-119.step", "cad/bonnet-locks.step", "cad/hood-linkage.step",
        "cad/carpet-and-pins.step", "cad/floor-pins.step",
    ],
    "Polestar-2-print-kit.zip": ["print", "gauges", "coupons", "parts/door-gap-proof", "reports/prints.json"],
    "Polestar-2-parts.zip": ["parts/stl", "parts/wheels", "parts/parts.csv", "reports/parts.json", "reports/wheels.json"],
    "Polestar-2-layers.zip": ["layers", "reports/motion.json", "reports/wheels.json", "reports/playback.json"],
    "Polestar-2-reference.zip": ["dimensions.svg", "dimensions.pdf", "reports", "sections", "surface-examples", "references"],
}
ALLOWED = {".step",".json",".3mf",".stl",".csv",".svg",".pdf",".dxf",".glb",".png"}
USE_NOTICE = (Path(__file__).resolve().parents[1] / "docs" / "MODEL-USE.txt").read_text(encoding="utf-8")
NOTE = f"""Polestar 2 MY24 | Long range Dual motor | Pilot, Plus and Performance

{USE_NOTICE}
Independent reconstruction. Estimated dimensions and interfaces. Check your
actual vehicle before designing parts. Physical fit and safety are unverified.
Never use the model to approve safety-critical vehicle modifications.

Keep installed transforms. STEP, STL, 3MF and DXF use millimetres. GLB uses
metres. The origin is the nose at ground level on the centreline.
Use only one wheel set at a time. The alternative sets are envelope studies.
For the display print choose factory20-1to24.3mf at 100 percent.
The 119-piece hood and carpet-and-pins STEP assemblies include hardware also
available in smaller subsets. Do not duplicate those components.

https://github.com/zouvier/polestar-2
https://zouvier.github.io/polestar-2/
"""

def digest(file):
    result=hashlib.sha256()
    with file.open("rb") as stream:
        while data:=stream.read(2**20):
            result.update(data)
    return result.hexdigest()

def create(base,out,name):
    def checked(rel):
        p=base/rel
        if p.resolve(strict=True)!=p or not p.is_relative_to(base):
            raise ValueError(rel)
        return p
    target=out/name
    if target.exists() or target.is_symlink():
        raise FileExistsError(target)
    if name in SINGLE:
        entry=checked(SINGLE[name])
        shutil.copyfile(entry,target)
        if digest(target)!=digest(entry):
            raise ValueError(name)
    else:
        prefix=target.stem+"/"
        with ZipFile(target,"x",compression=ZIP_DEFLATED,compresslevel=4) as archive:
            archive.writestr(prefix+"README.txt",NOTE)
            for rel in SETS[name]:
                src=checked(rel)
                for p in sorted(src.rglob("*")) if src.is_dir() else [src]:
                    if p.is_symlink():
                        raise ValueError(p)
                    if p.is_dir() or p.name==".DS_Store":
                        continue
                    if p.suffix not in ALLOWED or any(q.startswith(".") for q in p.relative_to(base).parts):
                        raise ValueError(p)
                    compression=ZIP_STORED if p.suffix in {".png",".3mf",".pdf"} else ZIP_DEFLATED
                    archive.write(p,prefix+p.relative_to(base).as_posix(),compress_type=compression)
        with ZipFile(target) as archive:
            if archive.testzip() or len(archive.namelist())!=len(set(archive.namelist())):
                raise ValueError(name)
    size=target.stat().st_size
    if not 0<size<2**31:
        raise ValueError(name)
    print(name,size,flush=True)
    return digest(target)+"  "+name+"\n"

if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("model",type=Path)
    ap.add_argument("destination",type=Path)
    args=ap.parse_args()
    root=args.model.resolve(strict=True)
    dest=args.destination.resolve()
    if dest.is_relative_to(root):
        ap.error("Choose a new destination outside the model folder")
    dest.mkdir(parents=True,exist_ok=True)
    if any(dest.iterdir()):
        ap.error("Use an empty folder")
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        rows=pool.map(lambda n:create(root,dest,n),sorted([*SINGLE,*SETS]))
        (dest/"SHA256SUMS.txt").write_text("".join(rows))
