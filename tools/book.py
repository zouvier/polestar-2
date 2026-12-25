"""Make and verify the A3 reference booklet from one generated stock build.

Usage: python tools/book.py <model-directory> [--out PDF] [--preview DIRECTORY]
Requires the completed cargo check. Only vector geometry enters the PDF.
"""

import argparse
import json
import math
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

import ezdxf
import pymupdf as fitz
from pypdf import PdfReader
from reportlab.lib import colors
from reportlab.lib.units import mm
from reportlab.pdfgen import canvas

INK = "#1B2B35"
DARK = "#334952"
LIGHT = "#D9E1E4"
TEXT = "#4B616D"
OCHRE = "#B65200"
GOLD = "#E48613"
WARM = "#FFE5BD"
PETROL = "#24617A"
ICE = "#C0DFE7"
PAPER = "#FFFFFF"
WIDTH, HEIGHT = 420, 297
PHONE = "references/phone"


def read(path):
    return json.loads(path.read_text())


def require(ok, msg):
    if not ok:
        raise ValueError(msg)


def mmrect(box):
    return fitz.Rect(*(x * mm for x in box))


def curves(dxf):
    doc = ezdxf.readfile(dxf)
    require(doc.units == 4 and not doc.audit().has_errors, dxf)
    for e in doc.modelspace():
        require(e.dxftype() == "LWPOLYLINE" and e.closed, e)
        yield e.dxf.layer, e.get_points("xy")


class Drawing:
    def __init__(self, filename):
        self.pdf = canvas.Canvas(
            str(filename), pagesize=(WIDTH * mm, HEIGHT * mm), pageCompression=1, invariant=True
        )
        self.pdf.setTitle("Polestar 2 MY24 PPP | Movement and fit studies")

    def label(self, x, y, s, pt=10, color=INK, bold=False, align="left", rotate=0):
        p = self.pdf
        f = "Helvetica-Bold" if bold else "Helvetica"
        w = p.stringWidth(s, f, pt) / mm
        x0 = {"left": 0, "right": -w, "center": -w / 2}[align]
        if not rotate:
            require(4 < x + x0 and x + x0 + w < WIDTH - 4 and 4 < y < HEIGHT - 4, s)
        p.saveState()
        p.translate(x * mm, (HEIGHT - y) * mm)
        p.rotate(rotate)
        p.setFillColor(colors.HexColor(color))
        p.setFont(f, pt)
        p.drawString(x0 * mm, 0, s)
        p.restoreState()

    def lines(self, x, y, lines, pt=10, leading=5, col=TEXT):
        for i, s in enumerate(lines):
            self.label(x, y + i * leading, s, pt, col)

    def path(self, pts, ink=INK, width=0.27, fill=None, closed=True, dash=(), alpha=1):
        p = self.pdf
        p.saveState()
        p.setStrokeColor(colors.HexColor(ink))
        p.setStrokeAlpha(alpha)
        if fill:
            p.setFillColor(colors.HexColor(fill))
            p.setFillAlpha(alpha)
        p.setLineJoin(1)
        p.setLineCap(1)
        p.setLineWidth(width * mm)
        p.setDash([d * mm for d in dash])
        poly = p.beginPath()
        for i, (x, y) in enumerate(pts):
            require(1 < x < 419 and 1 < y < 296, (x, y))
            (poly.moveTo if not i else poly.lineTo)(x * mm, (HEIGHT - y) * mm)
        if closed:
            poly.close()
        p.drawPath(poly, stroke=1, fill=int(bool(fill)))
        p.restoreState()

    def line(self, a, b, col=INK, w=0.23, dash=()):
        self.path([a, b], col, w, closed=False, dash=dash)

    def rule(self, y, a=18, b=402, c=LIGHT):
        self.line((a, y), (b, y), c, 0.25)

    def dot(self, x, y, c=OCHRE, r=1.3):
        p = self.pdf
        p.saveState()
        p.setFillColor(colors.HexColor(c))
        p.setStrokeColor(colors.HexColor(PAPER))
        p.setLineWidth(0.26 * mm)
        p.circle(x * mm, (HEIGHT - y) * mm, r * mm, stroke=1, fill=1)
        p.restoreState()

    def tag(self, x, y, k, s):
        self.label(x, y, k, 10, OCHRE, True)
        self.line((x + 5, y - 1.3), (x + 10, y - 1.3), GOLD, 0.68)
        self.label(x + 14, y, s, 10, TEXT, True)

    def top(self, title, subtitle, number, scale):
        self.line((18, 15), (26, 15), GOLD, 0.87)
        self.label(
            30,
            16,
            "POLESTAR 2    /    MY 2024    /    LONG RANGE DUAL MOTOR    /    PILOT + PLUS + PERFORMANCE",
            9.3,
            TEXT,
            True,
        )
        self.label(402, 16, f"P2    /    {number:02}", 9.4, TEXT, True, "right")
        self.label(18, 29.6, title, 25, INK, True)
        self.label(402, 29, subtitle + "     /     " + scale, 12, OCHRE, False, "right")
        self.rule(35, c=INK)
        self.rule(271, c=INK)
        self.label(18, 279, "MODEL GEOMETRY", 9.5, TEXT, True)
        self.label(
            18,
            285,
            "Use the matching digital files for CAD. Verify every mating surface on your vehicle.",
            9.3,
            TEXT,
        )
        self.label(402, 279, "A3    /    ACTUAL SIZE", 9.5, TEXT, True, "right")
        self.label(402, 285, "Check the 100 mm line after printing.", 9.3, TEXT, False, "right")
        self.line((210, 281), (310, 281), INK, 0.24)
        for i in range(11):
            x = 210 + 10 * i
            self.line((x, 281), (x, 281 - (2.8 if i % 5 == 0 else 1.3)), INK, 0.24)
        for i in [0, 50, 100]:
            self.label(210 + i, 286, str(i), 8, TEXT, align="center")

    def dimension(self, a, b, offset, caption, vertical=False):
        i = int(vertical)
        j = 1 - i
        lo, hi = sorted((a[i], b[i]))

        def q(u, v):
            return (v, u) if i else (u, v)

        for p in (a, b):
            self.line(p, q(p[i], offset + (1.3 if offset > p[j] else -1.3)), "#B3C3CA", 0.19)
            self.line(q(p[i] - 0.95, offset + 0.95), q(p[i] + 0.95, offset - 0.95), OCHRE, 0.34)
        mid = (lo + hi) * 0.5
        d = self.pdf.stringWidth(caption, "Helvetica-Bold", 9.5) / mm * 0.5 + 1.7
        require(mid - d > lo, caption)
        for u, v in ((lo, mid - d), (mid + d, hi)):
            self.line(q(u, offset), q(v, offset), OCHRE, 0.24)
        self.label(
            *q(mid, offset + (1.05 if not i else -1.05)), caption, 9.5, OCHRE, True, "center", 90 if i else 0
        )

    def row(self, x, y, w, name, value, emph=False):
        self.rule(y - 6.7, x, x + w)
        self.label(x, y, name, 10, TEXT)
        self.label(x + w, y, value, 10.8, OCHRE if emph else INK, True, "right")


def movement(draw, root):
    data = read(root / "references/openings/index.json")
    require(data["fit_verified"] is False and data["nominal"]["length"] == 4606, "Unexpected projection")
    motion = data["openings"]
    draw.top("Opening travel", "Illustrative sweeps in mm", 3, "1:25")
    draw.tag(18, 45, "A", "DOORS    /    PLAN")
    draw.tag(18, 171, "B", "HOOD AND LIFTBACK")
    # Match the two isolated vehicle SVG groups. The paper positions
    # of both orthographic projections are in millimeters.
    x0, y0, ground = 27, 116, 264

    def plan(x, y):
        return x0 + x / 25, y0 + y / 25

    def side(x, z):
        return x0 + x / 25, ground - z / 25

    for key in ["front-door-l", "front-door-r", "rear-door-l", "rear-door-r", "hood", "liftback"]:
        item = motion[key]
        xy = plan if item["plane"] == "XY" else side
        draw.path([xy(*v) for v in item["envelope"]], GOLD, 0.27, WARM, alpha=0.52)
        for g in item["guides"]:
            closed = g["layer"] == "CLOSED"
            end = g["layer"] == "OPEN"
            draw.path(
                [xy(*v) for v in g["outline"]],
                OCHRE if end else TEXT if closed else GOLD,
                0.39 if end else 0.21,
                WARM if end else None,
                alpha=1 if end else 0.70 if closed else 0.53,
            )
        q = item["outboard"] if xy == plan else item["highest"]
        j = 1 if xy == plan else 2
        draw.dot(*xy(q["point_mm"][0], q["point_mm"][j]))
    draw.line(side(-100, 0), side(4930, 0), TEXT, 0.25)
    draw.line(plan(-100, 0), plan(4760, 0), TEXT, 0.22, (4, 1.5, 1, 1.5))
    rear = motion["liftback"]["rearward"]
    draw.dot(*side(rear["point_mm"][0], rear["point_mm"][2]))
    draw.dimension(
        side(0, 0),
        side(0, motion["hood"]["highest"]["mm"]),
        21,
        f"{motion['hood']['highest']['mm']:,.0f}",
        True,
    )
    draw.dimension(
        side(4766, 0),
        side(4766, motion["liftback"]["highest"]["mm"]),
        224,
        f"{motion['liftback']['highest']['mm']:,.0f}",
        True,
    )
    draw.tag(245, 49, "C", "SIDE REACH    /    FROM VEHICLE CENTERLINE")
    draw.lines(
        245,
        59,
        [
            "The shading combines projected outlines over the sampled motion.",
            "Gold outlines show the final pose. Dots mark the extreme points.",
        ],
    )
    for i, (key, title) in enumerate([("front-door-l", "Front doors"), ("rear-door-l", "Rear doors")]):
        a = motion[key]
        draw.row(
            245,
            80 + 11 * i,
            157,
            title + f" at {a['limit_deg']:.0f}°",
            f"{a['outboard']['mm']:,.1f} mm",
            True,
        )
    draw.row(245, 102, 157, "Body half-width", f"{data['nominal']['width'] / 2:,.1f} mm")
    draw.row(245, 113, 157, "Mirror half-span, deployed", f"{data['nominal']['mirror_span'] / 2:,.1f} mm")
    draw.lines(
        245,
        126,
        [
            "Reach includes the moving parts of each door. The hinge axes,",
            "hard stops and motion of the check straps remain estimates.",
            "Keep additional space for the person using the door.",
        ],
    )
    draw.tag(245, 155, "D", "OVERHEAD AND REAR REACH")
    for i, (key, title) in enumerate([("hood", "Hood"), ("liftback", "Liftback")]):
        a = motion[key]
        draw.row(
            245,
            170 + 11 * i,
            157,
            title + f" high point at {a['limit_deg']:.0f}°",
            f"{a['highest']['mm']:,.1f} mm",
            True,
        )
    draw.row(
        245,
        192,
        157,
        "Farthest reach behind bumper",
        f"{rear['mm'] - data['nominal']['length']:.1f} mm",
        True,
    )
    draw.row(245, 203, 157, "Angle at farthest reach", f"{rear['degrees']:.1f}°")
    draw.lines(
        245,
        215,
        [
            "The liftback projects farthest behind the bumper partway through",
            "its travel. Check the complete arc near a wall or garage door.",
            "A projected outline cannot determine three-dimensional clearance.",
        ],
    )
    draw.rule(241, 245, 402)
    draw.label(245, 249, "MATCHING FILES", 9.4, TEXT, True)
    draw.lines(
        245,
        256,
        [
            "references/openings/    ·    Six full-scale DXFs and sampled extrema",
            "reports/motion.json    ·    Installed tracks and modeled joints",
        ],
        9.3,
    )
    draw.pdf.showPage()
    return {
        "plan": (x0 - 9 / 25, y0 - 1010 / 25, x0 + 4615 / 25, y0 + 1010 / 25),
        "left": (x0 - 9 / 25, ground - 1500 / 25, x0 + 4615 / 25, ground + 8 / 25),
    }


def loadspace(draw, root):
    report = read(root / "reports/cargo-check.json")
    require(report["fit_verified"] is False, "The cargo sections are estimates")
    data = root / "references/cargo"
    sections = read(data / "index.json")["sections"]
    spans = report["clearance_rays"]
    (lip,) = [t for t in report["seat_load_surfaces"] if t["side"] == "r"]
    number = lambda k: f"{spans[k]['span_mm']:,.1f} mm"
    draw.top("Cargo floor and folded seat", "Carpet and trim sections in mm", 4, "Scales as shown")
    draw.tag(18, 45, "A", f"PLAN    /    Z = {sections['floor']['station_mm']:.2f}    /    1:8")
    draw.tag(196, 45, "B", f"RIGHT SEAT    /    Y = +{sections['folded']['station_mm']:.0f}    /    1:10")

    def xy(x, y):
        return 21 + (x - 3185) / 8, 142 + y / 8

    def xz(x, z):
        return 196 + (x - 2440) / 10, 56 + (1260 - z) / 10

    def col(k):
        if k in ("cargo-grocery-divider", "cargo-load-floor"):
            return ICE
        if k.startswith("backrest-") or "carpet-lip" in k:
            return WARM
        if k.startswith("cargo-side-") or "tub" in k:
            return "#9AACB5"
        if "insert" in k or "strap" in k:
            return PAPER
        return LIGHT

    def outline(k, poly, view, ghost):
        path = [view(x, y) for x, y in poly]
        if ghost:
            if k.startswith("backrest-") and ("restraint" in k or "carrier" in k or "-pad-" in k):
                draw.path(path, "#728B97", 0.22, dash=(1.7, 0.9))
            return
        fill = col(k)
        draw.path(path, OCHRE if fill == WARM else DARK, 0.22, fill)

    for key, view, ghost in (("floor", xy, False), ("stowed", xz, True), ("folded", xz, False)):
        paths = list(curves(data / sections[key]["file"]))

        # Large shell contours go below their inserts and secondary cut loops.
        def area(path):
            v = path[1]
            return abs(sum(x * z - y * w for (x, y), (w, z) in zip(v, v[1:] + v[:1])))

        for layer, pts in sorted(paths, key=area, reverse=True):
            outline(layer, pts, view, ghost)
    (a, b, _), (u, v, z) = report["floor_bounds_mm"]
    draw.dimension(xy(a, b), xy(u, b), 51, f"{u - a:,.0f}")
    draw.dimension(xy(u, b), xy(u, v), 182, f"{v - b:,.0f}", True)
    for key in ("liner", "pockets"):
        hits = spans[key]["surfaces"]
        p, q = [xy(*h["hit_mm"][:2]) for h in hits]
        # Show these at the correct X station. The actual ray height is 669.
        draw.line(p, q, PETROL, 0.25, (2, 1))
        draw.dot(*p, PETROL, 0.9)
        draw.dot(*q, PETROL, 0.9)
        x, y = p
        y = (p[1] + q[1]) / 2
        draw.path(
            [(x - 3.4, y - 9), (x + 3.4, y - 9), (x + 3.4, y + 9), (x - 3.4, y + 9)], PAPER, 0.15, PAPER
        )
        draw.label(x + 1, y, f"{spans[key]['span_mm']:,.0f}", 10, PETROL, True, "center", 90)
    reach = lip["length_mm"]
    edge = (u - reach, z + lip["height_mm"])
    draw.dot(*xz(*edge))
    draw.dot(*xz(u, z))
    draw.dimension(xz(*edge), xz(u, z), 162, f"{reach:,.0f}")
    draw.label(197, 78, "Dashed outline", 9.5, TEXT)
    draw.label(197, 83, "Upright seat", 9.5, TEXT)
    draw.label(327, 84, "Solid outline", 9.5, OCHRE)
    draw.label(327, 89, "Folded seat", 9.5, OCHRE)
    draw.label(18, 239, "WIDTH BETWEEN LINERS", 9.4, PETROL, True)
    draw.lines(
        18,
        246,
        [
            "Blue dimensions are taken above the section at Z = 669 mm.",
            "The pocket net reduces the clear width at X = 4,030 and Z = 732.",
            "Use the DXF for local contours. Verify the sill and hatch aperture.",
        ],
        9.5,
    )
    draw.tag(196, 179, "C", "DEPTH AND HEADROOM")
    for i, (title, value) in enumerate(
        [
            ("Height of leading edge above rear floor", f"{lip['height_mm']:.1f} mm"),
            ("Seat to glass at X = 2,615 on centerline", number("back_2615_0")),
            ("Seat to glass at X = 2,615 and Y = +323", number("back_2615_323")),
            ("Floor to parcel shelf on centerline", number("shelf")),
            ("Floor to underside of shelf insert", number("shelf_insert")),
            ("Usable width at pocket net", number("net")),
        ]
    ):
        draw.row(196, 192 + i * 9.6, 204, title, value, i in (0, 2, 4))
    draw.lines(
        196,
        252,
        [
            "These are distances between specific surfaces in the digital model.",
            "The raised backrest shortens the usable span for a rigid, level insert.",
        ],
        9.5,
    )
    draw.pdf.showPage()


def charging(draw, root):
    import trimesh

    draw.top("Phone ledge and charging mat", "Left-hand drive    /    longitudinal sections in mm", 5, "1:1")
    draw.line((210, 42), (210, 264), LIGHT, 0.25)
    parts = root / "parts/stl/centre-console"
    for i, name in enumerate(("", "large")):
        folder = root / PHONE / name
        meta = read(folder / "path.json")
        true_pass = meta["complete_in_model"]
        require(meta["fit_verified"] is False and true_pass == (i == 0), "Unexpected block result")
        slide = meta["moves"][1]
        hot = slide["critical_pair"]
        point = hot["on_candidate_mm"]
        y = point[1]
        column = 18 + i * 202
        hotpaths = dict(curves(folder / "slide.dxf"))
        block = hotpaths["test-block"]
        # Translate the two profiles independently, keeping millimetres 1:1.
        centre_x = (min(x for x, _ in block) + max(x for x, _ in block)) / 2
        top_z = max(z for _, z in block)
        def transform(x, z):
            p = (column + 91 + x - centre_x, 52 + top_z - z)
            require(column < p[0] < column + 182 and 49 < p[1] < 184, (name, p))
            return p
        L, W, H = meta["size_mm"]
        angle = meta["pitch_down_deg"]
        require(meta["corner_mm"] == (9.0,11.5)[i],"Unexpected corner radius")
        draw.tag(column, 45, "AB"[i], f"{L:.0f} × {W:.0f} × {H:g}     /     Y = {y:.3f}")
        draw.label(column + 182, 45, "DASH TO LEFT", 9.5, TEXT, True, "right")
        installed = [
            "charging-shelf-support",
            "charging-module-enclosure",
            "charging-module-backplate",
            "charging-module-lid",
            "charging-module-bezel",
            "charging-module-header",
            "charging-module-keyway",
            "charging-mat",
            "phone-ledge",
            "phone-outline",
            "phone-symbol",
        ]
        for item in installed:
            mesh = trimesh.load_mesh(parts / ("centre-console-" + item + ".stl"))
            require(mesh.is_volume, item)
            section = mesh.section([0, 1, 0], [0, y, 0])
            if not section:
                continue
            for line in section.discrete:
                require(math.dist(line[0], line[-1]) < 0.0001, item)
                draw.path(
                    [transform(x, z) for x, _, z in line],
                    DARK,
                    0.17,
                    ICE
                    if item in ("phone-ledge", "charging-mat")
                    else TEXT
                    if item.startswith("phone-")
                    else LIGHT,
                )
        require("test-block" in hotpaths and hot["component_id"] in hotpaths, name)
        draw.path([transform(x, z) for x, z in hotpaths["test-block"]], OCHRE, 0.32, WARM)
        draw.dot(*transform(point[0], point[2]), OCHRE, 1.25)
        direction = meta["forward"]
        radians = math.radians(angle)
        require(abs(direction[0] + math.cos(radians)) < 1e-6 and direction[2] < 0, "Forward must slope down")
        anchor = (column + 63, 89)
        dx, dz = direction[0], -direction[2]
        q = lambda t, h=0: (anchor[0] + dx * t - h * dz, anchor[1] + dz * t + h * dx)
        draw.line(q(-36), q(36), OCHRE, 0.36)
        draw.path([q(36), q(31, -1.2), q(31, 1.2)], OCHRE, 0.16, OCHRE)
        draw.label(column + 59, 83, f"{angle:g}° down toward dash", 9.5, OCHRE, True, "center", angle)
        draw.label(
            column + 182,
            191,
            "Detail at the closest point" if true_pass else "Detail at first contact",
            9.3,
            TEXT,
            align="right",
        )
        draw.label(
            column,
            191,
            "CLEAR IN MODEL" if true_pass else "STOP AT CONTACT",
            12.8,
            PETROL if true_pass else OCHRE,
            True,
        )
        d = hot["distance_along_path_mm"]
        gap = hot["minimum_material_gap_mm"]
        rows = [
            ("Distance requested along mat", f"{math.dist(*meta['path_mm'][1:]):.1f} mm"),
            (
                "Travel completed" if true_pass else "Travel before contact",
                f"{math.hypot(*slide['travel_mm']) if true_pass else d:.2f} mm",
            ),
            ("Smallest gap" if true_pass else "Gap at first contact", f"{gap:.3f} mm"),
            ("Nearby part" if true_pass else "First contact", hot["component"]),
        ]
        for n, (key, value) in enumerate(rows):
            draw.row(column, 203 + n * 10, 182, key, value, n == 2 - i)
        if true_pass:
            draw.lines(
                column,
                248,
                [
                    "The smaller block clears the modeled pad through its full slide.",
                    "The dot marks the limiting point above the raised phone symbol.",
                    "This margin could disappear with a case or a camera bump.",
                    "The test does not predict wireless charging performance.",
                ],
            )
        else:
            draw.lines(
                column,
                248,
                [
                    "The larger block encounters the rim shortly after it starts sliding.",
                    "The drawing stops at that first contact. Further travel was blocked.",
                    "Corner radii are 9 mm for A and 11.5 mm for B. Check the gauges",
                    "against your phone and the actual mat before designing a holder.",
                ],
            )
    draw.pdf.showPage()


def verify(filename, stock, preview=None):
    labels = [
        "Long range Dual motor",
        "Outer panels",
        "Opening travel",
        "Cargo floor and folded seat",
        "Phone ledge and charging mat",
    ]
    expected = ("1:20", "1:15", "1:25", "1:10", "1:1")
    test = PdfReader(str(filename), strict=True)
    require(len(test.pages) == len(labels) and stock in test.metadata.subject, "Book identity")
    if preview:
        preview.mkdir(parents=True, exist_ok=True)
    with fitz.open(filename) as doc:
        for i, p in enumerate(doc):
            direct = " ".join(p.get_text().split())
            alt = " ".join(test.pages[i].extract_text().split())
            require(labels[i] in direct and labels[i] in alt, (i, direct[:230], alt[:230]))
            require(expected[i] in direct and not p.get_images(), (i, expected[i], direct[-290:]))
            require(
                abs(p.rect.width - WIDTH * mm) < 0.01 and abs(p.rect.height - HEIGHT * mm) < 0.01,
                "A3 mismatch",
            )
            if i >= 2:
                # Locate the actual calibration line in PDF coordinates.
                ok = False
                for path in p.get_drawings():
                    for item in path["items"]:
                        if item[0] != "l":
                            continue
                        kind, a, b = item
                        if (
                            kind == "l"
                            and max(
                                abs(a.x / mm - 210),
                                abs(a.y / mm - 281),
                                abs(b.x / mm - 310),
                                abs(b.y / mm - 281),
                            )
                            < 0.001
                        ):
                            ok = True
                            break
                    if ok:
                        break
                require(ok, (i, "100 mm calibration line"))
            if preview:
                p.get_pixmap(dpi=100, alpha=False).save(preview / f"p{i + 1}.png")
    print(f"Verified {len(labels)} vector A3 sheets for {stock} at {filename}")


def build(root, out, preview, verify_only):
    import p2_geometry as geo

    stock = geo.sha256(root / "vehicle.glb")
    require(read(root / "reports/cargo-check.json")["vehicle_sha256"] == stock, "Stale cargo report")
    if verify_only:
        verify(out, stock, preview)
        return
    out.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=out.parent) as tmp:
        folder = Path(tmp)
        drawings = folder / "overlays.pdf"
        pen = Drawing(drawings)
        layers = movement(pen, root)
        loadspace(pen, root)
        charging(pen, root)
        pen.pdf.save()
        subprocess.run(
            [
                "node",
                str(Path(__file__).resolve().parents[1] / "viewer/print-sheets.mjs"),
                str(root.resolve()),
                str(folder.resolve()),
            ],
            check=True,
        )
        with fitz.open() as doc:
            doc.set_metadata(
                {
                    "title": "Polestar 2 | MY 2024 PPP | Dimensions and movement",
                    "subject": f"Stock GLB SHA256 {stock}. Digital estimates only. Verify the physical vehicle.",
                    "author": "P2 reference project",
                }
            )

            def svg(stem, p, box):
                with fitz.open(folder / (stem + ".pdf")) as src:
                    require(len(src) == 1 and not src[0].get_images(), "Raster in drawings")
                    p.show_pdf_page(mmrect(box), src, 0, keep_proportion=False, overlay=False)

            for name, w, h in [("vehicle", 410, 410 * 1280 / 1880), ("panels", 4400 / 15, 3640 / 15)]:
                p = doc.new_page(width=WIDTH * mm, height=HEIGHT * mm)
                svg(name, p, ((WIDTH - w) / 2, (HEIGHT - h) / 2, (WIDTH + w) / 2, (HEIGHT + h) / 2))
            with fitz.open(drawings) as overlays:
                doc.insert_pdf(overlays)
            p = doc[2]
            for k, bounds in layers.items():
                svg(k, p, bounds)
            staged = folder / "booklet.pdf"
            doc.save(staged, garbage=4, deflate=True, no_new_id=True)
        verify(staged, stock, preview)
        staged.replace(out)
        print(f"Installed {out} ({out.stat().st_size:,} bytes)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    parser.add_argument("--out", type=Path)
    parser.add_argument("--preview", type=Path)
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    build(args.root, args.out or args.root / "dimensions.pdf", args.preview, args.verify_only)
