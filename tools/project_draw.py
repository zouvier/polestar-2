"""Build the five-page A3 book, projection sheet, references and DXF sections.

python tools/project_draw.py NATIVE PROJECT NEW_OUTPUT [--preview DIRECTORY]
python tools/project_draw.py NATIVE PROJECT OUTPUT --verify-only

Use the matching stock technical input, parked project GLB and project map.
The native source supplies conventions, motion and verified console study.
The assembled GLB supplies every exterior surface and all installed positions.
Uses the book.py dependencies, SciPy, Shapely 2, Pillow, Node and a C++20 compiler.
"""
import argparse
from pathlib import Path
from tempfile import TemporaryDirectory

from project_draw_checks import cargo, dimensions, phone_check
from project_draw_geometry import Car, openings, require, save, section_sets
from project_draw_sheets import booklet, panel_sheet, project, vehicle_sheet


def build(model, car, output, preview):
    output.mkdir(exist_ok=True, parents=True)
    require(not any(output.iterdir()), "Drawing output must be empty")
    with TemporaryDirectory(dir=output) as scratch:
        tmp = Path(scratch)
        report = dimensions(car, model)
        report["phone_study"] = phone_check(model, car)
        report["projection"] = ("Orthographic depth sampling at 0.65 mm. Vector contours with simplified "
                                "drafting colours, opaque glazing and resolved optics. Use GLB for appearance. "
                                "Measurements, panel outlines and DXF cuts use the triangles directly.")
        vehicle_sheet(report, project(car, tmp), output / "dimensions.svg")
        print("Four parked projections ready", flush=True)
        report["sections"] = section_sets(car, output)
        report["panels"] = panel_sheet(car, output / "sections/closures.svg")
        save(output / "reports/dimensions.json", report)
        cargo(model, car, output)
        openings(model, car, output, report)
        print("Sections, cargo and opening studies ready", flush=True)
        booklet(model, output, tmp, preview)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("native", type=Path)
    parser.add_argument("project", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--owners", type=Path,
                        default=Path(__file__).resolve().parents[1] / "viewer/project-model-owners.mjs")
    parser.add_argument("--preview", type=Path)
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    car = Car(args.project, args.owners)
    print(f"{len(car.parts)} IDs, {len(car.by_id)} owners, {car.triangles} triangles", flush=True)
    if args.verify_only:
        from project_draw_test import verify
        verify(args.native, car, args.output, args.preview)
    else:
        build(args.native, car, args.output, args.preview)


if __name__ == "__main__":
    main()
