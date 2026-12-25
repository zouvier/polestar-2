"""Vector scatter chart generated from numerical comparisons alone."""
from html import escape


def plot(results, manifest):
    ink = "#182d36"
    muted = "#465e66"
    faint = "#d7e2e3"
    cols = ("#08665f", "#315b94", "#ae4d17")
    paper = "#f3f6f5"
    specs = manifest["test_config"]
    tests = ("15802", "14215", "14216")
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" width="1232" height="1110" viewBox="0 0 1232 1110">',
           '<title>Side profile differences from pre-test measurements</title>',
           '<desc>Columns are different test vehicles. The three rows show the change along the mid-door, '
           'the change by the window sill, and the local mid-door bow. Whiskers show pose sensitivity.</desc>',
           '<rect width="1232" height="1110" fill="#ffffff"/>',
           '<g font-family="Arial, Helvetica, sans-serif">']

    def label(x, y, body, size=15, color=ink, bold=False, align="start"):
        svg.append(f'<text x="{x}" y="{y}" font-size="{size}" fill="{color}" '
                   f'font-weight="{700 if bold else 400}" text-anchor="{align}">{escape(str(body))}</text>')

    def line(x, y, a, b, stroke=faint, width=1):
        svg.append(f'<path d="M{x:.1f} {y:.1f} L{a:.1f} {b:.1f}" stroke="{stroke}" stroke-width="{width}"/>')

    def dot(x, y, color, filled):
        inside = color if filled else "white"
        svg.append(f'<circle cx="{x:.1f}" cy="{y:.1f}" r="4.2" fill="{inside}" stroke="{color}" '
                   'stroke-width="1.8"/>')

    label(42, 41, "P2   /   TRANSVERSE STUDY", 15, cols[0], True)
    label(1188, 41, manifest["scope"] + "     /     " + manifest["glb_sha256"][:12], 15, muted, False, "end")
    label(42, 88, "Door profile differences", 39, ink, True)
    label(42, 118, "Model change minus measured change, in mm. Positive values mean more outward change in the model.",
          17, muted)
    line(42, 140, 1190, 140, ink, 1.4)
    for col, (t, color) in enumerate(zip(tests, cols)):
        left = 245 + col * 326
        spec = specs[t]
        label(left, 174, t + "    " + spec["vehicle"], 19, color, True)
        mid = spec["levels_mm"][2] + manifest["offset_z_mm"]
        high = spec["levels_mm"][3] + manifest["offset_z_mm"]
        ref = manifest["front_axle_mm"] + spec["axle_to_line_mm"] + manifest["anchor_stations_mm"][t]
        ref += manifest["offset_x_mm"]
        label(left, 201, f"Z {mid:g} / {high:g}     Reference X {ref:g}", 14, muted)

    lines = results["shape.csv"]
    anchor = manifest["front_axle_mm"] + manifest["offset_x_mm"]
    xmin, xmax = anchor + 440, anchor + 2640
    ticks_x = [anchor + n for n in (640, 1140, 1640, 2140)]
    panels = [
        ("01    Mid-door", "L3, along X", "From reference", "on front door", "along", 3, -30, 20, 10),
        ("02    Window sill", "L4, along X", "Same reference X", "at the upper level", "along", 4, -30, 100, 25),
        ("03    Local bow", "L3, 600 mm span", "Centre relative to", "two ends on one", "bow", 3, -5, 20, 5)
    ]
    for rid, (title, heading, info1, info2, metric, level, low, high, step) in enumerate(panels):
        group = [r for r in lines if r["metric"] == metric and r["level"] == level and
                 r["residual_mm"] is not None and (metric != "bow" or r["half_span_mm"] == 300)]
        # Keep common axes across all three cars, even after a model update.
        if group:
            low = min(low, step * (min(r["min_mm"] for r in group) // step))
            high = max(high, -step * (-max(r["max_mm"] for r in group) // step))
        while (high - low) / step > 7:
            step *= 2
        top = 231 + 235 * rid
        baseline = top + 181
        label(42, top+31, title, 18, ink, True)
        label(42, top+61, heading, 15, muted, True)
        label(42, top+91, info1, 15, muted)
        label(42, top+112, info2, 15, muted)
        if rid == 2:
            label(42, top+133, "door skin", 15, muted)

        def y(v):
            return baseline - 9 - (v - low) / (high - low) * 163

        for col, (t, color) in enumerate(zip(tests, cols)):
            left = 245 + 326 * col
            right = left + 292

            def x(v):
                return left + (v - xmin) / (xmax - xmin) * 292

            svg.append(f'<rect x="{left}" y="{top}" width="292" height="181" fill="{paper}"/>')
            for vx in ticks_x:
                line(x(vx), top, x(vx), baseline)
                label(x(vx), baseline + 21, f"{vx:g}", 13, muted, False, "middle")
            for n in range(int(low // step), int(high // step) + 1):
                k = n * step
                if k < low:
                    continue
                line(left, y(k), right, y(k), muted if k == 0 else faint, 1.2 if k == 0 else 1)
                if col == 0:
                    label(left - 12, y(k) + 4, f"{k:g}", 13, muted, False, "end")
            subset = [r for r in group if r["test"] == t and xmin <= r["x_mm"] <= xmax]
            if not subset:
                label(left + 146, baseline - 60, "No usable pairs", 14, muted, False, "middle")
            for r in subset:
                xx = x(r["x_mm"])
                a, b = y(r["min_mm"]), y(r["max_mm"])
                line(xx, a, xx, b, color, 1.35)
                for yy in (a, b):
                    line(xx-3, yy, xx+3, yy, color, 1.35)
                dot(xx, y(r["residual_mm"]), color, r["status"] == "all")
    label(713, 940, "Model X in mm, increasing toward the rear", 15, muted, False, "middle")
    line(42, 960, 1190, 960)
    dot(49, 991, ink, True)
    label(62, 996, "All 25 poses usable", 15, ink)
    dot(228, 991, ink, False)
    label(241, 996, "Some poses excluded", 15, ink)
    line(439, 982, 439, 1000, ink, 1.5)
    for yy in (982, 1000):
        line(435, yy, 443, yy, ink, 1.5)
    label(455, 996, "Range for common X and Z shifts among usable poses", 15, ink)
    label(42, 1031, "Only exposed door pairs are plotted. Missing cells, other surfaces and edge hits are left out. "
          "Each dot shows the nominal pose.", 15, muted)
    label(42, 1056, "Offsets of up to 40 mm in X and 25 mm in Z test sensitivity. The bars do not bound real-world error. "
          "The L4 tape height along the car is uncertain.", 15, muted)
    label(42, 1081, "Sources   /   NHTSA 15802 p. 23, 14215 p. 25 and 14216 p. 27. Pre-test left-side readings on 2022 and 2025 vehicles. "
          "Fit remains unverified.", 15, muted)
    return "\n".join(svg + ["</g>", "</svg>", ""])
