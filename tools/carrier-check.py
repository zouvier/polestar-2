"""Verify the separate carrier webs and the 13 pivot and pin paths in a P2 GLB.

A bounded ray passes just inside and outside each bore wall. The checks
recover the pin centres from the GLB. They cannot establish physical fit.
"""
import argparse
import json
import math
from pathlib import Path

import numpy as np
from p2_geometry import glb, require, sha256


def aperture(dx,dy):
    # 16 by 22 rectangular opening with R3 corners.
    a,b=abs(dx),abs(dy)
    t=min(8./max(a,1.e-12),11./max(b,1.e-12))
    if a*t<=5. or b*t<=8.:
        return t
    dot=5.*a+8.*b
    return dot+math.sqrt(dot**2+9.-25.-64.)


def inspect(path):
    rows=[]
    geometry={}
    names=("Front upper tie bar","Front headlamp bridge ","Lamp corner ",
           "Front lamp ","Headlamp cross saddle ","Headlamp saddle ",
           "Hood safety ","Bin shoulder cover ","Hood release tab")
    for part in glb(path):
        name=part.meta["component"]
        if name.startswith(names):
            require(name not in geometry,f"Duplicate product {name}")
            require(not part.meta.get("motion_track"),f"Body fitting moves with a closure: {name}")
            if name.startswith(("Headlamp saddle ","Headlamp cross saddle ","Lamp corner ",
                                "Front lamp ","Front headlamp bridge ")):
                require(part.meta["assembly"]=="Lamp carrier "+name[-1],f"Wrong carrier for {name}")
            if name.startswith("Hood safety "):
                require(part.meta["assembly"]=="Front latch",f"Wrong latch assignment for {name}")
            geometry[name]=part.solid()
    tunnels={"Front upper tie bar":23,"Bin shoulder cover L":2,"Bin shoulder cover R":1,
             "Hood safety lever":2,"Hood safety clevis outer":1,"Hood safety clevis inner":1}
    for hand in (" L"," R"):
        for part,n in [("Front headlamp bridge",7),("Front lamp lower rail",5),
                       ("Front lamp outboard stanchion",3),("Front lamp inboard stanchion",3),
                       ("Headlamp cross saddle",6)]:
            tunnels[part+hand]=n
    for name,n in tunnels.items():
        s=geometry[name]
        require(len(s.decompose())==1 and s.genus()==n,f"Closed passage or separated {name}")
    rays=0

    def check(pin,axis,seats):
        nonlocal rays
        model=geometry[pin]
        lo,hi=np.array(model.bounding_box()).reshape(2,3)
        c=np.delete((lo+hi)*.5,axis)
        start,end=lo[axis],hi[axis]
        prior=start
        details=[]
        for name,r in seats:
            body=geometry[name]
            gap=body.min_gap(model,12.)
            require(.09<gap<2.55 and (body^model).is_empty(),f"{name} vs {pin} gap {gap:.4f}")
            ring=[]
            for th in (np.arange(56)+.39)*math.tau/56.:
                d=np.array([math.cos(th),math.sin(th)])
                edge=aperture(*d) if r is None else r
                for offset in (-.16,.16):
                    p=c+(edge+offset)*d
                    hits=body.ray_cast(np.insert(p,axis,start),np.insert(p,axis,end))
                    rays+=1
                    require(len(hits)==(0 if offset<0. else 2),
                            f"{name} around {pin}, angle {th:.3f}, radius {edge+offset:.3f} mm")
                    if hits:
                        ring.append([hit.position[axis] for hit in hits])
            first,last=np.array(ring).T
            require(prior<min(first) and min(last-first)>1. and max(last)<end,
                    f"{pin} plate order at {name}")
            prior=max(last)
            details.append(dict(part=name,minimum_gap_to_pin_mm=round(gap,4),
                                minimum_axial_wall_mm=round(min(last-first),4)))
        rows.append(dict(pin=pin,layers=details))

    check("Hood safety pivot",1,[("Hood safety clevis outer",4.5),
                                ("Hood safety lever",4.47),("Hood safety clevis inner",4.5)])
    for hand in (" L"," R"):
        for index in ("front","rear"):
            label="Headlamp saddle "+index
            seat=("Front upper tie bar",4.6) if index=="front" else ("Front headlamp bridge"+hand,None)
            check(label+" pin"+hand,2,[(label+" socket"+hand,4.1),
                                      ("Headlamp cross saddle"+hand,4.35 if index=="front" else 4.45),
                                      seat])
        for label,bore,r in [("upper inner",4.5,5.2),("upper outer",5.6,7.2),
                             ("lower inner",5.4,6.6),("lower outer",4.3,4.9)]:
            key="Lamp corner "+label
            lug=(key+" bracket"+hand,bore)
            rail=(("Front headlamp bridge" if label.startswith("upper") else "Front lamp lower rail")+hand,r)
            check(key+" adjuster"+hand,2,[lug,rail] if label.startswith("upper") else [rail,lug])

    lever=geometry["Hood safety lever"]
    require(lever.min_gap(geometry["Hood release tab"],10.)<3.,"Blade falls short of paddle")
    for part,z in [("Front upper tie bar",721.),("Bin shoulder cover L",788.)]:
        require((lever^geometry[part]).is_empty(),f"Lever blocked by {part}")
        for x in np.linspace(258.,265.,13):
            for y in np.linspace(-364.,-360.,7):
                a,b=(x,y,z-6.),(x,y,z+6.)
                rays+=2
                require(not geometry[part].ray_cast(a,b) and not lever.ray_cast(a,b),
                        f"Blade or slot discontinuity in {part} at {x}, {y}")
        # The preceding short rays begin inside the lever. Confirm it is
        # material here, rather than a missing blade.
        for y in (-364.,-362.,-360.):
            rays+=1
            hits=lever.ray_cast((241.,y,z),(278.,y,z))
            require(len(hits)==2 and hits[0].position[0]<258. and hits[-1].position[0]>265.,
                    f"Lever width at {part}")
    return dict(source_sha256=sha256(path),units="mm",fit_verified=False,
                scope="Digital assembly only. Locations and gaps unmeasured.",
                tunnels=tunnels,pins=rows,rays=rays)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder",type=Path)
    parser.add_argument("--out",type=Path)
    args=parser.parse_args()
    result=inspect(args.folder/"vehicle.glb")
    target=args.out or args.folder/"reports"/"lamp-carriers.json"
    target.parent.mkdir(parents=True,exist_ok=True)
    target.write_text(json.dumps(result,indent=2)+"\n")
    print(f"{len(result['pins'])} pins and {result['rays']} carrier checks passed.")
