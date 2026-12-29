"""One-to-one Letter cutouts and the editable interface worksheet."""

from functools import lru_cache

import manifold3d as man
import numpy as np
import pymupdf as pdf
from scipy.spatial import ConvexHull

from p2_geometry import require
from profiles import ASH, GOLD, INK, LIGHT, MM, ORANGE, PALE, WHITE, Sheet, pt
from shoulders import DoorSheet
from project_profile_model import read


class Locator:
    """Project the selected GLB triangles for the small placement diagrams."""

    def __init__(self, project):
        self.project = project

    @lru_cache(None)
    def outlines(self, component, top):
        # Rear group 312 is the concealed waist pressing. Only group 314
        # forms the exposed belt strip over the painted door.
        group = 314 if component == "door-frames-rear-door-belt-moulding-r" else None
        tri = self.project.triangles(component, group)[:, :, [0, 1 if top else 2]]
        if "-tyre-" in component:
            # A tyre silhouette needs the footprint and outer radius only.
            points = tri.reshape(-1, 2)
            shape = man.CrossSection(points[ConvexHull(points).vertices])
        else:
            # The assembled panels can be open. Union projected triangles
            # from both sides, reversing negative contours for positive fill.
            a, b, c = tri.transpose(1, 0, 2)
            u, v = b - a, c - a
            area = u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]
            tri[area < 0] = tri[area < 0, ::-1]
            shape = man.CrossSection(list(tri[area != 0]))
        contours = []
        for loop in shape.simplify(3).to_polygons():
            a, b = loop.T
            if a @ np.roll(b, -1) - b @ np.roll(a, -1) > 5000:
                contours.append(loop)
        return contours

    def draw(self, page, top, x, y, marks):
        def point(a, b):
            return x + (a if top else 4606 - a) * 0.0133, y - b * 0.0133

        def add(key, fill=PALE):
            for loop in self.outlines(key, top):
                page.poly([point(*q) for q in loop], fill, ASH, 0.12)

        for key in ("lower-front-lip", "lower-rear-valance"):
            add("cladding-" + key, LIGHT)
        for end in ("front", "rear"):
            if not top:
                key = f"{end}-wheels-{end}-tyre-r"
                add(key, ASH)
                ring, = self.outlines(key, False)
                centre = pt(*point(*((ring.min(0) + ring.max(0)) / 2)))
                for radius, fill in ((3.34, WHITE), (2.94, LIGHT), (1.18, ASH)):
                    page.p.draw_circle(centre, radius * MM, fill=fill, color=None)
                add(f"door-frames-{end}-door-sash-outer-pressing-r", LIGHT)
                add(f"side-glass-{end}-door-glass-r", LIGHT)
            add(f"panels-{end}-bumper-cover")
        for name in ("nose-header", "hood", "liftback", "roof-leading-panel", "roof-header"):
            add("panels-" + name)
        for side in "lr" if top else "r":
            for name in ("rear-quarter-and-roof-rail", "front-fender", "front-door", "rear-door"):
                add(f"panels-{name}-{side}")
        for name in ("windscreen", "plus-panoramic-glass", "heated-rear-glass"):
            add("greenhouse-" + name, LIGHT)
        if top:
            add("mirrors-housing-l")
            page.line(*point(0, 0), *point(4606, 0), 0.1, ASH)
        else:
            for key in ("lower-sill", "front-door-cladding", "rear-door-cladding",
                        "front-wheel-flare", "rear-wheel-flare"):
                add(f"cladding-{key}-r", LIGHT)
            for key in ("headlights-headlamp-cover-r", "tail-lamps-outer-tail-lamp-cover-r",
                        "door-frames-front-door-b-post-applique-r", "door-frames-rear-door-b-post-applique-r",
                        "door-frames-rear-door-quarter-applique-r", "glazing-seals-a-pillar-applique-r"):
                add(key, LIGHT)
            for end in ("front", "rear"):
                add(f"door-frames-{end}-door-belt-moulding-r", ASH)
        add("mirrors-housing-r")
        for report in marks:
            a, b = [point(report["station_mm"], report[k]) for k in ("start_mm", "end_mm")]
            page.line(*a, *b, 1.05, GOLD)
            for dot in (a, b):
                page.p.draw_circle(pt(*dot), 0.62 * MM, fill=ORANGE, color=None)


def lower(doc, scene, root, reports):
    page = Sheet(doc, 1, "Full-size contour checks", "US LETTER    /    ACTUAL SIZE    /    1:1")
    page.text(13, 40, "Print at 100% on US Letter. Turn off scaling and check the 100 mm line with a ruler.", 10)
    page.text(13, 46, "Cut the fine outlines. Face the curved edges toward the panel. Protect the finish and avoid forcing the card.", 9, ASH)
    page.text(13, 56, "A    /    Right front door", 11, INK, True)
    scene.draw(page, False, 13, 81, [reports["door-right"]])
    page.text(13, 88, "1,040 mm behind the front axle", 8.5, INK, True)
    page.text(13, 93, "465 to 645 mm above model ground.", 8.5, ASH)
    page.text(13, 98, "Hold vertically with the bevel up.", 8.5, ASH)
    page.gauge(root, "door-right", False, 55)
    page.line(13, 105, 266, 105, 0.22, LIGHT)
    page.text(13, 114, "B    /    Right side of hood", 11, INK, True)
    scene.draw(page, True, 13, 131.7, [reports["hood-right"]])
    page.text(13, 151, "Directly above the front axle", 8.5, INK, True)
    page.text(13, 156, "400 to 580 mm right of the centerline.", 8.5, ASH)
    page.text(13, 161, "Bevel toward the right fender.", 8.5, ASH)
    page.gauge(root, "hood-right", True, 115)
    page.line(13, 168, 266, 168, 0.22, LIGHT)
    page.text(13, 177, "Scale check", 10, INK, True)
    page.text(13, 183, "Measure between the centers of both end marks. Check the printed sheet before use.", 8.5, ASH)
    page.line(165, 183, 265, 183, 0.18)
    for x in (165, 265):
        page.line(x, 180.5, x, 185.5, 0.2)
    page.text(215, 180, "100 mm", 9, GOLD, True, "center")
    Sheet(doc, 2, "Interface measurements", "WORKSHEET    /    MILLIMETRES").worksheet()
    # Give the 60 annotations stable names. Leave the editable field names,
    # parent links and blank values from the shared worksheet untouched.
    page = doc[1]
    for widget in page.widgets():
        doc.xref_set_key(widget.xref, "NM", pdf.get_pdf_str("P2-" + widget.field_name))


def strip(page, report, front):
    # Nest the wider profiles by rotating the front cutout 180 degrees.
    # No scaling or reflection. Both arrows point at their high-Z ends.
    back, base, sign = (99, 18, -1) if front else (266, 198, 1)
    station, low, high = (int(report[k]) for k in ("station_mm", "start_mm", "end_mm"))
    travel, depth = np.array([(s["travel_mm"], s["outermost_mm"]) for s in report["samples"]]).T
    width = depth.max() - depth + 14
    contour = list(zip(back - sign * width, base - sign * (travel - low)))
    page.poly(contour + [(back - sign * 5, base - sign * 180), (back, base - sign * 175), (back, base)],
              None, INK, 0.16)
    for i in range(0, 180, 10):
        y = base - sign * i
        page.line(back - sign * 1.4, y, back - sign * (4.7 if i % 50 == 0 else 3.0), y, 0.14, ASH)

    def label(distance, text, size, col, bold=True):
        page.p.insert_text(pt(back - sign * 6.5, base - sign * distance), text, fontsize=size, color=col,
                           fontname="hebo" if bold else "helv", rotate=270 if front else 90)

    tag = "FRONT" if front else "REAR"
    label(5, f"RIGHT   /   {tag}   /   X {station} mm", 10, INK)
    label(76, f"Z {low} - {high} mm    /    180 mm", 8.5, ASH, False)
    label(156, "UP", 9, GOLD)
    page.line(back - sign * 7.5, base - sign * 163, back - sign * 7.5, base - sign * 172, 0.4, GOLD)
    page.poly([(back - sign * x, base - sign * y) for x, y in [(7.5, 174), (9, 170), (6, 170)]],
              GOLD, GOLD, 0.1)
    page.text(back - sign * 28, base - sign * 163 + 3, tag[0], 23, GOLD, True, "center")
    return np.array(contour)


def creases(doc, scene, reports):
    page = DoorSheet(doc)
    page.box(13, 15, 3.6, 3.6, ORANGE)
    page.text(19.4, 18, "POLESTAR 2    /    MY24    /    PPP", 8, INK, True)
    page.text(13, 31, "Door creases", 21, INK, True)
    page.text(13, 38, "RIGHT SIDE     /     ACTUAL SIZE     /     mm", 8, GOLD, True)
    page.line(13, 44, 78, 44, 0.29, INK)
    marks = [reports[k] for k in ("front-crease", "rear-crease")]
    scene.draw(page, False, 14, 74, marks)
    for i, (tag, report) in enumerate(zip(("FRONT", "REAR"), marks)):
        x, lo, hi = (int(report[k]) for k in ("station_mm", "start_mm", "end_mm"))
        cx = 14 + (4606 - x) * 0.0133
        page.line(cx, 51, cx, 59, 0.18, GOLD)
        page.text(cx, 50, tag[0], 8, GOLD, True, "center")
        y = 85 + 21 * i
        page.text(13, y, f"{tag}   /   X {x}", 10, INK, True)
        page.text(13, y + 5.3, ("1,200 mm behind the front axle", "605 mm ahead of the rear axle")[i], 8.8, ASH)
        page.text(13, y + 10.4, f"Z {lo} to {hi} mm above model ground", 8.5, ASH)
    page.line(13, 123, 78, 123, 0.22, LIGHT)
    page.text(13, 133, "Check before cutting", 12, INK, True)
    for j, s in enumerate((
        "Print on US Letter at 100%. Disable fit.",
        "Measure both bars. Cut the fine outlines.",
        "Rotate F 180 degrees. Both arrows go up.",
        "Face the curves toward the paint. Hold",
        "clean card lightly and avoid sliding it.",
    )):
        page.text(13, 140 + j * 5.05, s, 8.65, ASH)
    page.text(13, 170, "Ride height and finish affect the readings.", 8.45, ASH)
    page.text(13, 175, "Trial contours only. Verify on your car.", 8.45, ASH, True)
    page.line(13, 192, 63, 192, 0.34, INK)
    page.text(38, 188, "50 mm", 8, INK, True, "center")
    for x in (13, 63):
        page.line(x, 190, x, 194, 0.3, INK)
    page.line(89, 98, 89, 198, 0.34, INK)
    page.vertical(86, 153, "100 mm", 8, INK, True)
    for y in (98, 198):
        page.line(87, y, 91, y, 0.3, INK)
    a, b = strip(page, marks[0], True), strip(page, marks[1], False)[::-1]
    y = np.union1d(a[:, 1], b[:, 1])
    require(np.min(np.interp(y, b[:, 1], b[:, 0]) - np.interp(y, a[:, 1], a[:, 0])) > 5, "Strips overlap")


def paper(project, root):
    scene = Locator(project)
    folder = root / "gauges"
    reports = {p.parent.name: read(p) for p in folder.glob("*/profile.json")}
    for file, title in (("print-at-100-percent", "Contour checks and interface worksheet"),
                        ("door-creases", "Upper door contour checks")):
        with pdf.open() as doc:
            if file == "door-creases":
                creases(doc, scene, reports)
            else:
                lower(doc, scene, root, reports)
            doc.set_metadata({"title": "Polestar 2 MY24 | " + title, "subject": "Project exterior | 1:1 | mm"})
            doc.save(folder / (file + ".pdf"), garbage=4, deflate=True, no_new_id=True)
