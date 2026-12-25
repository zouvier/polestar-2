"""Inspect stationary front webbing from the assembled GLB. No real restraint data."""
import argparse
import json
from pathlib import Path
import numpy as np
import p2_geometry as geo
from p2_geometry import require

X,Y,Z=np.eye(3)


def rays(shape,p,axis,a,b):
    return np.array([a+(b-a)*h.distance for h in shape.ray_cast(p+a*axis,p+b*axis)])


def check_side(scene,side):
    tag=' '+side
    n=Y if side=='R' else -Y
    selected={name.removesuffix(tag):p for name,p in scene.items() if name.endswith(tag)}
    webparts=[p for p in selected.values() if p.meta["assembly"]=="Front belt"+tag]
    require(len(webparts)==40 and all(not p.track for p in webparts),"Parked belt grouping "+side)
    shapes={k.removeprefix("Post belt "):p.solid() for k,p in selected.items()}
    require(all(len(s.decompose())==1 for s in shapes.values()),"Disconnected belt part "+side)
    face="B jamb facing"
    inner="B pillar inner"
    hardware=[
        ("lower reel bolt",2416,346,5.77,7.65,["reel carrier",face,"reel lower bush",inner]),
        ("upper reel bolt",2425,533,3.58,5.62,["reel carrier","reel upper land",face,"reel upper bush",inner]),
        ("heel bolt",2468,355,5.2,6.94,["lower eye","heel spacer",face,"heel bush",inner]),
        ("middle guide front bolt",2452,940,3.22,5.26,["middle guide",face,"middle front bush",inner]),
        ("middle guide aft bolt",2482,940,3.22,5.26,["middle guide",face,"middle aft bush",inner]),
        ("guide pivot",2516,1185,4.82,6.79,["guide yoke","guide collar","upper carriage","upper runner","lower track boss",face]),
        ("runner bolt",2516,1263,5.,6.95,["runner washer","upper runner","runner support",face,"runner bush",inner])]
    probes=[]
    for name,x,z,r,land,stack in hardware:
        p=x*X+z*Z
        stem=shapes[name]
        a,b=rays(stem,p+.1*X,n,480.,740.)
        ring=[]
        for angle in (np.arange(36)+.3184)*(2.*np.pi/36):
            u=X*np.cos(angle)+Z*np.sin(angle)
            previous=a
            gaps=[]
            for host in stack:
                wall=rays(shapes[host],p+u*land,n,480.,740.)
                require(len(wall)==2 and wall[0]>previous and wall[1]<b,
                        f"{name} stack order at {host}, {angle}, {wall}, {previous}")
                require(not len(rays(shapes[host],p+u*(r+.12),n,a,b)),f"{name} edge blocked at {host}")
                gaps.append(wall[0]-previous)
                previous=wall[1]
            ring.append(gaps+[b-previous])
        for host in stack:
            require(geo.common(shapes[host],stem) is None,f"Crossed {name} and {host}")
        require(geo.common(stem.translate(4.*n),shapes[stack[0]]) is not None,"Head passes through "+name)
        probes.append(dict(name=name,stack=stack,sections=len(ring),length_mm=b-a,
                           minimum_axial_clearances_mm=np.array(ring).min(axis=0).tolist()))
    web=shapes["Gold webbing"]
    path={}
    for name,limit in [("winding",.55),("exit spindle",2.),("middle guide",2.4),("guide roller",.9),
                       ("Latch sleeve",.7),("end cross pin",.9),("Belt end",1.4)]:
        gap=web.min_gap(shapes[name],4.)
        require(.05<gap<limit,f"{side} ribbon misses {name}, {gap}")
        path[name]=gap
    for name in ("Latch plate","Latch sleeve","Belt guide","Upper B post trim","Lower B post trim"):
        require(shapes[name].genus()==1,"Missing pierced opening in "+name)
    # Where the tongue is parked, one ribbon passes through the rectangular
    # sleeve. An unobstructed ray through the tongue itself must see the web.
    tongue=2487.*X+676.*Z
    require(not len(rays(shapes["Latch plate"],tongue,n,618,647)) and
            len(rays(web,tongue,n,618.,647.))==2,"Blind aperture "+side)
    p=2487.*X+632.*n
    z=rays(shapes["Latch sleeve"],p,Z,696,731)
    crossings=rays(web,p,Z,696,731)
    require(len(z)==4 and len(crossings)==2 and z[1]<crossings[0]<crossings[1]<z[2],
            f"Web misses slider on {side} {z} {crossings}")
    require(web.genus()==0 and .18<shapes["Belt adjuster"].min_gap(shapes["Belt guide"],2.)<.58,
            "Web or bezel engagement")
    return dict(side=side,pins=probes,web_gaps_mm=path)


def check(root):
    vehicle=root/"vehicle.glb"
    scene={p.meta["component"]:p for p in geo.glb(vehicle)
           if p.meta["assembly"].startswith("Front belt ") or p.meta["component"][:-2] in
           {"B pillar inner","B jamb facing","Upper B post trim","Lower B post trim"}}
    results=[check_side(scene,side) for side in "LR"]
    return dict(fit_verified=False,scope="Stationary model. No load, deployment or vehicle validation.",
                sha256=geo.sha256(vehicle),corners=results,
                probes=sum(p["sections"]*len(p["stack"]) for r in results for p in r["pins"]))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    parser.add_argument("--out",type=Path)
    args=parser.parse_args()
    report=check(args.root)
    out=args.out or args.root/"reports"/"front-belt-check.json"
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(report,indent=2,allow_nan=False)+"\n")
    print("14 static pins,",report["probes"],"annular probes and both webbing paths passed")
