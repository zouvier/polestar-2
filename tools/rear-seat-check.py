"""Read back the rear row in the C++ scene. Probe its joints, tray and through-load hatch.
All probes and clearances are in model millimetres. No physical fit or safety validation.
"""
import argparse
from functools import lru_cache
import json
from pathlib import Path
import runpy

import numpy as np
import p2_geometry as geo
from p2_geometry import require


rad=np.deg2rad(19.)
up=np.array([np.sin(rad),0.,np.cos(rad)])
along=np.array([np.cos(rad),0.,-np.sin(rad)])
Y=np.array([0.,1.,0.])
def local(d,y,h):return np.array([3086.5,y,652.])+along*d+up*h
def frame(pose,p):return pose[:3,:3]@p+pose[:3,3]


def keyed_foot(at,pin,foot,hand):
    # Keep all original 515.5 rays. Check the +X key, pocket and +Z
    # entry explicitly, including intact bore sectors on the other side.
    def expect(key,station,direction,radius):
        centre=local(0,hand*station,0)
        reach=radius+.24
        hits=at(key,0).ray_cast(centre,centre+direction*reach)
        actual=[h.distance*reach for h in hits]
        require(len(actual)==1 and abs(actual[0]-radius)<.065,
                f"Joint {key} at Y {hand*station}, radius {actual} versus {radius}")
    for a in np.arange(16)*(np.pi/8)+.071:
        direction=np.cos(a)*up+np.sin(a)*along
        x,_,z=direction
        # The fixed directions avoid the radiused corners. In the keyed
        # sector the flat tip is at X +7.8, the slot end at Z +8.35.
        tip=x>0 and abs(7.8*z)<.95*x
        pocket=min(x,z)*8.35 > -1.8
        gate=z>0 and abs(8.35*x)<1.45*z
        expect(pin,515.5,direction,7.8/x if tip else 5.9)
        expect(foot,515.5,direction,8.35 if pocket else 6.4)
        expect(pin,518.5,direction,5.9)
        expect(foot,518.5,direction,8.35/z if gate else 6.4)


def radial(at,fold):
    # Measure both endpoints of each radial comparison on the actual GLB
    # and demand stock, sleeve and pin are present in the same transverse slice.
    rows=[]
    def circle(label,c,axes,probes):
        for key,index,radii in probes:
            results=[]
            m=at(key,index)
            for a in np.arange(16)*(np.pi/8)+.071:
                direction=np.cos(a)*axes[0]+np.sin(a)*axes[1]
                v=m.ray_cast(c,c+direction*(max(radii)+.24))
                actual=[p.distance*(max(radii)+.24) for p in v]
                require(len(actual)==len(radii) and np.max(abs(np.asarray(actual)-radii))<.065,
                        f"Joint {key} at {index}, radius {actual} versus {radii}")
                results.append(actual)
            for i,r in enumerate(radii):
                ext=np.array(results)[:,i]
                rows.append(dict(joint=label,id=key,step=index,centre_mm=c.tolist(),
                                 nominal_mm=r,low_mm=ext.min(),high_mm=ext.max()))
    p='rear-seats-'
    for hand,s in [('l',-1),('r',1)]:
        suffix='-'+hand
        t='backrest-'+hand+'-'
        for j,y in [('divider',-127. if s<0 else -107.),('outboard',s*495.)]:
            k=p+'backrest-'+('common-pin' if j=='divider' else 'outboard-pin'+suffix)
            for step in (0,fold):
                circle(j,local(0,y,0),(up,along),[(k,0,[5.9]),(t+j+'-pivot-sleeve'+suffix,step,[6.4,8.83]),(t+'backrest-carrier'+suffix,step,[9.15])])
        pin=p+'backrest-outboard-pin'+suffix
        foot=p+'backrest-side-foot'+suffix
        # Both round lands remain inside the receiver. The stock 515.5
        # section now crosses a keyed shaft and a quarter-turn recess.
        circle('foot',local(0,s*512.,0),(up,along),[(pin,0,[5.9]),(foot,0,[6.4])])
        keyed_foot(at,pin,foot,s)
        circle('striker',local(43.,s*520.,312.),(up,along),[(p+'rear-catch-pin'+suffix,0,[5.3]),(p+'rear-catch-pocket'+suffix,0,[5.8])])
        a='backrest-r-armrest-pin'+suffix
        b='backrest-r-through-load-pin'+suffix
        for step in (0,100):
            circle('arm',local(-30,10.+s*97.,64),(up,along),[(a,0,[3.21]),('rear-armrest-armrest-knuckle'+suffix,step,[3.69,5.51]),('rear-armrest-centre-armrest',step,[5.87])])
            circle('cover',local(89,19.+s*66.,80),(up,along),[(b,0,[2.3]),('ski-hatch-through-load-door',step,[2.76])])
        # Sections perpendicular to each curved post at three fixed
        # guide heights. The telescope follows a circular arc on the car.
        for step in (0,50,100):
            for h in (414.,445.,469.):
                theta=np.arcsin((h-302.)/850.)
                n=along*np.cos(theta)+up*np.sin(theta)
                centre=local(50.-850.*(1.-np.cos(theta)),53*s,h)
                circle('centre post',centre,(Y,n),[
                    ('centre-restraint-centre-stay'+suffix,step,[4.45,6.]),
                    ('backrest-r-centre-post-guide'+suffix,0,[6.46,8.45]),
                    ('backrest-r-backrest-carrier-r',0,[9.])])
        circle('arm seat',local(-30.,10.+s*114.,64.),(up,along),[(a,0,[3.21]),('backrest-r-armrest-bearing'+suffix,0,[3.69])])
        circle('cover seat',local(89.,19.+s*54.5,80.),(up,along),[(b,0,[2.3]),('backrest-r-through-load-bezel',0,[2.76])])
        for y,z,key in [(271.,'inboard','inner'),(393.,'outboard','outer')]:
            post=t+'rear-stay-'+z+suffix
            circle('outer post',local(29.65,s*y,445.),(Y,along),[(post,0,[6.]),(t+key+'-head-guide'+suffix,0,[6.46,8.45]),(t+'backrest-carrier'+suffix,0,[9.])])
            circle('post cap',local(29.65,s*y,507.),(Y,along),[(post,0,[6.]),(t+'rear-head-restraint'+suffix,0,[6.5])])
        circle('centre clevis',local(0.,161.+27.*s,0.),(up,along),[(p+'centre-belt-link',0,[3.4]),(p+'centre-belt-clevis'+suffix,0,[3.82])])
    circle('centre link',local(0.,161.,0.),(up,along),[(p+'centre-belt-link',0,[3.4]),('backrest-r-centre-belt-shoe',0,[3.82])])
    circle('divider seat',local(0.,-118.,0.),(up,along),[(p+'backrest-common-pin',0,[5.9]),(p+'backrest-divider-foot',0,[6.4])])
    return rows


def middle(T,at,fold):
    # Check the supplied keys against the nominal arc in the installed
    # frame. A straight 71 mm slide must bind in the receiving guide.
    orbit=local(-800.,0.,302.)
    angles=np.arange(101)*.71/850.
    radius=850.*(np.outer(np.cos(angles),along)+np.outer(np.sin(angles),up))
    observed=T["passage/head"]@np.r_[local(50.,0.,302.),1.]
    peak=float(np.max(np.linalg.norm(observed[:,:3]-orbit-radius,axis=1)))
    require(peak<.001,f"Straight or displaced middle restraint {peak:g}")
    rows=[]
    for hand in 'lr':
        key='centre-restraint-centre-stay-'+hand
        guide=at('backrest-r-centre-post-guide-'+hand,0)
        gaps=[at(key,i).min_gap(guide,.65) for i in range(101)]
        require(.40<min(gaps)<=max(gaps)<.49,"Middle restraint binding or loose")
        hit=geo.common(at(key,0).translate(71.*up),guide)
        require(hit and hit["volume_mm3"]>1.,"Straight slide negative control")
        rows.append(dict(post=key,min_mm=min(gaps),max_mm=max(gaps),straight_slide=hit))
    # Check every supplied angle from upright to fully folded.
    def folded(k,i):
        return at(k,0).transform(T['backrest-r'][i,:3])
    gap=(24.,)
    for key in ('centre-head-restraint','centre-restraint-piping','centre-restraint-face'):
        for i in range(fold+1):
            moved=folded('centre-restraint-'+key,i)
            if moved.bounding_box()[0]>2601.:continue
            for s in 'lr':
                dial='centre-console-outlet-thumbwheel-'+s
                g=moved.min_gap(at(dial,0),24.)
                if g<gap[0]:gap=g,key,dial,i
    require(5.<gap[0]<15.,f"Headrest to rear console {gap}")
    old=folded('centre-restraint-centre-head-restraint',fold).translate((-62.,0.,0.))
    hit=geo.common(old,at('centre-console-rear-vents',0))
    require(hit and hit["volume_mm3"]>1.,"Overlong cushion negative control")
    return dict(poses=101,arc_deviation_mm=peak,guides=rows,fold_samples=fold+1,vent_dial_min_mm=gap[0],
                pad=gap[1],dial=gap[2],angle_deg=gap[3],overlong_control=hit)


def check(root):
    vehicle=root/"vehicle.glb"
    control=root/"reports"/"motion.json"
    doc=json.loads(control.read_text())
    fold=len(doc["tracks"]["backrest-l"])-1
    require(fold == 108 and len(doc["tracks"]["backrest-r"])==fold+1,"Rear fold stroke")
    T=runpy.run_path(str(Path(__file__).with_name("motion-check.py")))["read_keys"](doc)
    scene={p.id:p for p in geo.glb(vehicle)}
    groups={"Rear seats","Backrest L","Backrest R","Centre restraint","Rear armrest","Ski hatch"}
    rear={p.id for p in scene.values() if p.meta["class"] in groups}
    returns={"rear-seats-middle-cushion-apron"} | {
        f"rear-seats-bench-{area}-apron-{side}"
        for area in ("nose","inner-bolster","inner-wrap","outer-bolster","outer-wrap") for side in "lr"
    }
    require(returns <= rear and len(rear-returns)==203,"Rear subassembly incomplete")
    require(all(not scene[k].track for k in returns),"Rear cushion trim must remain on the fixed bench")
    # Broad rejection uses the eight corners of each *transformed* bounding box.
    # A tilted volume may project beyond either unrotated endpoint.
    ids=list(scene)
    tracks={k:p.track for k,p in scene.items()}
    limits=np.array([[p.vertices.min(0),p.vertices.max(0)] for p in scene.values()])
    centres=limits.mean(axis=1)
    spans=(limits[:,1]-limits[:,0])/2
    from_track={t:np.flatnonzero(np.array(list(tracks.values()))==t) for t in sorted(set(tracks.values()))}

    @lru_cache(None)
    def installed(key):
        return scene[key].solid()

    @lru_cache(256)
    def at(key,index):
        m=installed(key)
        return m.transform(T[tracks[key]][index,:3]) if index else m

    def gauge(tool,label,step,small=0,front=0,expected=(),head_down=False,near_limit=False):
        hits=set()
        lowest=(float("inf"),"")
        require(not small or front<=40,"Prohibited folded-seat pose")
        lo,hi=np.array(tool.bounding_box()).reshape(2,3)
        for track,picks in from_track.items():
            index=0
            if track.startswith("passage"):
                index=0 if head_down and track=="passage/head" else step
            elif track=="backrest-l":
                index=small
            elif track.startswith("front-seat-"):
                index=front
            mat=T[track][index]
            c=centres[picks]@mat[:3,:3].T+mat[:3,3]
            r=spans[picks]@np.abs(mat[:3,:3]).T
            nearby=((c+r>=lo-12.) & (c-r<=hi+12.)).all(axis=1)
            for n in picks[nearby]:
                key=ids[n]
                m=at(key,index)
                if geo.common(tool,m):
                    hits.add(key)
                lowest=min(lowest,(tool.min_gap(m,12.),key))
        gap,nearest=lowest
        if expected:
            require(set(expected)<=hits,f"{label} negative control missed {set(expected)-hits}")
        elif near_limit:
            require(not hits and .02<gap<.06,f"Corner sensitivity changed {lowest}")
        else:
            require(not hits and .1<gap<12.,f"{label} blocked {hits}, closest {lowest}")
        return dict(gauge=label,passage=step,small_fold=small,front_seat=front,head_held_down=head_down,
                    gap_mm=gap,nearest=nearest,near_limit=near_limit,negative_control=bool(expected),obstructed_by=sorted(hits))

    radii=radial(at,fold)
    deviation=max(max(abs(d[i]-d["nominal_mm"]) for i in ("low_mm","high_mm")) for d in radii)
    # Same rear station and section for both lengths. Keep the earlier
    # positive inclinations. Tip the front down by a tenth of a degree
    # to check sensitivity to the height of the console pad.
    def board(width=154.,y=19.,length=1600.,pitch=0.):
        pivot=3220.
        return (geo.man.Manifold.cube((length,width,160.),True)
                .translate((4062.5-length/2.-pivot,y,0.))
                .rotate((0.,pitch,0.)).translate((pivot,0.,851.)))

    tool=board()
    poses=((0,0),(0,100),(fold,40))
    checks=[gauge(tool,'1600 mm level',100,split,travel) for split,travel in poses]
    for pitch in (-.1,0.,.1,1.,1.25,2.):
        for split,travel in poses:
            checks.append(gauge(board(length=1800.,pitch=pitch),
                f'1800 mm, pitch {pitch:g} deg',100,split,travel,
                expected=['centre-console-armrest-insert'] if pitch<0. else []))
            if pitch==0.:
                require(.59<checks[-1]['gap_mm']<.61 and checks[-1]['nearest']=='centre-console-armrest-insert','Unexpected level through-load height')
    checks.append(gauge(tool,"hypothetical head down",100,expected=("centre-restraint-centre-stay-l","centre-restraint-centre-stay-r"),head_down=True))
    checks.append(gauge(tool,'opening negative control',0,expected=('rear-armrest-centre-armrest','ski-hatch-through-load-door')))
    old=board(170.,0.)
    checks.append(gauge(old,"oversize, off centre",100,expected=["backrest-r-through-load-bezel"]))
    for s in (-1,1):
        loc=frame(T['passage'][100],local(-29.,10.+48.*s,335.))
        for radius in [29.,34.]:
            cup=geo.man.Manifold.cylinder(95.,radius,radius,80).translate(loc)
            checks.append(gauge(cup,f'cup R{radius} y{loc[1]}',100,expected=[] if radius<30 else ['rear-armrest-rear-cup-tip-grip-'+('l' if s<0 else 'r')]))

    for y,width,blocked in [(19.,164.,False),(19.,166.,False),(19.,168.,True),(0.,154.,True)]:
        g=board(width,y)
        checks.append(gauge(g,f"{width} mm at Y {y}",100,
                            expected=["backrest-r-through-load-bezel"] if blocked else [],near_limit=width==166.))
    require(len(radii)==194 and all(5.14<d["gap_mm"]<5.22 for d in checks[:3]),
            "Joint count or hatch position changed")
    return dict(fit_verified=False,scope=__doc__,sha256=geo.sha256(vehicle),keys_sha256=geo.sha256(control),
                rays_per_slice=16,peak_delta_mm=deviation,radii=radii,gauges=checks,centre_restraint=middle(T,at,fold))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    parser.add_argument("--out",type=Path)
    args=parser.parse_args()
    result=check(args.root)
    out=args.out or args.root/"reports"/"rear-seat-check.json"
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(result,indent=2,allow_nan=False)+"\n")
    print(len(result["radii"]),"joint radii and",len(result["gauges"]),"rear seat gauges passed")
