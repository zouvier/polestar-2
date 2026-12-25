"""Trace the model's separate fasteners through both rear wheel assemblies.

This is a check of the static geometry. It does not establish suspension
travel or dimensional agreement with any production car.
"""
import argparse
import json
import math
from pathlib import Path
import numpy as np
from p2_geometry import glb, require, sha256

X,Y,Z=np.eye(3)
eye=(-.012535431267,.99663738682,.080973959762)
# Stud, centre along shaft, direction, length of local window, bore host
# labels and the two cheeks (if they are separate from the tube itself).
checks=[
 ('lower-damper',(3714,643,286),eye,45,['damper-eye-sleeve','damper-eye-bush','damper-extension','lower-spring-arm'],'lower-spring-arm'),
 ('lower-pivot',(3766.8,164,243),X,45,['lower-pivot-sleeve','lower-pivot-bush','lower-spring-arm','@apron-clevis'],'@apron-clevis'),
 ('spring-fork',(3666,705,244),X,45,['spring-fork-sleeve','spring-fork-bush','upright','lower-spring-arm'],'lower-spring-arm'),
 ('blade-leading',(3193,534,279),Y,43,['blade-leading-sleeve','blade-leading-bush','forward-link-arm','blade-front-bracket','blade-outer-cover'],'blade-front-bracket'),
 ('blade-upper',(3440,655,353),Y,36,['forward-link-arm','upright'],None),
 ('blade-lower',(3447,655,254),Y,36,['forward-link-arm','upright'],None),
 ('drop-link-upper',(3537,570,364),X,56,['stabilizer-drop-link','drop-link-upper-sleeve','drop-link-upper-shoulder','camber-link'],None),
 ('drop-link-lower',(3516,570,219),Y,46,['stabilizer-drop-link','drop-link-lower-sleeve','drop-link-lower-shoulder','stabilizer'],None)]
for title,p in [('camber-inner',(3481,393,397)),('camber-outer',(3504,694,475)),
                ('toe-inner',(3462,400,280)),('toe-outer',(3478,690,301))]:
    lug='@'+title+'-yoke' if title.endswith('inner') else 'upright'
    checks.append((title,p,X,42,[title+'-sleeve',title+'-bush',title.split('-')[0]+'-link',lug],lug))
for row,p,beam in [('forward',(3369,472,355),'front'),('aft',(3857,472,380),'rear')]:
    name='@'+row+'-rail'
    checks.append((name,p,Z,75,[name+'-'+a for a in ['sleeve','liner','bush','cup','face-ring']]+['@cradle-'+beam+'-crossmember'],None))
def test(mode,store,label,o,unit,lim,through,clevis,side):
    def solid(n):
        k=('subframes-rear-' if n.startswith('@') else 'suspension-rear-')+n.lstrip('@')
        if n!='stabilizer' and 'crossmember' not in n:k+='-'+side
        return store[k]
    reflect=np.array([1,1 if side=='r' else -1,1])
    p=np.array(o)*reflect;axis=np.array(unit)*reflect
    axis/=np.linalg.norm(axis)
    h=Z if abs(axis[2])<.9 else X
    v=h-axis*np.dot(h,axis);v/=np.linalg.norm(v);u=np.cross(v,axis)
    def hits(k,r,angle,window=lim):
        c=p+r*(np.cos(angle)*u+np.sin(angle)*v)
        H=solid(k).ray_cast(c-axis*window,c+axis*window)
        return np.array([np.dot(a.position-c,axis) for a in H])
    stud=label+('-stud' if label.endswith('rail') else '-pin')
    sleeve=through[0]
    station=hits(stud,1.1,.377)
    require(len(station)==2 and station[0]<0<station[1],str((label,station)))
    for name in through:
        for k in range(8):
            q=hits(name,4.75,.347+math.pi*k/4,1700.)
            # Both endpoints outside. Test solid intervals including any
            # that contain the entire pin span, ignoring features beyond it.
            require(len(q)%2==0 and np.all(np.diff(q)>0),str((label,name,q)))
            require(not np.any((q[::2]<station[1]) & (q[1::2]>station[0])),str((mode,label,name,q)))
    if label in ('blade-lower','blade-upper'):
        # The clearance rays alone would also pass if either landing was
        # missing. Find both faces around the shank and the small reveal.
        for k in range(16):
            angle=.371+math.pi*k/8
            arm=hits('forward-link-arm',10.8,angle)
            seat=hits('upright',10.8,angle,160.)
            require(len(arm)==2 and len(seat)>=2 and 6.9<arm[1]-arm[0]<7.1
                    and .70<seat[0]-arm[1]<.80 and seat[1]-seat[0]>19.
                    and station[0]<arm[0] and station[1]>seat[0]+18.,
                    str((label,arm,seat,station)))
    cheeks=[None]*4
    if clevis:
        q=hits(clevis,8.43,1.346)
        q=q[(q>station[0])&(q<station[1])]
        require(len(q)==4 and q[1]<0<q[2],str((label,q)))
        cheeks=list(q)
        body=hits(sleeve,7.75,.37)
        require(len(body)==2 and q[1]<body[0]<0<body[1]<q[2],str((label,q,body)))
    return [mode,side,label.lstrip('@'),len(through),*station,*cheeks]

def inspect(path):
    solids={p.id:p.solid() for p in glb(path)
            if p.id.startswith(("subframes-rear-","suspension-rear-"))}
    results=[]
    for side in ("l","r"):
        for check in checks:
            _,_,label,n,a,b,*cheeks=test("decoded",solids,*check,side)
            results.append(dict(joint=label,side=side,hosts=n,span_mm=[a,b],
                                cheeks_mm=cheeks if cheeks[0] is not None else None))
    return dict(vehicle_sha256=sha256(path),samples=sum(r["hosts"] for r in results)*8,
                blade_land_rays=2*16*sum(r["joint"] in ("blade-lower","blade-upper") for r in results),
                split_clevises=sum(r["cheeks_mm"] is not None for r in results),pins=results)

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    parser.add_argument("--out",type=Path)
    args=parser.parse_args()
    data=inspect(args.root/"vehicle.glb")
    if args.out:
        args.out.write_text(json.dumps(data,indent=2)+"\n",encoding="utf8")
    print(len(data["pins"]),"pins,",data["samples"],"bore samples and",
          data["split_clevises"],"split clevises passed.")
