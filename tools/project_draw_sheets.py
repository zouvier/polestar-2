"""Vector sheets and the five-page A3 project booklet."""
import ctypes as ct
import math
import os
from pathlib import Path
import re
import subprocess
import xml.etree.ElementTree as ET
from xml.sax.saxutils import escape

import numpy as np
import pymupdf as fitz
from reportlab.pdfgen import canvas
from reportlab.lib.colors import HexColor
from reportlab.lib.units import mm
import shapely

import book
from project_draw_geometry import chains, intersect, read, require

K = 1880 / (410 * 20)
VIEWS = {"left": (87, 508), "front": (1560, 508), "plan": (87, 853), "rear": (1560, 1012)}
INK, QUIET, RULE, GOLD, ACCENT = "#192a33", "#4d626b", "#afc1c8", "#dd8a10", "#96530c"
# Swatch ordinals in project_draw_view.cpp. Opaque tints are a drafting
# convention. Lens covers retain the optical surfaces they protect.
SKINS = {"paint": 2, "glass": 5, "roof": 6, "cladding": 7, "seal": 9, "sensor": 9,
         "black": 9, "gloss": 9, "chrome": 11, "drl": 13, "red": 14, "tailLens": 15,
         "smoked": 15, "lampBlack": 16, "atlas": 16, "reverseAtlas": 16,
         "reflector": 18, "projector": 19, "lens": 19, "mirror": 20, "badge": 21,
         "baffle": 9, "grille": 1, "throat": 9, "vane": 7, "web": 7, "well": 9}
MATERIALS = {"Rubber": 8, "Textured sill": 7, "Gloss black": 9, "Weather seal": 9,
             "Forged graphite": 1, "Cast iron": 10, "Diamond cut": 11, "Swedish gold": 12,
             "Light blade": 14, "Daytime LED": 13, "Smoked lens": 15, "Satin trim": 10,
             "Mirror": 20, "Wheel liner": 9, "Performance white": 11}


def swatch(s):
    if "skin" in s.entry:
        return SKINS[s.entry["skin"]]
    if s.id == "rear-bumper-plate-insert":
        return 9
    if s.meta["class"] == "Markings":
        return 21
    if s.entry["material"] == "Magnesium" and s.meta["class"] in {"Handles", "Mirrors", "SmartZone"}:
        return 2
    return MATERIALS.get(s.entry["material"], 1)


def project(car, tmp):
    lib = tmp / "projection.so"
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++20", "-O3", "-shared", "-fPIC",
                    str(Path(__file__).with_name("project_draw_view.cpp")), "-o", str(lib)], check=True)
    api = ct.CDLL(str(lib.resolve()))
    ptr = ct.c_void_p
    api.begin_view.argtypes = [ct.c_int, ptr]
    api.begin_view.restype = ptr
    api.add_mesh.argtypes = [ptr, ptr, ptr, ptr, ct.c_size_t, ct.c_int, ct.c_bool, ct.c_uint16,
                             ptr, ptr, ct.c_int, ct.c_int]
    api.add_mesh.restype = None
    api.save_view.argtypes = [ptr, ct.c_char_p, ct.c_double, ct.c_double]
    api.save_view.restype = ct.c_bool
    api.end_view.argtypes = [ptr]
    api.end_view.restype = None
    box = np.array([car.bounds[:, 0].min(axis=0), car.bounds[:, 1].max(axis=0)])
    require(np.abs(box).max() < 5200 and np.max(box[1] - box[0]) < 5000, "View out of range")
    surfaces = []
    for s in car.surfaces:
        v, f, tone = s.vertices, s.faces, s.colour
        require(v.flags.c_contiguous and v.dtype == np.float64 and f.flags.c_contiguous and
                f.dtype == np.uint32 and (tone is None or tone.flags.c_contiguous and tone.dtype == np.uint8),
                "Invalid projection array")
        cover = s.entry.get("skin") in ("lens", "tailLens", "smoked")
        surfaces.append((v.ctypes.data, f.ctypes.data, None if tone is None else tone.ctypes.data,
                         f.size, swatch(s), cover, s.entry["node"] + 1,
                         s.field.ctypes.data if s.field is not None else None,
                         car.plate.ctypes.data if s.id == "rear-bumper-plate-insert" else None,
                         car.plate.shape[1], car.plate.shape[0]))
    surfaces.sort(key=lambda row: row[5])
    groups = {}
    for idx, (name, xy) in enumerate(VIEWS.items()):
        view = api.begin_view(idx, box.ctypes.data)
        require(view, "Failed to allocate projection")
        try:
            for surface in surfaces:
                api.add_mesh(view, *surface)
            path = tmp / (name + ".svg")
            require(api.save_view(view, os.fsencode(path), *xy), "Failed projection " + name)
            groups[name] = path.read_text()
        finally:
            api.end_view(view)
    return groups


class Sheet:
    def __init__(self, title, width=1880, height=1280, units=""):
        self.svg = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" '
                    f'width="{width}{units}" height="{height}{units}"><title>{escape(title)}</title>',
                    '<rect width="100%" height="100%" fill="#ffffff"/>',
                    '<g font-family="Helvetica Neue,Arial,sans-serif" stroke-linecap="round" stroke-linejoin="round">']

    def text(self, x, y, value, size, fill=INK, anchor="start", bold=False, rotate=False, spacing=0):
        turn = " rotate(-90)" if rotate else ""
        self.svg.append(f'<text transform="translate({x:.4f} {y:.4f}){turn}" font-size="{size}" '
                        f'fill="{fill}" font-weight="{700 if bold else 400}" text-anchor="{anchor}" '
                        f'letter-spacing="{spacing}">{escape(str(value))}</text>')

    def path(self, commands, colour=RULE, weight=1, fill="none", dash=""):
        extra = f' stroke-dasharray="{dash}"' if dash else ""
        self.svg.append(f'<path d="{commands}" fill="{fill}" fill-rule="evenodd" '
                        f'stroke="{colour}" stroke-width="{weight}"{extra}/>')

    def line(self, x, y, u, v, colour=RULE, weight=1, dash=""):
        self.path(f"M{x:.4f} {y:.4f}L{u:.4f} {v:.4f}", colour, weight, dash=dash)

    def dot(self, x, y, radius):
        self.svg.append(f'<circle cx="{x:.4f}" cy="{y:.4f}" r="{radius}" fill="{GOLD}" '
                        f'stroke="#ffffff" stroke-width="{radius*.35}"/>')

    def tag(self, x, y, tag, title, size=17):
        self.text(x, y, tag, size, ACCENT, bold=True)
        self.line(x+1.3*size, y-.34*size, x+2.65*size, y-.34*size, GOLD, size*.18)
        self.text(x+3.4*size, y, title, size, QUIET, bold=True, spacing=size*.052)

    def bar(self, x, y, width, size):
        for j in range(4):
            fill = INK if j % 2 == 0 else "#ffffff"
            self.svg.append(f'<rect x="{x+j*width/4:.6f}" y="{y}" width="{width/4:.6f}" '
                            f'height="{size*.55}" fill="{fill}" stroke="{INK}" stroke-width="{size/19}"/>')
        for dx, label in [(0, "0"), (.5, "500"), (1, "1000 mm")]:
            self.text(x+dx*width, y-.66*size, label, size, QUIET, "end" if dx == 1 else "middle")

    def dim(self, a, b, rail, first, last, title, vertical=False, size=19):
        k = size / 19

        def line(u, v, w, z, c, weight):
            xy = (v, u, z, w) if vertical else (u, v, w, z)
            self.line(*xy, c, weight*k)

        for value, pos in [(a, first), (b, last)]:
            direction = 1 if rail > pos else -1
            if abs(pos-rail) > k*3:
                line(value, pos+direction*k*3, value, rail+direction*k*6, "#869ba3", .95)
            line(value-3.5*k, rail+5*k, value+3.5*k, rail-5*k, ACCENT, 1.85)
        mid = (a+b)/2
        gap = size*(.30*len(title)+.38)
        if gap+4*k < (b-a)/2:
            line(a, rail, mid-gap, rail, ACCENT, 1.25)
            line(mid+gap, rail, b, rail, ACCENT, 1.25)
        xy = (rail+size*.34, mid) if vertical else (mid, rail+size*.34)
        self.text(*xy, title, size, ACCENT, "middle", True, vertical)

    def write(self, path):
        with path.open("x", encoding="utf-8") as stream:
            stream.write("\n".join(self.svg + ["</g></svg>\n"]))


def vehicle_sheet(report, groups, path):
    s = Sheet("Polestar 2 · MY 2024 · Project geometry and published dimensions in millimetres")
    s.line(62, 32, 100, 32, GOLD, 4)
    s.text(117, 37, "VEHICLE REFERENCE    /    MY 2024", 15, QUIET, bold=True, spacing=1.7)
    s.text(60, 91, "Polestar 2", 50, bold=True, spacing=-1.7)
    s.text(350, 88, "Long range Dual motor", 24)
    s.text(642, 88, "Pilot + Plus + Performance", 22, QUIET)
    s.text(1818, 37, "P2    /    01", 16, QUIET, "end", True, spacing=1.5)
    s.text(1110, 37, "1:20 at 410 mm image width", 15, QUIET)
    s.bar(1110, 78, 1000*K, 15)
    s.text(1818, 88, "Model dimensions    /    mm", 21, ACCENT, "end", True)
    s.line(62, 113, 1818, 113, INK, 1.5)
    s.tag(62, 153, "A", "LEFT ELEVATION")
    s.tag(1304, 153, "B", "FRONT ELEVATION")
    s.line(62, 597, 1818, 597)
    s.tag(62, 624, "C", "PLAN")
    s.text(440, 624, "+X aft     /     +Y right     /     +Z up", 16, QUIET)
    s.tag(1304, 624, "D", "REAR ELEVATION")
    for group in groups.values():
        s.svg.append(group)
    checks = report["geometry_checks"]
    model = [r["result_mm"] for r in checks]
    extent = report["without_mirrors_or_wheels"]
    x0, ground = VIEWS["left"]
    mid = VIEWS["plan"][1]
    start, end = [x0 + extent[k][0]*K for k in ("min_mm", "max_mm")]
    front = start + model[4]*K
    rear = front + model[5]*K
    center = VIEWS["front"][0]
    s.line(start-12, ground, end+42, ground, QUIET, 1.1)
    s.line(start-12, mid, end+12, mid, QUIET, 1, "16 5 3 5")
    for i, q, y in [(7, front, ground), (8, rear, VIEWS["rear"][1])]:
        radius = report["hub_center_z_mm_assumed"]*K
        t = K*model[i]/2
        for color, width in [("#ffffff", 2.7), (ACCENT, 1.05)]:
            s.line(q, ground-radius-13, q, ground+4, color, width, "8 3 2 3")
            s.line(q, mid-t, q, mid+t, color, width, "10 4 2 4")
        s.dot(q, ground-radius, 4.8)
        s.dot(q, mid-t, 4.8)
        s.dot(q, mid+t, 4.8)
        s.line(center-249, y, center+249, y, QUIET, 1.2)
        s.dim(center-t, center+t, y+32, y-16, y-16, f"Track  {model[i]:.0f}")
    for a, b, i in [(start, front, 4), (front, rear, 5), (rear, end, 6)]:
        s.dim(a, b, 540, ground-1, ground-1, f"{model[i]:.1f}")
    s.dim(start, end, 575, 544, 544, f"{model[0]:.1f}")
    s.dim(ground-model[3]*K, ground, 1204, 830, end+40, f"{model[3]:.1f}", True)
    t = model[2]*K/2
    s.dim(center-t, center+t, 575, 275, 275, f"Mirrors  {model[2]:.1f}")
    s.dim(mid+extent["min_mm"][1]*K, mid+extent["max_mm"][1]*K, 1204, end, end,
          f"Body  {model[1]:.1f}", True)
    s.text(center, 1074, "US   /   LHD   /   20 in Performance", 16, QUIET, "middle", True)
    s.line(62, 1094, 1818, 1094, INK, 1.3)
    s.line(955, 1106, 955, 1195, RULE)
    columns = (62, 314, 479, 633, 810, 992, 1105, 1240, 1404, 1490, 1668)
    for x, title in zip(columns, ("DIMENSIONS   /   MM", "LENGTH", "BODY", "MIRRORS", "HEIGHT",
                                  "AXLE", "RIM   /   IN", "TYRE", "ET", "DISC   /   MM", "SHIELD *")):
        s.text(x, 1119, title, 14.5, QUIET, bold=True, spacing=.9)
    for j, axle in enumerate(("front", "rear")):
        wheel = report["wheels"][axle]
        y = 1152+j*34
        sizes = [f'{r["target_mm"]:.0f}' if not j else f'{r["result_mm"]:.1f}' for r in checks[:4]]
        cells = ["US manual" if not j else "Project model", *sizes, axle.title(),
                 f'{wheel["rim_diameter_in"]:g} × {wheel["bead_width_in"]:g}',
                 f'{wheel["section_mm"]:g}/{wheel["aspect_pct"]:g} R{wheel["rim_diameter_in"]:g}',
                 f'{wheel["offset_mm"]:g}', f'{wheel["disc_od_mm"]:g} × {wheel["disc_thickness_mm"]:g}',
                 f'{model[9+j]:.0f} mm']
        for i, (x, title) in enumerate(zip(columns, cells)):
            s.text(x, y, title, 19, ACCENT if j and i < 5 else INK, bold=i in (0, 5))
    s.line(62, 1205, 1818, 1205, INK, 1.3)
    s.text(62, 1234, "US Performance reference at curb weight plus one occupant. Model height includes the antenna. "
           "Body width excludes wheels and mirrors.", 16, QUIET)
    s.text(62, 1260, "* Shield samples at the assumed axle centres. Lower parts can sit closer to the ground. "
           "Verify dimensions and mounting surfaces on the vehicle.", 16, QUIET)
    s.text(1818, 1234, "RECONSTRUCTION", 15, ACCENT, "end", True, spacing=1)
    s.text(1818, 1260, "Fit unverified", 17, INK, "end")
    s.write(path)


# Small deterministic interpreter for the vector primitives emitted here.
# Supports no embedded assets, stylesheets, files or external references.
def render(node, box, file):
    left, top, width, height = box
    c = canvas.Canvas(str(file), pagesize=(width, height), pageCompression=1, invariant=True)
    c.translate(-left, height + top)
    c.scale(1, -1)
    c.setLineJoin(1)
    c.setLineCap(1)

    def visit(element, rule="nonzero"):
        tag = element.tag.split("}")[-1]
        a = element.attrib
        if tag == "title":
            return
        c.saveState()
        trans = a.get("transform", "")
        require(re.fullmatch(r"(translate\([-0-9.]+ [-0-9.]+\)( (rotate|scale)\([-0-9.]+\))?)?", trans), trans)
        for name, args in re.findall(r"(translate|rotate|scale)\(([^)]+)\)", trans):
            numbers = list(map(float, args.split()))
            if name == "scale":
                c.scale(numbers[0], numbers[0])
            elif name == "rotate":
                c.rotate(*numbers)
            else:
                c.translate(*numbers)
        rule = a.get("fill-rule", rule)
        if tag in ("g", "svg"):
            for child in element:
                visit(child, rule)
            c.restoreState()
            return
        fill = a.get("fill", "none")
        stroke = a.get("stroke", "none")
        if fill != "none":
            c.setFillColor(HexColor(fill))
        if stroke != "none":
            c.setStrokeColor(HexColor(stroke))
        if "stroke-width" in a:
            c.setLineWidth(float(a["stroke-width"]))
        if "stroke-dasharray" in a:
            c.setDash(list(map(float, a["stroke-dasharray"].split())))
        flags = dict(fill=int(fill != "none"), stroke=int(stroke != "none"))
        if tag == "text":
            text = " ".join(element.text.split())
            face = "Helvetica-Bold" if int(a["font-weight"]) >= 600 else "Helvetica"
            size, space = float(a["font-size"]), float(a["letter-spacing"])
            advance = c.stringWidth(text, face, size) + space*(len(text)-1)
            x = -advance*{"start": 0, "middle": .5, "end": 1}[a["text-anchor"]]
            c.scale(1, -1)
            c.setFont(face, size)
            c.drawString(x, 0, text, mode=0, charSpace=space)
        elif tag == "rect":
            if a["width"] == "100%":
                c.rect(0, 0, width, height, **flags)
            else:
                c.rect(*(float(a[k]) for k in ("x", "y", "width", "height")), **flags)
        elif tag == "circle":
            c.circle(*(float(a[k]) for k in ("cx", "cy", "r")), **flags)
        elif tag == "path":
            path = c.beginPath()
            d = a["d"]
            require(not re.search(r"[^MLZ\d. ,\-]", d), "Path syntax")
            for cmd, spec in re.findall(r"([MLZ])([^MLZ]*)", d):
                values = list(map(float, spec.replace(",", " ").split()))
                if cmd == "Z":
                    require(not values, "Malformed close")
                    path.close()
                    continue
                require(len(values) >= 2 and len(values) % 2 == 0, "Missing point")
                for i in range(0, len(values), 2):
                    draw = path.moveTo if cmd == "M" and i == 0 else path.lineTo
                    draw(*values[i:i+2])
            c.drawPath(path, fillMode=int(rule != "evenodd"), **flags)
        else:
            raise ValueError(tag)
        c.restoreState()

    visit(node)
    c.showPage()
    c.save()


def contours(surfaces, axes):
    """Union the real projected triangles. Holes and separate islands
    survive. This is not the convex travel envelope or a flattened blank.
    """
    triangles = np.vstack([s.vertices[:, axes][s.faces] for s in surfaces])
    polygons = shapely.polygons(triangles)
    outline = shapely.union_all(polygons[shapely.area(polygons) > 1.e-10], grid_size=.000001)
    parts = [p for p in shapely.get_parts(outline) if p.area > 1.e-6]
    require(parts, "Empty projected panel")
    return shapely.multipolygons(parts)


def commands(paths, close=False):
    return "".join("M" + " ".join(f"{x:.3f} {y:.3f}" for x, y in path) + ("Z" if close else "")
                   for path in paths if len(path) > 1)


def panel_sheet(car, dest):
    page = Sheet("Polestar 2 · MY 2024 · Project outer panels and transverse sections",
                 4400, 3640, "mm")
    page.line(120, 73, 220, 73, GOLD, 8)
    page.text(254, 83, "MODEL GEOMETRY    /    MY 2024", 34, QUIET, bold=True, spacing=3.8)
    page.text(115, 192, "Polestar 2", 104, bold=True, spacing=-3.2)
    page.text(725, 187, "Outer panels", 63, spacing=-1.3)
    page.bar(2100, 145, 1000, 34)
    page.text(4280, 83, "P2    /    02", 36, QUIET, "end", True, spacing=3)
    page.text(4280, 187, "Full size    /    model mm", 47, ACCENT, "end")
    page.line(120, 240, 4280, 240, INK, 3)
    page.line(2200, 296, 2200, 3400, RULE, 2)
    page.line(120, 1510, 4280, 1510, RULE, 2)

    def draw_face(surfaces, axes, offset, sign):
        poly = contours(surfaces, axes)
        # Avoid inking sub-micron slivers introduced by overlay precision.
        rings = [ring for p in poly.geoms for ring in [p.exterior, *p.interiors]
                 if shapely.Polygon(ring).area > .0001]
        page.path(commands([offset+sign*np.asarray(r.coords) for r in rings], True), INK, 4.6, "#e6eef1")
        # Grid anchored to whole hundreds in source coordinates.
        a, b, c, d = poly.bounds
        crosses = []
        for x in range(math.ceil(a/100)*100, math.ceil(c), 100):
            for y in range(math.ceil(b/100)*100, math.ceil(d), 100):
                if shapely.contains_xy(poly, x, y):
                    u, v = offset+sign*[x, y]
                    crosses.extend([[(u-7, v), (u+7, v)], [(u, v-7), (u, v+7)]])
        page.path(commands(crosses), "#90a9b2", 2.1)

    measurements = {}
    for key, name, code, station, x0, y0 in (
        ("front-door-l", "Front door · left", "A", 1810, 120, 316),
        ("rear-door-l", "Rear door · left", "B", 2860, 2310, 316),
        ("hood", "Hood", "C", 860, 120, 1590),
        ("liftback", "Liftback", "D", 4400, 2310, 1590),
    ):
        door = "door" in key
        surfaces = car.by_id["panels-" + key]
        require(all(s.entry["source"] == "project" for s in surfaces), key)
        cloud = np.vstack([s.vertices for s in surfaces])
        low, high = cloud.min(0), cloud.max(0)
        span = high-low
        center = (low+high)/2
        segments = np.vstack([intersect(s.vertices, s.faces, 0, station) for s in surfaces])
        paths = chains(segments.copy())
        cut_lo, cut_hi = segments.min((0, 1)), segments.max((0, 1))
        # Door station at Z=725, lids on the vehicle centre plane.
        j, level = (1, 725) if door else (0, 0)
        hits = [a+(b-a)*(level-a[j])/(b[j]-a[j]) for a, b in segments if (a[j] < level) != (b[j] < level)]
        witness = min(hits, key=lambda q: q[0]) if door else max(hits, key=lambda q: q[1])
        measurements[key] = dict(min_mm=low.tolist(), max_mm=high.tolist(), station_x_mm=station,
                                 section_min_yz_mm=cut_lo.tolist(), section_max_yz_mm=cut_hi.tolist(),
                                 witness_mm=[station, *witness], paths=len(paths))
        page.tag(x0, y0, code, name, 44)
        page.text(x0+1970, y0, "LEFT ELEVATION" if door else "PLAN   /   NOSE UP", 34, QUIET, "end", True)
        page.text(x0, y0+65, "     /     ".join(f"{a}  {b:.1f} to {c:.1f}" for a, b, c in zip("XYZ", low, high)),
                  33, QUIET)
        page.text(x0+1970, y0+65, f"Cut at X {station}", 34, ACCENT, "end", True)
        page.svg.append(f'<g id="p2-panel-{key}">')
        axes = [0, 2] if door else [1, 0]
        sign = np.array([1., -1. if door else 1.])
        origin = np.array([x0+(746 if door else 963), 925 if door else 2422 if key == "hood" else 2015])
        offset = origin-sign*center[axes]
        draw_face(surfaces, axes, offset, sign)
        a, b = origin-span[axes]/2
        c, d = origin+span[axes]/2
        page.dim(a, c, d+70, d, d, f"{'X' if door else 'Y'}  {c-a:.1f}", size=36)
        page.dim(b, d, a-65, a, a, f"{'Z' if door else 'X'}  {d-b:.1f}", True, 36)
        if door:
            cut_offset = np.array([x0+1655-(cut_lo[0]+cut_hi[0])/2, offset[1]])
            u = offset[0]+station
            page.line(u, b-43, u, d+22, ACCENT, 3.5, "28 9 4 9")
            page.text(u, b-60, code, 34, ACCENT, "middle", True)
            page.dot(u, offset[1]-level, 13)
            page.text(x0+1655, 445, f"{code}-{code}    /    YZ", 35, QUIET, "middle", True)
            page.text(x0+1655, 1410, f"Y span  {cut_hi[0]-cut_lo[0]:.1f}", 35, INK, "middle")
            page.text(x0+1655, 1468, f"Z 725    /    Y {witness[0]:.1f}", 33, ACCENT, "middle", True)
        else:
            cut_offset = np.array([offset[0], (3300 if key == "hood" else 3175)+(cut_lo[1]+cut_hi[1])/2])
            v = offset[1]+station
            page.line(a-24, v, c+40, v, ACCENT, 3.5, "28 9 4 9")
            page.text(c+72, v+12, code, 34, ACCENT, "middle", True)
            page.dot(offset[0], v, 13)
            if key == "liftback":
                page.text(x0+963, 2380, "REAR ELEVATION", 34, QUIET, "middle", True)
                draw_face(surfaces, [1, 2], np.array([offset[0], 2640+center[2]]), np.array([1., -1.]))
            label_y = 3219 if key == "hood" else 2950
            page.text(x0, label_y, f"{code}-{code}    /    YZ", 35, QUIET, bold=True)
            page.text(x0+1970, label_y, f"Z span  {cut_hi[1]-cut_lo[1]:.1f}", 35, INK, "end")
            page.text(x0+963, 3406, f"Y 0    /    Z {witness[1]:.1f}", 33, ACCENT, "middle", True)
        page.path(commands([cut_offset + q*[1, -1] for q in paths]), INK, 4)
        page.dot(*(cut_offset+witness*[1, -1]), 13)
        page.svg.append("</g>")
    page.line(120, 3450, 4280, 3450, INK, 3)
    page.text(120, 3524, "Painted panel groups only. Cuts look forward. Crosses mark a 100 mm grid. "
              "Gold dots match the face to its cut.", 35)
    page.text(120, 3590, "Open contours follow the model surfaces. Dimensions are rounded to 0.1 mm. "
              "Verify shape and fit on the vehicle.", 35, QUIET)
    page.text(4280, 3524, "1 SVG unit = 1 mm", 36, INK, "end")
    page.text(4280, 3590, "Check the scale bar after import.", 35, QUIET, "end")
    page.write(dest)
    return measurements


def travel(draw, output):
    data = read(output / "references/openings/index.json")
    motion = data["openings"]
    body = data["model_body_mm"]
    ext = data["model_bounds_mm"]
    draw.top("Opening travel", "Sampled projections in mm", 3, "1:25")
    draw.tag(18, 45, "A", "DOORS    /    PLAN")
    draw.tag(18, 171, "B", "HOOD AND LIFTBACK")
    x0, mid, base = 27, 115, 264

    def xy(x, y):
        return x0+x/25, mid-y/25

    def xz(x, z):
        return x0+x/25, base-z/25

    for key, item in motion.items():
        project_point = xy if item["plane"] == "XY" else xz
        draw.path([project_point(*p) for p in item["envelope"]], book.GOLD, .27, book.WARM, alpha=.48)
        for guide in item["guides"]:
            end, start = guide["layer"] == "OPEN", guide["layer"] == "CLOSED"
            draw.path([project_point(*p) for p in guide["outline"]],
                      book.OCHRE if end else book.TEXT if start else book.GOLD, .39 if end else .21,
                      book.WARM if end else None, alpha=1. if end else .7 if start else .53)
        peak = item["outboard" if project_point == xy else "highest"]["point_mm"]
        draw.dot(*project_point(peak[0], peak[1 if project_point == xy else 2]))
    draw.line(xy(-100, 0), xy(4760, 0), book.TEXT, .22, (4, 1.5, 1, 1.5))
    draw.line(xz(-100, 0), xz(4930, 0), book.TEXT, .23)
    rear = motion["liftback"]["rearward"]
    point = rear["point_mm"]
    draw.dot(*xz(point[0], point[2]))
    for key, x, rail in [("hood", -70, 20), ("liftback", 4766, 224)]:
        high = motion[key]["highest"]["mm"]
        draw.dimension(xz(x, 0), xz(x, high), rail, f"{high:,.0f}", True)
    draw.tag(245, 49, "C", "SIDE REACH    /    FROM CENTRELINE")
    draw.lines(245, 59, ["Shading covers the convex hull of all sampled positions.",
                         "Gold outlines show the final position. Dots mark the extremes."])
    for i, (key, title) in enumerate([("front-door-l", "Front left"), ("rear-door-l", "Rear left")]):
        q = motion[key]["outboard"]
        draw.row(245, 80+i*11, 157, f"{title} at {q['degrees']:g}°", f"{q['mm']:,.1f} mm", True)
    draw.row(245, 102, 157, "Model body half-width", f"{body['spans_mm'][1]/2:,.1f} mm")
    draw.row(245, 113, 157, "Model mirror half-span, deployed", f"{ext['spans_mm'][1]/2:,.1f} mm")
    draw.lines(245, 126, ["Each door includes its moving parts, window up and mirror out.",
                          "Hinges, stops and check straps are estimates. The projection",
                          "does not account for the person using the door."])
    draw.tag(245, 155, "D", "OVERHEAD AND REAR REACH")
    for i, key in enumerate(("hood", "liftback")):
        q = motion[key]["highest"]
        draw.row(245, 170+11*i, 157, f"{key.title()} high point at {q['degrees']:g}°", f"{q['mm']:,.1f} mm", True)
    draw.row(245, 192, 157, "Farthest reach behind model bumper", f"{rear['mm']-body['max_mm'][0]:.1f} mm", True)
    draw.row(245, 203, 157, "Angle at farthest reach", f"{rear['degrees']:.1f}°")
    draw.lines(245, 215, ["The liftback reaches farthest back during the opening motion.",
                          "Samples are 0.1° apart. They cannot establish clearance between",
                          "positions or predict the path of the real liftback."])
    draw.rule(241, 245, 402)
    draw.label(245, 249, "MATCHING FILES", 9.4, book.TEXT, True)
    draw.lines(245, 256, ["references/openings/    ·    Six full-scale DXFs and sampled extrema",
                          "reports/motion.json    ·    Model joints and motion tracks"], 9.3)
    draw.pdf.showPage()
    # Expand the X window past the nominal nose to include the front lip.
    return {"plan": (x0-72/25, mid-1010/25, x0+4640/25, mid+1010/25),
            "left": (x0-72/25, base-1500/25, x0+4640/25, base+20/25)}


def name_forms(doc):
    """Give placed form XObjects deterministic page-local names.

    Some PyMuPDF versions add a process-specific suffix. Rename both
    the resource dictionary keys and the matching Do operands.
    """
    for page_number, count in enumerate((1, 1, 2)):
        page = doc[page_number]
        forms = sorted((xref, name) for xref, name, parent, _ in page.get_xobjects() if parent == 0)
        require(len(forms) == count, "Unexpected placed forms")
        kind, value = doc.xref_get_key(page.xref, "Resources")
        require(kind in ("dict", "xref"), "Missing page resources")
        resource = page.xref if kind == "dict" else int(value.split()[0])
        source = doc.xref_object(resource)
        streams = {x: doc.xref_stream(x) for x in page.get_contents()}
        for index, (_, name) in enumerate(forms):
            old, new = "/" + name + " ", f"/P2Form{page_number}_{index} "
            require(source.count(old) == 1 and sum(s.count((old+"Do").encode()) for s in streams.values()) == 1,
                    "Unmatched PDF form")
            source = source.replace(old, new)
            for x in streams:
                streams[x] = streams[x].replace((old+"Do").encode(), (new+"Do").encode())
        doc.update_object(resource, source)
        for x, stream in streams.items():
            if stream != doc.xref_stream(x):
                doc.update_stream(x, stream)


def booklet(model, output, tmp, preview=None):
    stock = read(output / "reports/dimensions.json")["vehicle_sha256"]
    sheet = ET.parse(output / "dimensions.svg").getroot()
    render(sheet, (0, 0, 1880, 1280), tmp / "vehicle.pdf")
    panels = (output / "sections/closures.svg").read_text()
    for before, after in [("Full size    /    model mm", "Outer skins    /    model mm"),
                          ("1 SVG unit = 1 mm", "1:15 on A3"),
                          ("Check the scale bar after import.", "Use the DXF for CAD.")]:
        require(panels.count(before) == 1, before)
        panels = panels.replace(before, after)
    render(ET.fromstring(panels), (0, 0, 4400, 3640), tmp / "panels.pdf")
    for key, top, height in [("plan", 853-1010*K, 2020), ("left", 508-1500*K, 1520)]:
        group, = (n for n in sheet.iter() if n.get("id") == "p2-view-"+key)
        render(group, (87-72*K, top, 4712*K, height*K), tmp / (key+".pdf"))

    pen = book.Drawing(tmp / "details.pdf")
    layers = travel(pen, output)
    cargo = read(output / "reports/cargo-check.json")
    require(cargo["vehicle_sha256"] == stock, "Stale cargo report")
    pen.label(196, 264, cargo["gauge_warning"], 9.5, book.OCHRE, True)
    book.loadspace(pen, output)
    book.charging(pen, model)
    pen.pdf.save()
    path = output / "dimensions.pdf"
    with fitz.open() as doc:
        doc.set_metadata(dict(title="Polestar 2 | MY 2024 PPP | Dimensions and movement",
                              subject=f"Stock GLB SHA256 {stock}. Model estimates only. Physical fit unverified.",
                              author="P2 reference project"))

        def place(name, page, rect):
            with fitz.open(tmp / (name+".pdf")) as src:
                require(len(src) == 1 and not src[0].get_images(), "Non-vector source")
                page.show_pdf_page(book.mmrect(rect), src, 0, keep_proportion=False, overlay=False)

        for key, w, h in [("vehicle", 410, 410*1280/1880), ("panels", 4400/15, 3640/15)]:
            page = doc.new_page(width=420*mm, height=297*mm)
            place(key, page, ((420-w)/2, (297-h)/2, (420+w)/2, (297+h)/2))
        with fitz.open(tmp / "details.pdf") as details:
            doc.insert_pdf(details)
        for key, rect in layers.items():
            place(key, doc[2], rect)
        name_forms(doc)
        doc.save(path, garbage=4, deflate=True, no_new_id=True)
    book.verify(path, stock, preview)
