"""Check real passages, separate mounting plates and fasteners in the exported assembly.

Bore centres come from the stud meshes. Cast rings just inside and outside
each distinct bore to catch partial cuts, filled-through details and drift.
All dimensions concern the digital model. No physical fit is inferred.
"""
from pathlib import Path
import argparse
import json
import math

import numpy as np
from p2_geometry import glb, require, sha256


def inspect(path):
    by_name = {}
    for obj in glb(path):
        name = obj.meta["component"]
        if name.startswith(("Rear beam ", "Rear reinforcement", "Cargo closing panel", "Cargo back tie panel")):
            require(name not in by_name, f"Ambiguous name {name}")
            by_name[name] = obj
    solids = {key:p.solid() for key,p in by_name.items()}
    expected = {"Cargo closing panel":15, "Cargo back tie panel":17, "Rear reinforcement":18,
                "Rear beam end plate L":4, "Rear beam end plate R":5}
    for label,count in expected.items():
        obj = solids[label]
        require(obj.genus()==count and len(obj.decompose())==1, f"Unexpected opening count on {label}")
    rows = []
    rays = 0
    for side in ("L","R"):
        for name in ("upper", "inner", "lower"):
            label = f"{name} {side}"
            stud = f"Rear beam stud {label}"
            points = by_name[stud].vertices
            x0,y0,z0 = points.min(axis=0)
            x1,y1,z1 = points.max(axis=0)
            cy,cz = (y0+y1)*.5,(z0+z1)*.5
            last = x0
            interfaces = []
            for layer,r,visual_gap in [
                ("Cargo closing panel",5.6,1.5), ("Rear beam end plate "+side,6.95,2.7),
                ("Rear beam washer "+label,5.62,1.2), ("Rear beam nut "+label,5.23,.86)]:
                body = solids[layer]
                require((body ^ solids[stud]).is_empty(), f"Blocked joint {layer} on {label}")
                distance = body.min_gap(solids[stud],3.5)
                require(.25<distance<visual_gap,f"Gap in joint {layer} on {label} is {distance:.4f} mm")
                stack=[]
                for i in range(36):
                    a=(i+.29)*math.pi/18
                    for radius,opened in [(r-.14,True),(r+.14,False)]:
                        y,z = cy+radius*math.cos(a),cz+radius*math.sin(a)
                        hits=body.ray_cast((x0-5,y,z),(x1+3,y,z))
                        rays+=1
                        require(len(hits)==(0 if opened else 2), f"Bad bore at {layer} {label} ray {i} radius {radius}")
                        if hits:
                            stack.append([p.position[0] for p in hits])
                start,end=np.array(stack).T
                require(last < min(start) < max(end) < x1, f"Misordered {layer}, {label}")
                last=max(end)
                interfaces.append({"part":layer,"minimum_gap_to_stud_mm":round(distance,4),
                                   "minimum_wall_along_stud_mm":round(float(np.min(end-start)),4)})
            rows.append({"stud":stud, "checked":interfaces})
    return {"source_sha256":sha256(path),"units":"mm","fit_verified":False,
            "scope":"Static digital mounting study only. No measured vehicle coordinates or fit evidence.",
            "connected_tunnels":expected, "rays":rays, "joints":rows}


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder",type=Path)
    parser.add_argument("--out",type=Path)
    args=parser.parse_args()
    result=inspect(args.folder/"vehicle.glb")
    target=args.out or args.folder/"reports"/"rear-joints.json"
    target.parent.mkdir(parents=True,exist_ok=True)
    target.write_text(json.dumps(result,indent=2)+"\n")
    print(f"{len(result['joints'])} rear stud locations and {result['rays']} aperture rays passed.")
