"""Full scale cutouts for the right door creases using the C++ gauge coordinates."""

import argparse
import json
from pathlib import Path

import numpy as np
import pymupdf as pdf
from profiles import Locator, Sheet, pt, MM, INK, ASH, ORANGE, GOLD, LIGHT
from p2_geometry import require

# folder, printed label, left edge on sheet, X, bottom Z, axle references
LANDS = (
    ("front-crease", "FRONT", 98.0, 2060, 811, "1,200 mm behind the front axle"),
    ("rear-crease", "REAR", 184.0, 2990, 853, "605 mm ahead of the rear axle"),
)


def outline(root, spec):
    name, tag, left, station, bottom, _ = spec
    p = json.loads((root / "gauges" / name / "profile.json").read_text())
    check = ("right", station, bottom, bottom + 180, 4, 0.25)
    require(
        tuple(p[n] for n in ("view", "station_mm", "start_mm", "end_mm", "thickness_mm", "sample_step_mm"))
        == check,
        name + " station",
    )
    require(
        p["selection"]["id"] == "panels-" + tag.lower() + "-door-r" and not p["fit_verified"],
        name + " source",
    )
    t, z = np.asarray([(v["travel_mm"], v["outermost_mm"]) for v in p["samples"]]).T
    require(np.all(np.diff(t) > 0) and abs(t[-1] - t[0] - 180) < 1e-7, name + " span")
    end = left + np.ptp(z) + 14.0
    require(end < (176 if tag == "FRONT" else 267), name + " margin")
    return np.vstack(
        (np.column_stack((left + z - z.min(), 198.0 - (t - bottom))), [[end - 5, 18], [end, 23], [end, 198]])
    )


class DoorSheet(Sheet):
    def __init__(self, doc):
        self.p = doc.new_page(width=279.4 * MM, height=215.9 * MM)

    def vertical(self, x, y, s, size=9, col=INK, bold=False):
        self.p.insert_text(
            pt(x, y), s, fontsize=size, fontname="hebo" if bold else "helv", color=col, rotate=90
        )

    def draw(self, root):
        self.box(13, 15, 3.6, 3.6, ORANGE)
        self.text(19.4, 18, "POLESTAR 2    /    MY24    /    PPP", 8, INK, True)
        self.text(13, 31, "Door creases", 21, INK, True)
        self.text(13, 38, "RIGHT SIDE     /     ACTUAL SIZE     /     mm", 8, GOLD, True)
        self.line(13, 44, 78, 44, 0.29, INK)
        scene = Locator(root)
        scene.draw(self, False, 14, 74, marks=[((x, b), (x, b + 180)) for _, _, _, x, b, _ in LANDS])
        for i, (_, tag, _, x, z, d) in enumerate(LANDS):
            cx = 14 + (4606 - x) * 0.0133
            self.line(cx, 51, cx, 59, 0.18, GOLD)
            self.text(cx, 50, tag[0], 8, GOLD, True, "center")
            y = 85 + 21 * i
            self.text(13, y, tag + "   /   X " + str(x), 10, INK, True)
            self.text(13, y + 5.3, d, 8.8, ASH)
            self.text(13, y + 10.4, f"Z {z} to {z + 180} mm above model ground", 8.5, ASH)
        self.line(13, 123, 78, 123, 0.22, LIGHT)
        self.text(13, 133, "Check before cutting", 12, INK, True)
        for j, s in enumerate(
            (
                "Print on US Letter at 100%. Disable fit.",
                "Measure both bars. Cut the fine black lines.",
                "Face the curve toward the paint with the",
                "bevel up. Hold clean card lightly and record",
                "any daylight. Avoid sliding it on the finish.",
            )
        ):
            self.text(13, 140 + j * 5.05, s, 8.65, ASH)
        self.text(13, 170, "Ride height and finish affect the readings.", 8.45, ASH)
        self.text(13, 175, "Trial contours only. Verify on your car.", 8.45, ASH, True)
        self.line(13, 192, 63, 192, 0.34, INK)
        self.text(38, 188, "50 mm", 8, INK, True, "center")
        for x in [13, 63]:
            self.line(x, 190, x, 194, 0.3, INK)
        self.line(89, 98, 89, 198, 0.34, INK)
        self.vertical(86, 153, "100 mm", 8, INK, True)
        for y in [98, 198]:
            self.line(87, y, 91, y, 0.3, INK)
        for spec in LANDS:
            _, tag, left, x, z, _ = spec
            shape = outline(root, spec)
            back = float(shape[:, 0].max())
            self.poly(shape, None, INK, 0.16)
            for i in range(0, 180, 10):
                self.line(back - 1.4, 198 - i, back - (4.7 if i % 50 == 0 else 3.0), 198 - i, 0.14, ASH)
            self.text(left + 14, 31, tag[0], 23, GOLD, True)
            self.vertical(back - 6.5, 193, f"RIGHT   /   {tag}   /   X {x} mm", 10, INK, True)
            self.vertical(back - 6.5, 122, f"Z {z} - {z + 180} mm     /     180 mm", 8.5, ASH)
            self.vertical(back - 6.5, 42, "UP", 9, GOLD, True)
            self.line(back - 7.5, 35, back - 7.5, 26, 0.4, GOLD)
            self.poly([(back - 7.5, 24), (back - 9, 28), (back - 6, 28)], GOLD, GOLD, 0.1)


def check(root):
    path = root / "gauges" / "door-creases.pdf"
    with pdf.open(path) as doc:
        require(len(doc) == 1, "Only one page expected")
        p = doc[0]
        require(
            abs(p.rect.width / MM - 279.4) < 0.001 and abs(p.rect.height / MM - 215.9) < 0.001,
            "US Letter size",
        )
        ds = p.get_drawings()
        lines = np.array([[d["rect"].width / MM, d["rect"].height / MM] for d in ds])
        for bar in [[0, 100], [50, 0]]:
            require(np.min(np.max(abs(lines - bar), axis=1)) < 0.001, "Scale bar")
        cuts = sorted([d for d in ds if abs(d["rect"].height / MM - 180) < 0.001], key=lambda d: d["rect"].x0)
        require(len(cuts) == 2, "Both cutouts must measure 180 mm")
        for spec, d in zip(LANDS, cuts):
            want = outline(root, spec)
            got = np.array([tuple(r[1]) for r in d["items"]]) / MM
            require(want.shape == got.shape and np.max(abs(want - got)) < 0.0001, "PDF vertices " + spec[0])
            print(
                spec[0],
                len(want) - 3,
                "profile points, 180 mm, maximum file error mm",
                np.max(abs(want - got)),
            )


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("root", type=Path)
    ap.add_argument("--verify-only", action="store_true")
    args = ap.parse_args()
    if not args.verify_only:
        with pdf.open() as doc:
            DoorSheet(doc).draw(args.root)
            doc.set_metadata({"title": "Polestar 2 MY24 | Upper door contour checks, 1:1"})
            doc.save(args.root / "gauges" / "door-creases.pdf", garbage=4, deflate=True)
    check(args.root)
