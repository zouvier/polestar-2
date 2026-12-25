"""Probe the sill extrusions and twenty lower moulding clips.

Tests installed geometry in the exported assembly only. No jack locations,
strength, hole transfer or fit can be established by this calculation.
"""
import argparse
from pathlib import Path
import json
import math
import numpy as np
from p2_geometry import glb, require, sha256


def inspect(path):
    result={"vehicle_sha256":sha256(path),"units":"mm","fit_verified":False,
            "longitudinal_samples":0,"clip_samples":0,"wall_sections":0,"clips":[]}
    parts={p.meta["component"]:p.solid() for p in glb(path)
           if p.meta["component"].startswith(("Sill six cell","Sill inboard","Inner sill",
               "Front rocker","Rear rocker","Lower sill ","A post sill gusset ",
               "Front liner ","Rear liner ","Rear wheel flare "))}
    for side,sign in (("L",-1),("R",1)):
        core=parts["Sill six cell extrusion "+side]
        skin=parts["Inner sill "+side]
        inside=parts["Sill inboard wall "+side]
        require(abs(core.bounding_box()[3]-core.bounding_box()[0]-1864)<.001,"Run changed")
        require(core.genus()==7 and skin.genus()==9 and inside.genus()==0,"Sill ports changed")
        # Five probes in each passage must exit clear at the other end.
        for y in (723,767):
            for z in (221,252,284):
                for u,v in ((0,0),(6,6),(6,-6),(-6,6),(-6,-6)):
                    a=core.ray_cast([1280,sign*(y+u),z+v],[3170,sign*(y+u),z+v])
                    require(not a,"Longitudinal cell blocked")
                    result["longitudinal_samples"]+=1
        # Crossing each divider is essential. A single large empty tube
        # would also pass the six longitudinal checks.
        for x in (1330,1810,2400,2860,3120):
            for y in (723,767):
                hit=core.ray_cast([x,sign*y,184],[x,sign*y,332])
                require(len(hit)==8,f"Horizontal web at X{x}, Y{y}")
                result["wall_sections"]+=1
            for z in (221,252,284):
                hit=core.ray_cast([x,sign*678,z],[x,sign*818,z])
                require(len(hit)==6,f"Vertical web at X{x}, Z{z}")
                result["wall_sections"]+=1
        cover=parts["Lower sill "+side]
        land=parts["A post sill gusset "+side]
        # Both end returns wrap outside the felt and behind their arch.
        # Probe from the tyre side to detect an absent web, not a bevel.
        for x in (1256,3200):
            for z in (222,240,253,259):
                hits=cover.ray_cast([x,sign*910,z],[x,sign*810,z])
                require(len(hits)==2 and abs(hits[-1].position[1])<(868 if x==1256 and z==259 else 862),
                        f"{side} end at {x} missing return at {z}")
        for label in ("Front liner","Rear liner","Rear wheel flare"):
            mate=parts[f"{label} {side}"]
            require((cover^mate).is_empty() and .35<cover.min_gap(mate,10)<3,
                    f"{side} {label} clearance")
        for x in (1462,3004):
            for u in (-105,-55,0,55,105):
                hits=cover.ray_cast([x+u,sign*834,187],[x+u,sign*834,221])
                require(len(hits)==(2 if abs(u)>100 else 0),
                        f"{side} underside relief at {x+u}")
        for n in (1,2):
            label=f"Front rocker heel clip {n} {side}"
            clip=parts[label]
            low,high=np.array(clip.bounding_box()).reshape(2,3)
            x,_,z=(low+high)*.5
            for target,lo,hi,r in ((land,806.,811.5,4.35),(cover,812.,816.,4.15)):
                for i in range(24):
                    a=(i+.17)*math.pi/12
                    for offset,k in ((-.25,0),(.25,2)):
                        at=np.array([x+(r+offset)*math.cos(a),0,z+(r+offset)*math.sin(a)])
                        hits=target.ray_cast(at+[0,sign*lo,0],at+[0,sign*hi,0])
                        require(len(hits)==k,f"{label} receiver at {a}")
                        result["clip_samples"]+=1
                require((target^clip).is_empty() and .12<target.min_gap(clip,1.)<.7,label+" capture")
            require((skin^clip).is_empty() and clip.min_gap(skin,2.)>.1,label+" inner skin")
            require(min(sign*low[1],sign*high[1])<807 and max(sign*low[1],sign*high[1])>818,label+" reach")
            result["clips"].append(label)
        for outer in ("Front","Rear"):
            support=parts[f"{outer} rocker support {side}"]
            for n in range(1,5):
                label=f"{outer} rocker clip {n} {side}"
                clip=parts[label]
                bounds=np.array(clip.bounding_box()).reshape((2,3))
                x,_,z=bounds.mean(axis=0)
                front=min(sign*bounds[:,1])
                # Segment across the outer pressing only.
                def probe(s,r,t,start,stop):
                    at=np.array([x+r*math.cos(t),0.,z+r*math.sin(t)])
                    return s.ray_cast(at+[0.,sign*start,0.],at+[0.,sign*stop,0.])
                for i in range(16):
                    a=(i+.21)*math.pi/8
                    for r,k in ((4.73,0),(5.25,2)):
                        require(len(probe(skin,r,a,front-1,front+15.))==k,f"{label}, bore at {r}")
                        result["clip_samples"]+=1
                    require(not probe(support,3.47,a,front+9.,front+14.),label+" slot")
                    result["clip_samples"]+=1
                require((clip^skin).is_empty() and (clip^support).is_empty(),label+" contact")
                result["clips"].append(label)
    return result


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    parser.add_argument("--out",type=Path)
    args=parser.parse_args()
    data=inspect(args.root/"vehicle.glb")
    if args.out:
        args.out.write_text(json.dumps(data,indent=2)+"\n")
    print(len(data["clips"]),"clip seats,",data["clip_samples"],"samples,",
          data["longitudinal_samples"],"longitudinal rays and",data["wall_sections"],"wall sections passed.")
