"""Compare two exports from the same patch model on a reproducible grid of axial rays."""
import argparse
from pathlib import Path
import json
import numpy as np
import trimesh
from OCP.gp import gp_Pnt, gp_Dir, gp_Lin
from OCP.STEPControl import STEPControl_Reader
from OCP.IFSelect import IFSelect_RetDone
from OCP.IntCurvesFace import IntCurvesFace_ShapeIntersector


def summary(samples):
    if not samples:
        return None
    d=np.array([v["delta_mm"] for v in samples])
    return {"count":len(samples),"rms_mm":float(np.mean(d*d)**.5),
            "p95_absolute_mm":float(np.percentile(np.abs(d),95)),
            "max_absolute_mm":float(max(np.abs(d))),
            "worst_sample":samples[int(np.argmax(np.abs(d)))]}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    root=parser.parse_args().root
    reader=STEPControl_Reader()
    if reader.ReadFile(str(root/"cad/base-envelope.step"))!=IFSelect_RetDone or reader.TransferRoots()!=1:
        raise RuntimeError("Expected a single CAD envelope")
    caster=IntCurvesFace_ShapeIntersector()
    caster.Load(reader.OneShape(),1e-7)
    mesh=trimesh.load_mesh(root/"layers/base-envelope-mm.stl")
    report={"scope":"Internal CAD-to-STL agreement of the bare body only. No physical surface comparison.",
            "method":"First intersection along each named axis. Positive means STL is farther outward. Grazing rays amplify tessellation differences.",
            "sampling":"101 mm rectangular grid. X starts at 42, Y at -880 and Z at 191 mm.",
            "views":{}}
    all_hits=[]
    unmatched=[]
    intervals=[range(42,4606,101),range(-880,905,101),range(191,1470,101)]
    for axis,names in enumerate([("front","rear"),("left","right"),("bottom","top")]):
        for side,name in zip((-1,1),names):
            direction=np.zeros(3)
            direction[axis]=-side
            rows=[]
            for a in intervals[(axis+1)%3]:
                for b in intervals[(axis+2)%3]:
                    rows.append(np.roll([6000.*side,a,b],axis))
            origins=np.array(rows)
            points,ids,faces=mesh.ray.intersects_location(origins,np.tile(direction,(len(rows),1)),multiple_hits=False)
            stl={int(i):(p,float(abs(np.dot(direction,mesh.face_normals[f])))) for p,i,f in zip(points,ids,faces)}
            samples=[]
            for i,ray in enumerate(rows):
                caster.Perform(gp_Lin(gp_Pnt(*ray),gp_Dir(*direction)),0.,12000.)
                if not caster.IsDone():
                    raise RuntimeError("Intersection failed")
                if (i in stl)!=bool(caster.NbPnt()):
                    unmatched.append({"view":name,"origin":ray.tolist(),"hit":"STL" if i in stl else "STEP"})
                elif i in stl:
                    p,c=stl[i]
                    t=min(caster.WParameter(j+1) for j in range(caster.NbPnt()))
                    samples.append({"view":name,"stl_point_mm":p.tolist(),"abs_cos_normal":c,
                                    "delta_mm":float(t-np.dot(p-ray,direction))})
            report["views"][name]={"rays":len(rows),"hits":summary(samples)}
            all_hits.extend(samples)
            print(name,len(rows),summary(samples)["rms_mm"],summary(samples)["max_absolute_mm"],flush=True)
    report["one_sided_misses"]=unmatched
    report["all_matching_hits"]=summary(all_hits)
    report["incidence_within_60_deg"]=summary([v for v in all_hits if v["abs_cos_normal"]>=.5])
    (root/"reports/representation.json").write_text(json.dumps(report,indent=2,allow_nan=False)+"\n")
    print("Unmatched",len(unmatched),"of",sum(v["rays"] for v in report["views"].values()))
    print(report["incidence_within_60_deg"])


if __name__=="__main__":
    main()
