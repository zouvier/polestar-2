"""Verify exported damper and liner connections directly on the assembly.

Infer the shaft axes from the end faces of each fastener, without importing
mount coordinates. A point near the centre need not prove that a passage
is clear around its perimeter. Test rings inside and outside each bore and
the axial sequence at every angle. The result verifies model topology only.
"""
from pathlib import Path
import argparse
import json
import numpy as np
from p2_geometry import glb, require, sha256


def unit(v):
    return v / np.linalg.norm(v)


def screw_axis(part, sign, axis):
    a, b, c = part.vertices[part.faces].transpose(1,0,2)
    faces = np.cross(b-a, c-a)
    sizes = np.linalg.norm(faces, axis=1)
    # Determine the tip plane from a broad end facet. Z for the
    # forward towers, Y at the rear. Refine using its entire rim.
    f = np.argmax(sizes * (np.abs(faces[:,axis]) > .945 * sizes))
    guess = unit(faces[f]) * sign * np.sign(faces[f,axis])
    y = part.vertices @ guess
    tip = np.unique(part.vertices[y-y.min()<.14],axis=0)
    require(len(tip)>=16, f"Missing screw tip on {part.id}")
    origin = tip.mean(axis=0)
    _,_,vt = np.linalg.svd(tip-origin,full_matrices=False)
    d = vt[-1] * sign * np.sign(vt[-1,axis])
    require(np.ptp(np.linalg.norm(tip-origin,axis=1)) < .005, f"Uncertain tip on {part.id}")
    return origin, d, ((part.vertices-origin)@d).max()


def inspect(path):
    parts = {}
    for p in glb(path):
        label = p.meta["component"]
        if label.startswith(("Rear liner ", "Rear Damper ", "Rear damper tower ", "Rear Upper shock bracket ",
                             "Front Tower screw ", "Front Tower insert ", "Front damper tower ")):
            require(label not in parts,f"Duplicated {label}")
            parts[label]=p
    bodies={n:p.solid() for n,p in parts.items()}
    rays=0
    reports=[]
    for hand,s in (("R",1),("L",-1)):
        fasteners=[]
        for position in ("forward","aft"):
            key="Rear liner "+position+" flap "
            fasteners.append((key+"screw "+hand,s,1,
                              [("Rear liner",3.57),(key+"spacer",3.47),
                               ("Rear liner access flap",3.57)]))
            key="Rear Damper "+position+" "
            fasteners.append((key+"screw "+hand,s,1,
                              [(key+"ferrule",5.35),("Rear damper tower",5.8),
                               ("Rear Upper shock bracket",5.82)]))
        for i in range(1,4):
            fasteners.append((f"Front Tower screw {i} {hand}",1,2,
                              [(f"Front Tower insert {i}",4.5),("Front damper tower",5.5)]))
        for screw,sign,axis,layers in fasteners:
            tip,d,end=screw_axis(parts[screw],sign,axis)
            a=unit(np.cross(d,[1.,0.,0.]))
            b=np.cross(d,a)
            previous=np.full(48,-4.)
            checks=[]
            for base,r in layers:
                layer = base+" "+hand
                obj = bodies[layer]
                require((obj ^ bodies[screw]).is_empty(), f"Blocked {layer} for {screw}")
                gap=obj.min_gap(bodies[screw],9.)
                require(.15 < gap < 2.1, f"Excessive or insufficient gap to {layer} for {screw}")
                faces=[]
                for i,theta in enumerate((np.arange(48)+.27)*(2*np.pi/48)):
                    radial = a*np.cos(theta)+b*np.sin(theta)
                    for radius,opened in ((r-.19,True),(r+.25,False)):
                        center = tip+radial*radius
                        hits=obj.ray_cast(center-d*4.,center+d*end)
                        rays+=1
                        require(len(hits)==(0 if opened else 2),
                                f"Bad aperture on {layer} for {screw}, ring {radius}, angle {i}")
                        if hits:
                            start,finish=[float((hit.position-tip)@d) for hit in hits]
                            require(previous[i]<start<finish<end,
                                    f"Bad stack at {layer} for {screw}, direction {i}")
                            previous[i]=finish
                            faces.append([start,finish])
                face_in,face_out=np.asarray(faces).T
                checks.append(dict(part=layer,minimum_wall_along_shaft_mm=round(float(np.min(face_out-face_in)),4),
                                   minimum_gap_to_screw_mm=round(gap,4)))
            reports.append(dict(fastener=screw,checked=checks))
    return dict(source_sha256=sha256(path),units="mm",fit_verified=False,
                scope="Static digital fastener and layer test. No original body or load information.",
                rays=rays,joints=reports)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder",type=Path)
    parser.add_argument("--out",type=Path)
    args=parser.parse_args()
    result=inspect(args.folder/"vehicle.glb")
    target=args.out or args.folder/"reports"/"damper-joints.json"
    target.parent.mkdir(parents=True,exist_ok=True)
    target.write_text(json.dumps(result,indent=2)+"\n")
    print(f"{len(result['joints'])} fasteners and {result['rays']} aperture rays passed.")
