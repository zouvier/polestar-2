"""Confirm that the glass, guides and fasteners engage in the exported model.

Distances are in the reconstructed assembly, never physical fit limits.
"""
import argparse
from functools import lru_cache
import json
from pathlib import Path

import numpy as np
from scipy.spatial.transform import Rotation

from p2_geometry import glb, require, sha256


def hits(shape, p, axis, a=-16., b=16.):
    return sorted(float((t.position - p) @ axis) for t in shape.ray_cast(p + a*axis, p + b*axis))


def around(centre, normal, r, k=8):
    u = np.cross(normal, [0., 0., 1.])
    u /= np.linalg.norm(u)
    v = np.cross(u, normal)
    for t in np.linspace(0., 2*np.pi, k, endpoint=False):
        yield centre + (r*np.cos(t))*u + (r*np.sin(t))*v


def carrier_stack(doc, carrier, inner, get):
    log = []
    for i, (x, z, low, high, start, end) in enumerate(doc['carrier_stack'], 1):
        axis = np.array([0., 1., 0.])
        origin = np.array([x, 0., z])
        # Geometry on both sides is reflected back into the right side frame.
        def probe(solid, p):
            return hits(solid, p, axis, low-10., end+9.)

        bolt = get(f'lift plate bolt {i}')
        insert = get(f'lift plate insert {i}')
        centre = probe(bolt, origin)
        require(len(centre) == 2 and centre[0] < low and centre[1] > end,
                f'Carrier bolt does not span the joint {i}')
        for plate, radius in ((carrier, 3.4), (inner, 4.23)):
            for p in around(origin, axis, radius-.1):
                require(not probe(plate, p), f'Pilot obstructed {i}')
            for p in around(origin, axis, radius+.4):
                require(len(probe(plate, p)) == 2, f'Broken annular land {i}')
        for p in around(origin, axis, 3.55):
            y = probe(insert, p)
            require(len(y) == 2 and high < y[0] < start and end < y[1], f'Insert depth {i}')
        gap = min(bolt.min_gap(carrier, 2.), insert.min_gap(inner, 2.))
        require(.05 < gap < 1.3, f'Perimeter joint gap {i} / {gap}')
        log.append(dict(index=i, closest_mm=gap))
    return log


def check(root):
    path = root / 'vehicle.glb'
    shots = json.loads((root / 'reports/window-lifts.json').read_text())
    keys = json.loads((root / 'reports/motion.json').read_text())
    require(not shots['fit_verified'], 'Lift fit status')
    items = {p.meta['component']: p for p in glb(path)
             if p.id.startswith(('side-glass-', 'window-lifts-', 'door-structure-', 'door-trim-'))}
    out = dict(fit_verified=False, glb_sha256=sha256(path),
               limits="Model only. Rigid mechanism samples. No force, cable tension or vehicle verification.",
               joints={}, guides=[])
    for end in ('front', 'rear'):
        doc = shots[end]
        front = end == 'front'
        width = [u['unrolled_mm'][0] for u in doc['guides']]
        require(width == ([1782., 2110.] if front else [2943.]), 'Unexpected pane mount configuration')
        for hand in ('l', 'r'):
            door = f'{end}-door-{hand}'
            window = f'{end}-window-{hand}'
            flip = np.array([1., -1. if hand == 'l' else 1., 1.])

            @lru_cache(None)
            def get(label, movable=False):
                name = end.title() + ' door ' + label + ' ' + hand.upper()
                part = items[name]
                require(part.track == (window if movable else door), 'Wrong linkage on ' + name)
                solid = part.solid()
                return solid.mirror([0., 1., 0.]) if hand == 'l' else solid

            require(keys['channels'][window]['parent'] == door, f'{window} detached from hinge')
            frames = keys['tracks'][window]
            require(len(frames) == 101, 'Missing window positions')
            glass = get('glass', True)
            plate = get('service cover')
            inner = get('inner pressing')
            wire = get('crossed lift cable' if front else 'lift cable')
            require(glass.genus() == len(doc['guides']), f'{window} bore count')
            require(plate.genus() == (25 if front else 21), f'{window} carrier apertures')
            out['joints'][door] = carrier_stack(doc, plate, inner, get)
            for guide in doc['guides']:
                base = guide['name'].split(' door ')[1] + ' '
                rail = get(base+'guide channel')
                bush = get(base+'carriage glass bush', True)
                retainer = get(base+'carriage retainer', True)
                shoe = get(base+'carriage shoe', True)
                get(base+'carriage pressure plate', True)
                c, normal = np.array(guide['centre']), np.array(guide['out'])
                require(rail.genus() == 4 and shoe.genus() == 5, f'Missing channels {base}')
                require(abs(guide['bore_radius']-7.4) < 1e-8, 'Unexpected glass aperture')
                pin = hits(retainer, c, normal)
                require(len(pin) == 2 and pin[0] < -13 and pin[1] > 4.5, f'Short retainer {base}')
                for point in around(c, normal, 7.22, 16):
                    require(not hits(glass, point, normal), f'Glass obstructs clamp {base}')
                for point in around(c, normal, 7.64, 16):
                    band = hits(glass, point, normal)
                    require(len(band) == 2 and 4.57 < band[1]-band[0] < 4.91, f'Glass lip {base}')
                for point in around(c, normal, 5.2):
                    b = hits(bush, point, normal)
                    require(len(b) == 2 and b[0] < -5 and b[1] > 1.4, f'Bush seat {base}')
                for m in guide['fasteners']:
                    a, v = np.array(m['point']), np.array(m['axis'])
                    for point in around(a, v, 2.24):
                        require(not hits(rail, point, v, -27., -21.), f'Missing rail bore {base}')
                    for point in around(a, v, 2.84):
                        require(len(hits(rail, point, v, -27., -21.)) == 2, f'Broken guide land {base}')
                    name = base + m['name']
                    screw = get(name + (' guide rivet' if m['bracket'] else ' guide fixing'))
                    mate = get(name + (' pulley bracket' if m['bracket'] else ' standoff'))
                    for point in around(a, v, 1.62):
                        body = hits(screw, point, v, -110., -18.)
                        require(len(body) == 2 and body[0] < -28 and body[1] > -23.,
                                f'Unseated guide screw {name}')
                        require(not hits(mate, point, v, -110., -18.), f'Blocked guide seat {name}')
                    if not m['bracket']:
                        require(not hits(plate, a, v, -110., -18.), f'Blocked spigot {name}')
                hook_gaps = []
                errors = []
                cable_offsets = []
                for i, frame in enumerate(frames):
                    rot = Rotation.from_quat(frame['q']).as_matrix()
                    ref = guide['path'][i]
                    centre = (rot @ (c * flip) + frame['mm']) * flip
                    errors.append(np.linalg.norm(centre - ref['point']))
                    n = (rot @ (normal*flip)) * flip
                    require(np.linalg.norm(n - ref['normal']) < 1.e-8, 'Rotated air gap')
                    x, z = np.array(ref['along']), np.array(ref['rise'])
                    for k in (-12., 12.):
                        centreline = centre + k*z
                        cable = hits(wire, centreline, n, -21., -16.5)
                        require(len(cable) == 2 and 1.26 < cable[1]-cable[0] < 1.61,
                                f'Wire lost at {base} {i} / {cable}')
                        cable_offsets.append(abs(np.mean(cable)+18.8))
                        for side in (-15.5, 15.5):
                            p = centreline + side*x
                            edge = hits(rail, p, n, -22., -13.)
                            local = c + np.array(guide['path'][0]['rise'])*k + np.array(guide['path'][0]['along'])*side
                            seats = hits(shoe, local, normal, -24., -8.)
                            require(len(edge) == 2 and len(seats) == 4, f'Guide missing at {base} {i}')
                            hook_gaps.extend([edge[0]-seats[1], seats[2]-edge[1]])
                require(max(errors) < 1.e-7 and min(hook_gaps) > .28 and max(hook_gaps) < 1.87
                        and max(cable_offsets) < .39, f'Guide mismatch {base}')
                out['guides'].append(dict(door=door, guide=base.strip(), steps=len(errors),
                    measured_hook_gaps=len(hook_gaps), min_hook_gap_mm=min(hook_gaps),
                    max_hook_gap_mm=max(hook_gaps), max_wire_offset_mm=max(cable_offsets),
                    max_kinematic_residual_mm=max(errors)))
    require(sum(len(v) for v in out['joints'].values()) == 50 and len(out['guides']) == 6, 'Incomplete lift check')
    return out


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('root', type=Path)
    args.add_argument('--out', type=Path)
    config = args.parse_args()
    result = check(config.root)
    report = config.out or config.root / 'reports/tests/lift-check.json'
    report.parent.mkdir(parents=True, exist_ok=True)
    report.write_text(json.dumps(result, indent=2, allow_nan=False) + '\n')
    print('6 guides, 101 steps each, 50 carrier joints, 24 guide fasteners')
