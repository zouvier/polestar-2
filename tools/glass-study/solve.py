"""Reconstruct four donor observations. Uses only the digitised pixels on disk.

This is a sensitivity study. Reverse views of one part share systematic error.
The assumed 50 mm pitch, part curvature and mounted orientation are not datums.
"""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path

import numpy as np
from scipy.optimize import brentq, least_squares
from scipy.spatial.transform import Rotation

ROOT = Path(__file__).resolve().parent
CENTRE = np.array([600., 337.5])


def lens(p):
    f, pitch, yaw, roll, x, y, scale = p[:7]
    rot = Rotation.from_euler('yxz', [yaw, pitch, roll], degrees=True).as_matrix()
    a = rot @ np.array([[1., 0., 0.], [0., 0., -1.], [0., 1., 0.]])
    return f, a, np.r_[np.array([x, y]) - CENTRE, f] / scale


def project(p, xyz):
    f, a, b = lens(p)
    camera = xyz @ a.T + b
    return camera[..., :2] * f / camera[..., 2:] + CENTRE


def calibrate(grid):
    x, y, first = (grid[k] for k in ('centre', 'seam', 'first'))
    z, marks = grid['vertical'], grid['horizontal']

    def residuals(p):
        top, bottom, left, right = p[7:]
        wall = project(p, np.array([[0, 0, 10 * (top - k)] for k in range(first, 126, 5)]))
        text = project(p, np.array([[(k - 152.5) * 10, 0, 10 * (top - 102.5)]
                                    for k, _, _ in marks]))
        err = [wall[:, 1] - z, wall[-1, 0] - x, (text - np.array(marks)[:, 1:]).ravel(), p[5] - y]
        for edge, u in [(grid['floor_left'], left), (grid['floor_right'], right)]:
            floor = np.array([[u, -10 * (20 + 5 * i - bottom), 0.] for i in range(len(edge))])
            err.append((project(p, floor) - edge).ravel())
        return np.hstack(err)

    p = least_squares(residuals, [1100., 30., 0., 0., x, y, .84, 129., 17., -400., 400.],
                      loss='soft_l1', f_scale=2.)
    if not p.success:
        raise RuntimeError(p.message)
    return p.x, np.sqrt(np.mean(p.fun ** 2))


def ray_fit(row, p, radius, angle_deg, offset=0., support_delta=0.):
    """Intersect perspective rays with a leaning cylinder resting on two points."""
    f, a, t = lens(p)
    eye = -a.T @ t

    def rays(points):
        return np.column_stack((np.array(points) - CENTRE, np.full(len(points), f))) @ a

    supports = np.array(row['supports'], float)
    supports[0, 0] += support_delta
    paths = rays(supports)
    feet = eye - eye[2] * paths / paths[:, 2:]
    mid = np.mean(feet, axis=0)
    length = np.linalg.norm(feet[1] - feet[0])
    ex = (feet[1] - feet[0]) / length
    up = np.array([0., 0., 1.])
    ey = np.cross(up, ex)
    pixels = np.vstack((row['corners'], row['outline'], np.array(row['holes_1920']) / 1.6))
    directions = rays(pixels)
    c, s = np.cos(np.radians(angle_deg)), np.sin(np.radians(angle_deg))

    def solve(tilt):
        z = up * np.cos(tilt) + ey * np.sin(tilt)
        inward = ey * np.cos(tilt) - up * np.sin(tilt)
        axis, h = c * ex + s * z, -s * ex + c * z
        origin = mid + inward * np.sqrt(radius ** 2 - (length * s / 2) ** 2)
        m, n = directions @ inward, directions @ h
        v, w = (eye - origin) @ inward, (eye - origin) @ h
        d, q = m * v + n * w, m * m + n * n
        discr = d * d - q * (v * v + w * w - radius ** 2)
        depth = (-d - np.sign(ey[1]) * np.sqrt(np.maximum(0., discr))) / q
        xyz = eye + directions * depth[:, None]
        return xyz, np.column_stack(((xyz - mid) @ axis,
                                      radius * np.arcsin(np.clip((xyz - mid) @ h / radius, -1., 1.)))), discr

    lean = brentq(lambda tilt: solve(tilt)[0][:, 1].max() - offset, -.65, .65)
    xyz, uv, roots = solve(lean)
    if roots.min() <= 0 or ((xyz @ a.T + t)[:, 2] <= 0).any():
        raise ValueError('One or more rays miss the physical branch')
    # Register a single upper corner in the model. No hole participates in fitting the camera.
    uv += np.array([2496., 304.]) - uv[2] if row['pane'] == 'front' else np.array([2619., 304.]) - uv[1]
    return uv, np.degrees(lean), length


def installed(uv, bend):
    g, r, alpha = (bend[k] for k in ('gradient', 'r', 'angle_rad'))
    x, y = bend['x'], bend['y']
    phase = alpha + uv[:, 1] / r
    depth = r * (np.cos(phase) - np.cos(alpha))
    a = np.sqrt(1. + g * g)
    return np.column_stack((x + (uv[:, 0] - x - g * depth) / a,
                            y + ((uv[:, 0] - x) * g + depth) / a,
                            bend['s_origin_z'] + r * (np.sin(phase) - np.sin(alpha))))


def analyse(row, pane):
    p, rms = calibrate(row['fixture'])
    front = row['pane'] == 'front'
    angle = -1.1 if front else -34.
    count = len(row['holes_1920'])
    results = {}
    # Deliberate disturbances of one assumption at a time, not a statistical confidence interval.
    runs = {'nominal': {}, 'other_orientation': {'angle_deg': 0. if front else -38.},
            'smaller_radius': {'radius': 1600.}, 'larger_radius': {'radius': 2400.},
            'wall_gap': {'offset': -10.}, 'support_shift': {'support_delta': 15.}}
    nominal = None
    for key, changes in runs.items():
        settings = dict(radius=pane['bend']['r'], angle_deg=angle, offset=0., support_delta=0.) | changes
        uv, lean, length = ray_fit(row, p, **settings)
        xyz = installed(uv, pane['bend'])
        if key == 'nominal':
            nominal = xyz
        results[key] = dict(assumptions=settings, lean_deg=lean, support_span_mm=length,
                            holes_unrolled_mm=uv[-count:].tolist(), holes_model_frame_mm=xyz[-count:].tolist(),
                            front_pitch_mm=float(np.linalg.norm(uv[-1] - uv[-2])) if front else None)
    result = dict(name=row['file'], pane=row['pane'], wall_and_floor_rms_px_per_coordinate=float(rms),
                  calibration_parameters=p.tolist(), cases=results)
    if rms > 3. or not np.isfinite(nominal).all():
        raise ValueError('Donor calibration regression')
    return result, nominal


def compare(path, panes, plotted):
    def points(row):
        return ' '.join(f'{x:.2f},{z:.2f}' for x, _, z in row)
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1240 591">',
           '<rect width="1240" height="591" fill="#f7f9f9"/>',
           '<g font-family="Arial,sans-serif" fill="#162731">',
           '<text x="40" y="40" font-size="22" font-weight="600">Drop glass / photo registration</text>',
           '<text x="40" y="70" font-size="16">Front left</text><text x="687" y="70" font-size="16">Rear left</text>']
    for key, u, x0 in [('front', 40, 1550), ('rear', 687, 2550)]:
        pane = panes[key]
        svg.append(f'<g transform="translate({u} 102) scale(.623 -.623) translate({-x0} -1350)">')
        svg.append(f'<polygon points="{points(pane["rim"])}" fill="#e1e9eb" stroke="#294853" stroke-width="3"/>')
        for guide in pane['guides']:
            x, _, z = guide['centre']
            r = guide['bore_radius']
            svg.append(f'<circle cx="{x}" cy="{z}" r="{r}" fill="white" stroke="#294853" stroke-width="2"/>')
        for k, xyz in enumerate(plotted[key]):
            col = ['#bb501e', '#137567'][k]
            for x, _, z in xyz[:-len(pane['guides'])]:
                svg.append(f'<circle cx="{x}" cy="{z}" r="4.1" fill="{col}"/>')
            for x, _, z in xyz[-len(pane['guides']):]:
                svg.append(f'<path d="M{x-11} {z}h22M{x} {z-11}v22" stroke="{col}" stroke-width="3"/>')
        svg.append('</g>')
    svg += ['<g font-size="16"><text x="40" y="511" fill="#294853">Model perimeter and bores</text>',
            '<text x="292" y="511" fill="#bb501e">Donor A</text><text x="403" y="511" fill="#137567">Reverse B</text>',
            '<text x="540" y="511">Dots mark traced edges. Crosses mark inferred hole centres.</text></g>',
            '<text x="40" y="559" font-size="16">Shared parts and assumptions. The overlay illustrates the fit to these views. Do not use as a drilling template.</text>',
            '</g></svg>']
    path.write_text('\n'.join(svg) + '\n')


def run(root, out, cache):
    if cache:
        for item in json.loads((ROOT / 'sources.json').read_text()):
            file = cache / item['file']
            if hashlib.sha256(file.read_bytes()).hexdigest() != item['sha256']:
                raise ValueError(f'Source file changed {file}')
    panes = json.loads((root / 'reports/window-lifts.json').read_text())
    out.mkdir(parents=True, exist_ok=True)
    table = []
    plotted = {'front': [], 'rear': []}
    for row in json.loads((ROOT / 'observations.json').read_text()):
        key = row['pane']
        data, xyz = analyse(row, panes[key])
        table.append(data)
        plotted[key].append(xyz)
        nominal = data['cases']['nominal']
        print(data['name'], 'fixture RMS', round(data['wall_and_floor_rms_px_per_coordinate'], 3),
              'px, pitch', nominal['front_pitch_mm'], 'holes', np.round(nominal['holes_model_frame_mm'], 2).tolist())
    output = dict(fit_verified=False, measurements='Inferred donor points in the trial registration',
                  limitations='Approximate spacing, fixture, lean, curvature and mount. No tolerance or interchange claim.',
                  observations=table)
    (out / 'glass-study.json').write_text(json.dumps(output, indent=2, allow_nan=False) + '\n')
    with (out / 'pane-outline.csv').open('w', newline='') as f:
        writer = csv.writer(f)
        writer.writerow(['pane', 'view', 'point', 'x_mm', 'abs_y_mm', 'z_mm'])
        for key in plotted:
            for view, xyz in enumerate(plotted[key], 1):
                for i, pt in enumerate(xyz):
                    count = len(panes[key]['guides'])
                    name = 'edge' if i < len(xyz) - count else 'bore'
                    writer.writerow([key, view, name, *np.round(pt, 3)])
    compare(out / 'pane-overlay.svg', panes, plotted)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root', type=Path, help='Generated reference bundle')
    parser.add_argument('--out', type=Path)
    parser.add_argument('--cache', type=Path, help='Optional directory of source photos for hash checks')
    args = parser.parse_args()
    run(args.root, args.out or args.root / 'references' / 'glass-study', args.cache)
