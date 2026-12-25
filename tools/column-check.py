"""Verify the joint, hanger, seal and coupling sections of the static column study."""
from argparse import ArgumentParser
from functools import lru_cache
from pathlib import Path
import csv
import json
import numpy as np
import p2_geometry as geo
import manifold3d as man

if not __debug__:
    raise RuntimeError("This inspection needs enabled assertions")
parser=ArgumentParser(description=__doc__)
parser.add_argument("directory",type=Path)
parser.add_argument("--out",type=Path)
args=parser.parse_args()
vehicle=args.directory/"vehicle.glb"
folder=args.out or args.directory/"reports"/"column"
folder.mkdir(parents=True,exist_ok=True)
X,Y,Z=np.eye(3)
def axis(a):return np.array(a)/np.linalg.norm(a)
O=np.array([1056.,-210.,311.])
A=axis([.024,-.25,1.])
lean=np.deg2rad(4.)
R=np.array([[np.cos(lean),0,-np.sin(lean)],[0,1.,0],[np.sin(lean),0,np.cos(lean)]])
def dash(p):return np.array([1714.6,0.,930.05])+R@(p-np.array([1621.,0.,829.]))
H=dash(np.array([1783.,-375.,832.]))
B=axis([np.cos(np.deg2rad(23)),0,np.sin(np.deg2rad(23))])
P=O+A*182
Q=H-B*582
D=axis(Q-P)
S=axis([1,.024,.135])
C=P+D*(1172.2-P[0])/D[0]

motions=[]
parts={m.meta["component"]:m for m in geo.glb(vehicle)
       if m.meta["component"].startswith(("Column ","Steering ","Front Rack input"))
       or m.meta["component"] in {"Lower dashboard","Front bulkhead"}}
names=[k for k in parts if k.startswith("Column ")]
assert len(names)==53
@lru_cache(maxsize=None)
def mesh(k):
    return parts[k if k in parts else 'Column '+k]
@lru_cache(maxsize=None)
def solid(k):return mesh(k).solid()
def gap(i,j,limit=60):return solid(i).min_gap(solid(j),limit)
def rays(s,p,d,lo,hi):
    return np.array([(hit.position-p)@d for hit in s.ray_cast(p+d*lo,p+d*hi)])
def normal(d):
    seed=Z if abs(d[2])<.85 else Y
    u=axis(np.cross(d,seed));return u,np.cross(d,u)
def directions(d,n):
    u,v=normal(d)
    for k in range(n):
        t=2*np.pi*(k+.317)/n
        yield np.cos(t)*u+np.sin(t)*v
def rod(c,d,a,b,r):
    u,v=normal(d)
    return man.Manifold.cylinder(b-a,r,r,96).transform(np.array([u,v,d,c+a*d]).T)
# Digital contact pairs. Sample perpendicular to each installed pin axis.
# For tubes and cups the ray begins at their centre, then crosses two walls.
rows=[]
def section(key,inner,outer,p,d,ri,ro,*,tube=False,split=False,tol=.055):
    samples=[]
    left,right=solid(inner),solid(outer)
    for u in directions(d,96):
        a=rays(left,p,u,0,ri+1.65)
        b=rays(right,p,u,0,ro+1.25)
        i=1 if tube else 0
        assert len(a)>i,(key,a)
        if split:
            across=axis(np.cross(-A,D))
            # The socket has a 1.72 wide slot. Rays traversing this slot
            # may exit entirely or meet a slot wall at greater radius.
            if u@np.cross(across,-A)>0 and abs(u@across)*ro<.88:
                assert len(b)==0 or b[0]>ro-.015
                continue
        assert len(b),(key,a,b)
        samples.append((a[i],b[0],b[0]-a[i]))
    assert len(samples)>=(90 if split else 96)
    w=np.array(samples)
    lo,hi=w.min(0),w.max(0)
    assert max(abs(np.array([lo[0],hi[0]])-ri))<tol,(key,lo,hi)
    assert max(abs(np.array([lo[1],hi[1]])-ro))<tol,(key,lo,hi)
    assert lo[2]>.12 and hi[2]<2.2,(key,lo,hi)
    rows.append((key,mesh(inner).id,mesh(outer).id,*p,*d,len(samples),*lo[:2],*hi[:2],lo[2],hi[2],gap(inner,outer)))

def bore(key,p,d,a,b,r):
    bit=rod(p,d,a,b,r)
    o=solid(key)
    h=geo.common(o,bit)
    assert not h,(key,h)
    g=o.min_gap(bit,4.)
    assert .04<g<1.3,(key,g)
    motions.append(dict(body=mesh(key).id,zero_mm=p.tolist(),axis=d.tolist(),interval=[a,b],witness_radius_mm=r,minimum_mm=g))
def axes():
    for tag,a,b,c in [('lower',-A,D,P),('upper',-D,B,Q)]:
        i=axis(np.cross(a,b));j=axis(np.cross(b,i))
        assert abs(i@j)<1.e-10
        for label,d in [('input',i),('output',j)]:
            f=tag+' '+label+' fork'
            bore(f,c,d,-22,22,6.63)
            for letter,sign in [('A',-1),('B',1)]:
                t=d*sign
                cup=tag+' '+label+' cup '+letter
                k=tag+' '+label+' '+letter
                for depth in (12.2,17.5):
                    key=f'{k} {depth}'
                    section(key+' journal',tag+' cross',cup,c+t*depth,t,4.85,5.31)
                    section(key+' eye',cup,f,c+t*depth,t,6.62,6.95,tube=True)
                # Verify the pin extends well inside a blind cap.
                depths=rays(solid(cup),c,t,0,23)
                end=rays(solid(tag+' cross'),c,t,0,23)
                assert np.allclose(depths,[19.07,19.98],atol=.015) and np.allclose(end,[18.54],atol=.015)
    cap=axis(np.cross(-A,D))
    bolt=P-105*A+13.12*np.cross(cap,-A)
    for side in (1,-1):
        section('clamp split '+str(side),'input clamp screw','rack coupling',bolt+7.5*side*cap,cap,2.84,3.25)
    bore('rack coupling',bolt,cap,-20.,20.,2.9)
    section('input clamp lock','input clamp screw','input clamp nut',bolt-17*cap,cap,2.84,3.18)
    section('stub seat','Front Rack input stub','rack coupling',O+A*65,A,10,10.63,split=True,tol=.09)
    section('stub land','Front Rack input stub','rack coupling',O+A*79,A,8,8.55,split=True,tol=.09)
    section('rack lip','Front Rack input stub','rack wiper',O+A*56,A,10,10.58)
    section('coupler end','lower input fork','rack coupling',P-A*63,A,9.6,10.05)
    section('shaft entry','sliding sleeve','lower output fork',P+D*31,D,7.82,8.25)
    section('shaft exit','intermediate shaft','upper input fork',Q-D*31,D,7.82,8.25)
    section('wheel tang','wheel shaft','upper output fork',Q+B*31,B,7.84,8.25)
    section('front bearing','wheel shaft','front bearing',Q+B*59,B,9.94,10.43)
    section('rear bearing','wheel shaft','rear bearing',Q+B*459,B,10.2,10.64)
    section('wheel neck','wheel shaft','Steering neck',Q+B*498,B,9.98,10.75)
    section('wheel socket','wheel shaft','Steering spoke carrier',Q+B*540,B,10.17,10.75)
    bore('Steering neck',Q,B,470,532,10.2)
    bore('Steering spoke carrier',Q,B,527,554,10.2)
    for side,s in [('left',-1),('right',1)]:
        hanger=side+' hanger'
        for order,t in [('front',75.),('rear',130.)]:
            k=side+' '+order
            c=Q+B*t
            section(k+' hanger',k+' pivot',hanger,c+35.6*s*Y,Y,4.14,4.78)
            section(k+' jacket',k+' pivot','slotted jacket',c+28*s*Y,Y,4.14,4.76)
            bore(hanger,c,s*Y,32.,46.,4.3)
            x,y=(1300.,56.) if t==75 else (1437.,88.5)
            v=dash(np.array([x,H[1]+s*y,0]))
            for partname,z,ro,tag in [(hanger,737.,5.,'tab'),('Lower dashboard',744.,5.,'shelf'),(k+' shelf nut',752.,4.61,'lock')]:
                section(k+' '+tag,k+' shelf screw',partname,v+z*R[:,2],R[:,2],4.19,ro)
                bore(partname,v,R[:,2],734.,757.,4.27)
    up=np.cross(-Y,B)
    arm=Q+B*253-10*up
    section("adjuster bushing","lever support","slotted jacket",arm-28*Y,Y,5.63,6.14,tube=True)
    bore('slotted jacket',arm,-Y,20.,45.,5.81)
    for t in [179.,214.]:
        section("guide stop "+str(t),'guide stop','guide tube',Q+B*t-up*18.5,up,2.34,2.82)
        bore('guide tube',Q+B*t,up,-25.,-15.,2.46)
    bore('guide stop',Q+B*178-up*32.35,-Y,-6.,6.,3.01)
    for k,t,r in [('lever arm',37.,3.9),('lever support',26.,3.83)]:
        section('adjuster '+k,'lever pivot',k,arm-t*Y,Y,3.46,r)
        bore(k,arm,-Y,21.,44.,3.56)
axes()
# Measure the diaphragm on the round shoulder after the two flats.
section('diaphragm neck','intermediate shaft','diaphragm',C+D*45.74,D,9.68,10.33,tol=.09)
with open(folder/'pins.csv','w') as file:
    w=csv.writer(file)
    w.writerow('interface male female x y z dx dy dz rays male_min bore_min male_max bore_max clearance_min clearance_max part_gap'.split())
    w.writerows(rows)
print(len(rows),'installed sections,',sum(k[9] for k in rows),'radial pairs and',len(motions),'passage tests')

# Long member with anti-rotation flats. Scan full circumference between the
# ends of the nested section instead of assuming two concentric cylinders.
def flats():
    witnesses=[]
    for t in [80.2,95.,109.,121.,136.6,137.6,140.]:
        inner='intermediate shaft'
        outer='sliding sleeve' if t<137 else 'sleeve wiper'
        c=P+D*t
        for i,d in enumerate(directions(D,180)):
            mi=rays(solid(inner),c,d,0.,18.)
            mo=rays(solid(outer),c,d,0.,18.)
            assert len(mi)==1 and len(mo) in (2,4),(t,i,mi,mo)
            # A grazing ray can exit into a flute and hit its outer lip.
            if len(mo)==4:assert 71.7<=t<=121.4 and mo[1]>12.3
            gap=mo[0]-mi[0];wall=mo[1]-mo[0]
            assert 0.30<gap<.62 and wall>1.0,(t,i,mi,mo)
            witnesses.append([t,i,*mi,*mo[:2],gap,wall,len(mo)])
    with open(folder/'flats.csv','w') as f:
        w=csv.writer(f);w.writerow('depth ray male sleeve_inside sleeve_outside separation wall sleeve_crossings'.split())
        w.writerows(witnesses)
    v=np.array(witnesses)
    depths=rays(solid('intermediate shaft'),P,D,0.,np.linalg.norm(Q-P))
    sleeve=rays(solid('sliding sleeve'),P,D,0.,250)
    assert np.allclose(depths,[80.,np.linalg.norm(Q-P)-25.1],atol=.01)
    assert np.allclose(sleeve,[25.1,73],atol=.01)
    sleeve_end=max((mesh('sliding sleeve').vertices-P)@D)
    return dict(count=len(v),axial_overlap_mm=sleeve_end-depths[0],end_relief_mm=depths[0]-sleeve[1],
                min_radial_mm=v[:,5].min(),max_radial_mm=v[:,5].max(),minimum_wall_mm=v[:,6].min())

def seal():
    # Recovered from the two faces and the actual pierced panel in the GLB.
    out=[]
    for r in [33.5,34.,35.,36.,37.,38.]:
        for i,d in enumerate(directions(S,360)):
            p=C+r*d
            a=rays(solid("Front bulkhead"),p,S,-11.,11.)
            b=rays(solid("bulkhead grommet"),p,S,-11.,11.)
            assert len(a)==2 and len(b)==4,(i,a,b)
            out.append((r,i,*a,*b,a[0]-b[1],b[2]-a[1]))
    v=np.asarray(out)
    lo,hi=v[:,-2:].min(),v[:,-2:].max()
    assert lo>.35 and hi<1.1
    assert (v[:,5]-v[:,4]).min()>1.8 and (v[:,7]-v[:,6]).min()>1.8
    with open(folder/'lips.csv','w')as f:
        w=csv.writer(f);w.writerow("radius ray forward aft g1 g2 g3 g4 front_gap rear_gap".split())
        w.writerows(v)
    bore('Front bulkhead',C,S,-14.,14.,32.6)
    bore('bulkhead grommet',C,S,-8.,8.,25.7)
    # Check the diaphragm turns from sheet normal to shaft direction,
    # and its outlet does not cover or clip either upper fork.
    return dict(samples=len(out),minimum_normal_clearance_mm=lo,maximum_normal_clearance_mm=hi,
                edge_offset_range_mm=[v[:,2].min(),v[:,2].max()],pressing_min_mm=(v[:,3]-v[:,2]).min(),
                radial_gap_mm=gap('bulkhead grommet','Front bulkhead'),diaphragm_gap_mm=gap('diaphragm','intermediate shaft'))


# Rebuild the proximity graph using these actual meshes. The radial
# probes above are needed to distinguish engagement from mere proximity.
def chain():
    seen={"Front Rack input stub"}
    bounds={k:np.asarray(solid(k).bounding_box()).reshape(2,3) for k in parts}
    pending=list(seen)
    while pending:
        a=pending.pop()
        for b in parts.keys()-seen:
            if (np.any(bounds[a][0]>bounds[b][1]+.94) or
                np.any(bounds[b][0]>bounds[a][1]+.94)):
                continue
            if gap(a,b,1.)<=.94:
                seen.add(b)
                pending.append(b)
    assert all(k in seen for k in names+["Steering spoke carrier","Lower dashboard"]),parts.keys()-seen
    return sorted(mesh(k).id for k in seen)
stats=dict(fit_verified=False,vehicle_sha256=geo.sha256(vehicle),
           low_joint=P.tolist(),high_joint=Q.tolist(),bulkhead=C.tolist(),middle_length=np.linalg.norm(Q-P),
           static_axis_changes_deg=np.rad2deg(np.arccos([A@D,D@B,D@S])).tolist(),
           flats=flats(),seal=seal(),sockets=motions,linked_within_094_mm=chain(),
           sections=len(rows),radial_pairs=sum(k[9] for k in rows))
# All 96 rays are retained except the directions through the
# split coupling. Their count depends on the angle of the shaft.
assert {k[0]:k[9] for k in rows if k[9]!=96}=={"stub seat":94,"stub land":93}
assert stats["sections"]==72 and stats["radial_pairs"]==6907 and len(motions)==31
(folder/"joints.json").write_text(json.dumps(stats,indent=2,allow_nan=False)+'\n')
print('Static column and passage checks passed')
