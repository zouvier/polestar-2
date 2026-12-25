"""Check the assembled chin mouldings on the GLB, in source millimetres."""
from pathlib import Path
import argparse
import json
from itertools import combinations

from p2_geometry import glb, require, sha256


def inspect(path):
    lip, surround, grille = ids = ["cladding-lower-front-lip", "front-bumper-chin-inset",
                                   "front-bumper-chin-inlet"]
    duct, cover = "front-bumper-lower-grille-duct", "panels-front-bumper-cover"
    parts = {p.id: p.solid() for p in glb(path) if p.id in [*ids, duct, cover]}
    gaps = []
    # Through features are eight screw bores plus ten eyes on the lip,
    # one aperture plus twelve eyes on its insert and five air passages.
    for key, holes in zip(ids, [18, 13, 5]):
        part = parts[key]
        require(len(part.decompose()) == 1 and part.genus() == holes, key)
    for a, b in combinations(ids, 2):
        gap = parts[a].min_gap(parts[b], 50.)
        require(gap > .15 and (parts[a] ^ parts[b]).is_empty(), (a, b, gap))
        gaps.append(dict(pair=[a, b], model_gap_mm=gap))

    # The curved underside of the chute can intrude into the sheet return
    # while a coarse triangulation clears it. Sample both shoulders as well
    # as screening the entire pair. Verify the STEP pair independently.
    gap = parts[duct].min_gap(parts[cover], 6.)
    require(2.03 < gap < 2.18 and (parts[duct] ^ parts[cover]).is_empty(), (duct, cover, gap))
    gaps.append(dict(pair=[duct, cover], model_gap_mm=gap))
    duct_sections = []
    for y in [-491.49, 491.49]:
        def section(name):
            return sorted(p.position[2] for p in parts[name].ray_cast(
                [86.42, y, 250.], [86.42, y, 458.]))
        base, tube = section(cover), section(duct)
        require(len(base) == 2 and len(tube) == 4 and 2.1 < tube[0] - base[-1] < 2.3,
                (y, base, tube))
        duct_sections.append(dict(x_mm=86.42, y_mm=y, return_z_mm=base, chute_z_mm=tube))

    def trace(name, y, z):
        return sorted(p.position[0] for p in parts[name].ray_cast([-.03, y, z], [158.99, y, z]))

    tests = []
    for eye, bar, stations, z, direction in [
            (lip, surround, [48, 144, 240, 336, 432], 246.5, -1),
            (surround, grille, [66.3, 198.9, 305.], 256., -1),
            (surround, grille, [66.3, 198.9, 305.], 298.1, 1)]:
        for y in [h*k for k in stations for h in [-1, 1]]:
            for dy in [-3., .031, 3.]:
                ring = trace(eye, y+dy, z)
                tab = trace(bar, y+dy, z)
                require(len(ring) == 4 and len(tab) == 2, (y, z, ring, tab))
                require(ring[1] < tab[0] < tab[1] < ring[2], (y, z, "stem outside eye"))
                gap = min(tab[0]-ring[1], ring[2]-tab[1])
                require(3.04 < gap < 3.06, (y, z, "stem offset", gap))
                # Beyond the exit the tooth must actually project under
                # the material at the near edge, not stop inside the hole.
                tooth = trace(bar, y+dy, z+direction*2.51)
                require(len(tooth) == 2 and tooth[0] < ring[1]-.8 < tooth[1],
                        (y, z, "tooth missing", tooth))
                tests.append(dict(eye=eye, barb=bar, station_y_mm=y, sample_y_mm=y+dy, z_mm=z,
                                  left_and_right_edges_x_mm=ring[1:3], stem_x_mm=tab,
                                  overhang_x_mm=ring[1]-tooth[0]))
            for dy in [-7., 7.]:
                require(len(trace(eye, y+dy, z)) == 2 and not trace(bar, y+dy, z),
                        (y, z, "missing side rail"))

    passages = 0
    for i in range(-2, 3):
        for dy in [-61., .11, 61.]:
            for z in [264.5, 277.2, 289.6]:
                require(not any(trace(n, 132.6*i+dy, z) for n in ids), (i, dy, z, "blocked passage"))
                passages += 1
    for y in (-198.9, -66.3, 66.3, 198.9):
        for z in (264.5, 277.2, 289.6):
            hit = trace(grille, y, z)
            require(len(hit) == 2 and 43.99 < hit[1]-hit[0] < 44.01, (y, z, "missing web"))
    return dict(vehicle_sha256=sha256(path), fit_verified=False,
                scope="Estimated rigid parts. No flexure, force, material, airflow or measured fit.",
                gaps=gaps, duct_sections=duct_sections, open_rays=passages, edge_returns=len(tests)//3, sections=tests)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path)
    root = parser.parse_args().root
    result = inspect(root/"vehicle.glb")
    (root/"reports").mkdir(exist_ok=True)
    (root/"reports"/"chin-check.json").write_text(json.dumps(result, indent=2)+"\n")
    print(result["gaps"], result["open_rays"], "passage probes,", result["edge_returns"], "joints")
