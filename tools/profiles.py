"""Life-size US Letter paper checks and a measurement sheet for the two example gauges."""

from pathlib import Path
import argparse
import json
import numpy as np
import pymupdf as pdf
from functools import lru_cache
from p2_geometry import solid, weld
import worksheet
import trimesh

MM = 72 / 25.4
INK = (0.105, 0.134, 0.15)
ASH = (0.30, 0.34, 0.37)
LIGHT = (0.78, 0.81, 0.83)
PALE = (0.943, 0.95, 0.955)
GOLD = (0.64, 0.32, 0.012)
ORANGE = (0.96, 0.58, 0.1)
WHITE = (1, 1, 1)


def pt(x, y):
    return pdf.Point(x * MM, y * MM)


class Locator:
    """Plan and right elevation from installed millimetre STLs in this bundle."""

    def __init__(self, root):
        self.root = root
        self.paths = {
            p["component_id"]: p["stl"]
            for p in json.loads((root / "reports" / "parts.json").read_bytes())["components"]
            if p.get("individual_stl")
        }

    @lru_cache(None)
    def body(self, id):
        mesh = trimesh.load_mesh(self.root / self.paths[id], process=False)
        return solid(*weld(mesh.vertices, mesh.faces))

    def draw(self, page, top, x, y, marks=None):
        def coord(a, b):
            return x + (a if top else 4606 - a) * 0.0133, y - b * 0.0133

        def shadow(id, fill=PALE, stroke=ASH, thickness=0.12):
            body = self.body(id)
            projected = (body if top else body.rotate((-90.0, 0.0, 0.0))).project().simplify(3.0)
            # Ignore small openings at the locator scale. Keep concavities,
            # panel joins, fastback glass, wheel arches and the plan taper.
            polys = projected.to_polygons()
            if not polys:
                raise ValueError("Empty locator silhouette " + id)
            for loop in polys:
                a, b = loop.T
                if (a @ np.roll(b, -1) - b @ np.roll(a, -1)) > 5000.0:
                    page.poly([coord(*q) for q in loop], fill, stroke, thickness)

        # Far surfaces first, followed by the projected outlines of the
        # separate skins. Each sketch reads the actual selected axle STL.
        for key in ("lower-front-lip", "lower-rear-valance"):
            shadow("cladding-" + key, LIGHT)
        if not top:
            for end in ("front", "rear"):
                tire = f"{end}-wheels-{end}-tyre-r"
                bounds = np.asarray(self.body(tire).bounding_box())
                centre = pt(*coord(*((bounds[:3] + bounds[3:]) * 0.5)[[0, 2]]))
                shadow(tire, ASH)
                for radius, fill in ((3.34, WHITE), (2.94, LIGHT), (1.18, ASH)):
                    page.p.draw_circle(centre, radius * MM, fill=fill, color=None)
            for key in (
                "lower-sill",
                "front-door-cladding",
                "rear-door-cladding",
                "front-wheel-flare",
                "rear-wheel-flare",
            ):
                shadow(f"cladding-{key}-r", LIGHT)
        if not top:
            for end in ("front", "rear"):
                shadow(f"door-frames-{end}-door-sash-outer-pressing-r", LIGHT)
                shadow(f"side-glass-{end}-door-glass-r", LIGHT)
        for key in ("front-bumper-cover", "rear-bumper-cover", "nose-header", "hood", "liftback"):
            shadow("panels-" + key)
        for side in "lr" if top else "r":
            for key in ("rear-quarter-and-roof-rail", "front-fender", "front-door", "rear-door"):
                shadow(f"panels-{key}-{side}")
        for key in ("roof-leading-panel", "roof-header"):
            shadow("panels-" + key)
        for key in ("windscreen", "plus-panoramic-glass", "heated-rear-glass"):
            shadow("greenhouse-" + key, LIGHT)
        if not top:
            for key in (
                "headlights-headlamp-cover-r",
                "tail-lamps-outer-tail-lamp-cover-r",
                "door-frames-front-door-b-post-applique-r",
                "door-frames-rear-door-b-post-applique-r",
                "door-frames-rear-door-quarter-applique-r",
                "glazing-seals-a-pillar-applique-r",
            ):
                shadow(key, LIGHT)
            for end in ("front", "rear"):
                shadow(f"door-frames-{end}-door-belt-moulding-r", ASH)
            shadow("mirrors-housing-r")
        else:
            for side in "lr":
                shadow("mirrors-housing-" + side)
            page.line(*coord(0, 0), *coord(4606, 0), 0.10, ASH)
        # The top locator maps +Y (right) to the top of the drawing. On the
        # right elevation the nose is on the right and +Z is up.
        a, b = ((860, 400), (860, 580)) if top else ((1900, 465), (1900, 645))
        for p, q in marks or [(a, b)]:
            page.line(*coord(*p), *coord(*q), 1.1, GOLD)
            for dot in (p, q):
                page.p.draw_circle(pt(*coord(*dot)), 0.61 * MM, fill=ORANGE, color=None)


class Sheet:
    def __init__(self, doc, number, title, legend):
        self.p = doc.new_page(width=279.4 * MM, height=215.9 * MM)
        self.box(13, 12, 4, 4, ORANGE)
        self.text(20, 15.4, "POLESTAR 2     /     MY24     /     PILOT + PLUS + PERFORMANCE", 8, ASH, True)
        self.text(266, 15.4, f"FIELD CHECK     /     0{number}   OF   02", 8, ASH, True, "right")
        self.text(13, 27, title, 23, INK, True)
        self.text(266, 26.5, legend, 10, GOLD, True, "right")
        self.line(13, 32, 266, 32, 0.35)
        self.line(13, 193, 266, 193, 0.23, LIGHT)
        self.text(
            13,
            200,
            "Reconstructed geometry. Confirm dimensions on the car before designing mating parts.",
            9,
            ASH,
        )
        self.text(266, 200, "P2   /   LRDM   /   US   /   mm", 8, ASH, True, "right")

    def text(self, x, y, s, size=9, col=INK, bold=False, align="left"):
        font = "hebo" if bold else "helv"
        length = pdf.get_text_length(s, fontname=font, fontsize=size) / MM
        x -= {"left": 0, "right": length, "center": length / 2}[align]
        if x < 8 or x + length > 271:
            raise ValueError("Text outside print area " + s)
        self.p.insert_text(pt(x, y), s, fontname=font, fontsize=size, color=col)

    def line(self, x0, y0, x1, y1, width=0.2, col=INK):
        self.p.draw_line(pt(x0, y0), pt(x1, y1), width=width * MM, color=col)

    def box(self, x, y, w, h, color):
        self.p.draw_rect(pdf.Rect(pt(x, y), pt(x + w, y + h)), fill=color, color=None)

    def poly(self, xy, fill=None, col=INK, width=0.18):
        self.p.draw_polyline(
            [pt(x, y) for x, y in xy], color=col, width=width * MM, fill=fill, closePath=True
        )

    def gauge(self, root, folder, top, y):
        p = json.loads((root / "gauges" / folder / "profile.json").read_text())
        spec = (p["view"], p["station_mm"], p["start_mm"], p["end_mm"], p["thickness_mm"])
        target = ("top", 860, 400, 580, 4) if top else ("right", 1900, 465, 645, 4)
        if spec != target or not p["source"].startswith("Reconstructed"):
            raise ValueError("The locator page requires the documented sample gauges")
        depth = [r["outermost_mm"] for r in p["samples"]]
        edge = [
            (85 + r["travel_mm"] - p["start_mm"], y + d - min(depth)) for r, d in zip(p["samples"], depth)
        ]
        back = y + max(depth) - min(depth) + 14
        self.poly(edge + [(265, back - 5), (260, back), (85, back)], None, INK, 0.18)
        for i in range(0, 180, 10):
            self.line(85 + i, back - 1.3, 85 + i, back - 2.9 if i % 50 else back - 4, 0.13, ASH)
        self.text(90, back - 6, "B    /    HOOD" if top else "A    /    RIGHT FRONT DOOR", 9, INK, True)
        self.text(177, back - 6, "180 mm     /     contact edge above", 8, ASH, False, "center")
        self.text(252, back - 6, "OUTBOARD" if top else "UP", 8, GOLD, True, "right")

    def profiles(self, root):
        scene = Locator(root)
        self.text(
            13,
            40,
            "Print at actual size on US Letter. Turn off scaling. Check the 100 mm line with a ruler before using either outline.",
            10,
        )
        self.text(
            13,
            46,
            "Cut along the fine outlines. The bevel marks the end with the higher coordinate. Compare the curved edge gently without forcing it.",
            9,
            ASH,
        )
        self.text(13, 56, "A    /    Right front door", 11, INK, True)
        scene.draw(self, False, 13, 81)
        self.text(13, 88, "1,040 mm behind the front axle", 8.5, INK, True)
        self.text(13, 93, "From 465 to 645 mm above level ground.", 8.5, ASH)
        self.text(13, 98, "Bevel up. Keep the profile vertical.", 8.5, ASH)
        self.gauge(root, "door-right", False, 55)
        self.line(13, 105, 266, 105, 0.22, LIGHT)
        self.text(13, 114, "B    /    Right side of hood", 11, INK, True)
        scene.draw(self, True, 13, 131.7)
        self.text(13, 151, "Directly above the front axle", 8.5, INK, True)
        self.text(13, 156, "400 to 580 mm right of the centerline.", 8.5, ASH)
        self.text(13, 161, "Bevel toward the right fender.", 8.5, ASH)
        self.gauge(root, "hood-right", True, 115)
        self.line(13, 168, 266, 168, 0.22, LIGHT)
        self.text(13, 177, "Scale check", 10, INK, True)
        self.text(
            13,
            183,
            "Measure from center to center of the end marks. A software scale check cannot verify your printer.",
            8.5,
            ASH,
        )
        self.line(165, 183, 265, 183, 0.18)
        for x in (165, 265):
            self.line(x, 180.5, x, 185.5, 0.2)
        self.text(215, 180, "100 mm", 9, GOLD, True, "center")

    def entry(self, key, label, left, top, right, bottom):
        widget = pdf.Widget()
        widget.field_type = pdf.PDF_WIDGET_TYPE_TEXT
        widget.field_name = key
        widget.field_label = label
        widget.field_flags = 0
        widget.rect = pdf.Rect(pt(left + 0.5, top + 0.6), pt(right - 0.5, bottom - 0.6))
        widget.text_font = "Helv"
        widget.text_fontsize = 9
        widget.text_color = INK
        widget.border_width = 0
        self.p.add_widget(widget)

    def worksheet(self):
        self.text(
            13,
            40,
            "Type here or print a copy for each area. Reuse the same feature IDs when comparing vehicles.",
            10,
        )
        for key, (x, w, label) in zip(
            worksheet.META,
            [
                (13, 63, "Vehicle / market / model year"),
                (81, 64, "Part / side / revision"),
                (150, 54, "Date / operator"),
                (209, 57, "Instrument / uncertainty"),
            ],
        ):
            self.entry(key, label, x, 51, x + w, 61)
            self.text(x, 50, label, 8, ASH, True)
            self.line(x, 61, x + w, 61, 0.2, LIGHT)
        self.text(13, 69, "Datums", 12, INK, True)
        self.text(
            41,
            69,
            "Mark the origin, the point defining positive X and a third point defining the plane. Keep a fourth point for a check.",
            9,
            ASH,
        )
        self.text(
            13,
            76,
            "Reference names, units, load, tire pressure, steering position and independent check length",
            8,
            ASH,
            True,
        )
        self.entry("datums", "Datums, units and measurement conditions", 13, 77, 266, 88)
        self.line(13, 88, 266, 88, 0.2, LIGHT)
        self.text(13, 98, "Hole centers and axes", 12, INK, True)
        self.text(
            78,
            98,
            "Record measured diameters. Give each normal the same outward orientation. Do not infer hidden depth.",
            8.5,
            ASH,
        )
        cols = [13, 51, 79, 107, 135, 158, 181, 204, 228, 266]
        self.box(13, 103, 253, 8, PALE)
        for x, label in zip(
            cols, ["Feature ID", "X  mm", "Y  mm", "Z  mm", "nx", "ny", "nz", "Dia. mm", "Depth / notes"]
        ):
            self.text(x + 2, 108.6, label, 8, INK, True)
        for row in range(1, 7):
            for col, name in enumerate(worksheet.COLUMNS):
                self.entry(
                    worksheet.cell(row, name),
                    f"Feature {row}, {name}",
                    cols[col],
                    102 + 9 * row,
                    cols[col + 1],
                    111 + 9 * row,
                )
        for i in range(7):
            self.line(13, 111 + i * 9, 266, 111 + i * 9, 0.17, LIGHT)
        for x in cols:
            self.line(x, 103, x, 165, 0.17, LIGHT)
        self.text(
            13,
            173,
            "Independent spacing checks, panel thickness, clip engagement, nearby wiring and required clearances",
            8,
            ASH,
            True,
        )
        self.entry("checks", "Independent checks and clearances", 13, 174, 266, 185)
        self.line(13, 185, 266, 185, 0.2, LIGHT)


def main():
    arg = argparse.ArgumentParser(description=__doc__)
    arg.add_argument("root", type=Path)
    root = arg.parse_args().root
    with pdf.open() as doc:
        Sheet(doc, 1, "Full-size contour checks", "US LETTER    /    ACTUAL SIZE    /    1:1").profiles(root)
        Sheet(doc, 2, "Interface measurements", "WORKSHEET    /    MILLIMETRES").worksheet()
        doc.set_metadata({"title": "Polestar 2 MY24 | Contour checks and interface worksheet"})
        path = root / "gauges" / "print-at-100-percent.pdf"
        doc.save(path, garbage=4, deflate=True)
    with pdf.open(path) as doc:
        if any(worksheet.fields(doc[1]).values()):
            raise ValueError("Expected 60 blank fields")
        drawings = doc[0].get_drawings()
        lengths = [obj["rect"].width / MM for obj in drawings if obj["rect"].height < 0.001]
        widths = [obj["rect"].width / MM for obj in drawings if obj["rect"].height > 25]
        if (
            len(doc) != 2
            or min(abs(n - 100) for n in lengths) > 0.001
            or sum(abs(n - 180) < 0.001 for n in widths) != 2
        ):
            raise ValueError("PDF dimensions changed")
        paths = sorted(
            [obj for obj in drawings if abs(obj["rect"].width / MM - 180) < 0.001],
            key=lambda item: item["rect"].y0,
        )
        for folder, shape in zip(("door-right", "hood-right"), paths, strict=True):
            points = np.array([tuple(p[1]) for p in shape["items"]]) / MM
            report = json.loads((root / "gauges" / folder / "profile.json").read_bytes())
            v = np.array([[r["travel_mm"], r["outermost_mm"]] for r in report["samples"]])
            v -= v.min(axis=0)
            expected = np.vstack(
                (v, [[180, v[:, 1].max() + 9], [175, v[:, 1].max() + 14], [0, v[:, 1].max() + 14]])
            )
            aligned = points - points.min(axis=0)
            if aligned.shape != expected.shape or np.max(np.abs(aligned - expected)) > 0.0001:
                raise ValueError("Paper gauge vertex mismatch " + folder)
            print(folder, len(expected), "vector positions, worst mm", np.max(np.abs(aligned - expected)))
        print("Verified both 180 mm profiles, 100 mm scale and 60 empty measurement fields.")


if __name__ == "__main__":
    main()
