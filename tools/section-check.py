"""Reopen all layered cuts. Compare the five independent native STEP cuts."""
from collections import defaultdict
from pathlib import Path
import sys
import json

import ezdxf
import numpy as np
from scipy.optimize import linear_sum_assignment
from shapely import LinearRing, Point, get_coordinates, points, distance, segmentize


def contours(file):
    doc = ezdxf.readfile(file)
    audit = doc.audit()
    if audit.errors or audit.fixes or doc.units != 4:
        raise RuntimeError(f'Invalid DXF tables or units at {file}')
    data = defaultdict(list)
    for line in doc.modelspace():
        if line.dxftype() != "LWPOLYLINE" or not line.closed or line.dxf.layer not in doc.layers:
            raise ValueError(f"Expected closed paths on named layers in {file}")
        coords = line.get_points("xy")
        if len(coords)<3 or any(a == b for a,b in zip(coords,coords[1:]+coords[:1])):
            raise ValueError(f"Zero-length segment on {line.dxf.layer} in {file}")
        ring = LinearRing(coords)
        if not ring.is_simple or not ring.is_valid:
            raise ValueError(f"Bad path on {line.dxf.layer}")
        data[line.dxf.layer].append(ring)
    return data


def compare(a, b):
    # Compare both ways and sample long DXF chords too. Retain the endpoints
    # and worst station for investigating detail loss after tessellation.
    def one_way(source, target):
        coords = get_coordinates(segmentize(source, max_segment_length=0.5))
        gaps = distance(points(coords), target)
        idx = int(np.argmax(gaps))
        return {"max_mm": float(gaps[idx]), "at":coords[idx].tolist(), "samples":len(gaps),
                "rms_mm":float(np.sqrt(np.mean(gaps**2)))}
    return {"step_to_mesh":one_way(a, b),"mesh_to_step":one_way(b, a)}


def inspect(root, native):
    products = json.loads(native.read_text())
    info = json.loads((root/'reports/parts.json').read_text())["components"]
    if products["errors"]:
        raise ValueError(f'{len(products["errors"])} failed CAD cuts. Inspect {native}')
    if products["units"] != "mm" or products["source"] != "cad/vehicle.step":
        raise ValueError("Wrong source or units for native sections")
    manifest = {p["component_id"]:p for p in info if p.get("native_step")}
    names = products['products']
    if names.keys() != manifest.keys() or len(names) != products['product_count']:
        raise ValueError('Vehicle STEP coverage changed')
    for key,p in names.items():
        link = manifest[key]['native_step']
        if link['product'] != p['product'] or link['scope'] != p['scope']:
            raise ValueError(f'Wrong product identity for {key}')
    all_ids = {p["component_id"] for p in info}
    cuts = products['stations']
    stations = {"X875","X1810","X2860","Z725","Y0"}
    if cuts.keys() != stations:
        raise ValueError('Expected all five STEP stations')
    result = {"units":"mm","scope":"Digital comparison of STEP and tessellated DXF only. No physical fit evidence.",
              "edge_count":products["edge_count"],"max_join_mm":products["max_join_mm"],
              "max_plane_residual_mm":products["max_off_plane_mm"],"products":len(names),
              "checks":{}, "dxf":{}, "discrepancies":[], "proxy_checks":{}}
    worst, total = 0., 0
    for path in sorted((root/"sections"/"assembly").glob("*.dxf")):
        contours_by_id = contours(path)
        if not contours_by_id or not contours_by_id.keys() <= all_ids:
            raise ValueError(f"Unknown or missing layers in {path}")
        if path.stem not in stations:
            continue  # remaining stations are compared to the mesh exports in installed-check.py
        if cuts[path.stem].keys() != names.keys():
            raise ValueError(f"Unknown or missing components in {path}")
        result["dxf"][path.stem]={"layers":len(contours_by_id),
            "closed_paths":sum(map(len,contours_by_id.values()))}
        for key,loops in cuts[path.stem].items():
            dxf = contours_by_id.get(key, [])
            if not loops and not dxf:
                continue
            tag = f"{path.stem}/{key}"
            meta = names[key]
            step = [LinearRing(p) for p in loops]
            if not all(p.is_valid and p.is_simple for p in step):
                result["discrepancies"].append(f"Invalid native loop at {tag}")
                continue
            if meta['scope'] != 'component':
                # These carry an explicit representation change in the
                # catalogue. Report both path counts and do not equate
                # a smooth tyre section with individual tread blocks.
                result["proxy_checks"][tag]={"scope":meta["scope"],"step_paths":len(loops),"dxf_paths":len(dxf)}
                continue
            if len(dxf)!=len(loops):
                result["discrepancies"].append(f"Loop mismatch at {tag} ({len(dxf)} DXF vs {len(loops)} STEP)")
                continue
            scores = [[a.hausdorff_distance(b) for b in dxf] for a in step]
            rows, cols = linear_sum_assignment(scores)
            for number, (i, j) in enumerate(zip(rows, cols)):
                name = f"{tag}/{number+1}"
                pair = compare(step[i], dxf[j])
                pair["max_mm"] = max(p["max_mm"] for p in pair.values())
                worst=max(worst, pair["max_mm"])
                total+=1
                result["checks"][name]=pair
    if result["dxf"].keys()!=stations or total==0:
        raise ValueError("Incomplete section set")
    result["loops_compared"] = total
    result["max_sampled_separation_mm"] = worst
    print(total, "loops,",len(result["discrepancies"]), "discrepancies")
    for issue in result["discrepancies"]:
        print(issue)
    for name,d in sorted(result["checks"].items(), key=lambda e:-e[1]["max_mm"])[:12]:
        print(f"{d['max_mm']:.5f} mm",name)
    return result


if __name__=="__main__":
    root=Path(sys.argv[1])
    src=Path(sys.argv[2]) if len(sys.argv)>2 else root/'reports/native-sections.json'
    dest=Path(sys.argv[3]) if len(sys.argv)>3 else root/'reports/section-comparison.json'
    result=inspect(root,src)
    dest.write_text(json.dumps(result,indent=2)+"\n")
    if result["discrepancies"]:
        raise SystemExit(1)
