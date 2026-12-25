"""Measure the two model wells, storage bin and linkage in an exported GLB.

Reports rigid digital controls. Do not use these as production dimensions.
"""
import argparse
from collections import Counter
import json
from pathlib import Path

import manifold3d as man
import numpy as np
from scipy.spatial.transform import Rotation

import p2_geometry as geo
from p2_geometry import require

X, Y, Z = np.eye(3)
ROUTE = "centre-console-"


def hits(body, root, tip):
    return [root + (tip-root)*p.distance for p in body.ray_cast(root, tip)]


def cylinder(shapes, x, bottom, top):
    def catches(d):
        pin = man.Manifold.cylinder(top-bottom, d/2, d/2, 256).translate([x, 0., bottom])
        return [tag for tag, part in shapes.items() if not (part ^ pin).is_empty()]
    require(not catches(68.), "Small gauge did not fit")
    limits = catches(80.)
    require(len(limits)==4 and all("grip" in name for name in limits), f"Grip witness {limits}")
    lo, hi = 68., 80.
    for _ in range(11):
        d = (lo+hi)/2
        if catches(d):
            hi = d
        else:
            lo = d
    return dict(x_mm=x, z_mm=[bottom,top], diameter_bracket_mm=[lo,hi],
                control_68_clear=True, control_80_hits=limits)


def check(path, keys):
    pieces = {p.id[len(ROUTE):]:p for p in geo.glb(path) if p.id.startswith(ROUTE)}
    shapes = {k:p.solid() for k,p in pieces.items()}
    tracks = Counter(p.track for p in pieces.values())
    require(tracks["cup-insert"]==12 and tracks["armrest"]==6 and tracks["armrest-slide"]==5,
            f"Unexpected assignment {tracks}")
    doc = json.loads(keys.read_text())
    def matrix(name, setting):
        key = doc["tracks"][name][setting]
        return np.column_stack([Rotation.from_quat(key["q"]).as_matrix(),key["mm"]])
    def place(k):
        t = pieces[k].track
        s = shapes[k]
        if t == "armrest-slide":
            s = s.transform(matrix(t,100))
        return s.transform(matrix("armrest",99)) if t.startswith("armrest") else s
    spindle = shapes["lid-spindle"]
    pin = man.Manifold.cylinder(104.,7.1,7.1,96).transform(
        np.column_stack([X,-Z,Y,np.array([2455.,-52.,726.])]))
    joints = {}
    for k in ["lid-support-l","armrest-lid-tongue","lid-support-r"]:
        obj = shapes[k]
        require((pin ^ obj).is_empty(), f"Pin bore blocked, {k}")
        gap = spindle.min_gap(obj, 3.)
        require(.66 < gap < .85, f"Missing hinge land, {k}")
        joints[k] = gap
    rails = {}
    for k in ("armrest-runner-l","armrest-runner-r"):
        gaps = []
        for p in range(101):
            m = shapes[k].transform(matrix("armrest-slide",p))
            gaps.append(m.min_gap(shapes["armrest-lid-tongue"],2.))
        require(min(gaps)>.45 and max(gaps)<.85, "Guide detachment or clash")
        rails[k]=dict(min_gap_mm=min(gaps),max_gap_mm=max(gaps),poses=len(gaps))
    # The projecting carrier flange must clear the hollow rim ahead
    # of the first cup. A longer slide hits the return under the inlay.
    return_gaps={}
    rim=shapes["console-surround"]
    for key in ("armrest","armrest-insert"):
        samples=[shapes[key].transform(matrix("armrest-slide",i)).min_gap(rim,32.) for i in range(101)]
        require(.4<min(samples)<23.,f"Pad flange or missing cup return {key} {min(samples)}")
        return_gaps[key]=dict(min_mm=min(samples),at_percent=samples.index(min(samples)))
    hit=geo.common(shapes["armrest"].transform(matrix("armrest-slide",100)).translate(-30.*X),rim)
    require(hit and hit["volume_mm3"]>1.,"Pad overtravel negative control")
    # Validate the removal with the lid raised and the pad extended.
    # The main motion check includes every other surrounding assembly.
    fixed = {k:place(k) for k,p in pieces.items() if p.track!="cup-insert"}
    moving = {k:shapes[k] for k,p in pieces.items() if p.track=="cup-insert"}
    static_boxes = np.array([m.bounding_box() for m in fixed.values()])
    candidates = 0
    for i in range(101):
        mobile = [m.transform(matrix("cup-insert",i)) for m in moving.values()]
        pairs = geo.broad_pairs(np.array([s.bounding_box() for s in mobile]), static_boxes)
        for a,b in pairs:
            require((mobile[a] ^ list(fixed.values())[b]).is_empty(), "Removal obstructed")
            candidates += 1
    # Read both walls and the lip back rather than deriving them from
    # the part's outer bounding box. Exclude the removable insert.
    box = shapes["storage-cassette"]
    center = np.array([2316.,0.,651.])
    dims = []
    for axis in (X,Y):
        walls = hits(box,center-axis*150.,center+axis*150.)
        require(len(walls)==4, "Storage wall count")
        dims.append([float(v@axis) for v in walls[1:3]])
    require(np.allclose(dims,[[2239.,2393.],[-68.,68.]],atol=.003, rtol=0.), "Storage layout")
    samples=[]
    closed = [shapes[k] for k in pieces if pieces[k].track!="cup-insert"]
    tests = [s for s in closed if s.bounding_box()[3]>=2247. and s.bounding_box()[0]<=2387.]
    for x in range(2250,2383,4):
        for y in range(-56,57,4):
            p = np.array([float(x),float(y),660.])
            z = max(q[2] for q in hits(shapes["storage-liner"],p,p-105.*Z))
            high = min(q[2] for s in tests for q in hits(s,p,p+125.*Z))
            samples.append(high-z)
    require(min(samples)>116. and max(samples)<165., "Storage map")
    return dict(glb_sha256=geo.sha256(path), motion_sha256=geo.sha256(keys),
                fit_verified=False, purpose="Rigid, digital trial only. No flex or load.",
                hinge_gaps_mm=joints, rails=rails, cassette_intervals_mm=dims,
                pad_return=return_gaps,overtravel_30_mm=hit,
                empty_bin_closed=dict(sample_count=len(samples),
                                      height_range_mm=[min(samples),max(samples)]),
                removal=dict(samples=101,booleans=candidates,pieces=len(moving),
                             lift_mm=doc["insert_travel_mm"]),
                fixed_well=cylinder(shapes,2172.,591.,699.),
                removable_well=cylinder(shapes,2325.,571.,689.))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("root",type=Path)
    parser.add_argument("--out",type=Path)
    args=parser.parse_args()
    result=check(args.root/"vehicle.glb",args.root/"reports"/"motion.json")
    out=args.out or args.root/"reports"/"console-check.json"
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(result,indent=2,allow_nan=False)+"\n")
    print("Removal and slide passed",result["empty_bin_closed"])
    for name in ("fixed_well","removable_well"):
        print(name,result[name]["diameter_bracket_mm"])
