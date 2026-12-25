"""Installed contact rings and deliberate misalignment controls, from decoded solids.
All coordinates and probe dimensions describe this reconstruction only.
"""
from argparse import ArgumentParser
from pathlib import Path
import csv
import json
import runpy
import numpy as np
import manifold3d as man
import p2_geometry as geo
from functools import lru_cache

if not __debug__:
    raise RuntimeError("This inspection needs enabled assertions")
parser = ArgumentParser(description=__doc__)
parser.add_argument("directory",type=Path)
parser.add_argument("--out",type=Path)
args = parser.parse_args()
vehicle = args.directory/"vehicle.glb"
folder = args.out or args.directory/"reports"/"brake-mounts"
folder.mkdir(parents=True,exist_ok=True)
X,Y,Z=np.eye(3)

def unit(q):return q/np.linalg.norm(q)
def axle(ax):
    return np.array([860.,851.,345.] if ax=='front' else [3595.,853.5,345.])
def center(ax,high):
    if ax=='front':return np.array([-74.,-98.,100.] if high else [-105.,-98.,-54.])+axle(ax)
    u=66 if high else -66
    c,s=np.cos(np.pi/5),np.sin(np.pi/5)
    return np.array([94*c-u*s,-87.,94*s+u*c])+axle(ax)
def strut():
    a,b=map(np.deg2rad,(5,14))
    up=np.array([np.sin(a)*np.cos(b),-np.sin(b),np.cos(a)*np.cos(b)])
    aft=unit(np.array([up[2],0.,-up[0]]))
    return np.array([858.,660.,309.]),aft,np.cross(up,aft),up
def key(ax,suffix,side):
    cls='suspension' if suffix.startswith(('upright','bearing-','brake-hose')) else 'brakes'
    return cls+'-'+ax+'-'+suffix+'-'+side
def ray(s,p,d,a,b):
    return np.array([a+(b-a)*h.distance for h in s.ray_cast(p+a*d,p+b*d)])
def one(s,p,d,a,b):
    q=ray(s,p,d,a,b)
    assert len(q)==1,(p,d,a,b,q)
    return q[0]
def verify(samples,want,tolerance):
    a=np.array(samples)
    assert len(a.ravel())>0 and np.max(abs(a-want))<tolerance,(np.min(a),np.max(a),want)
def rings(n=36):
    a=2*np.pi*(np.arange(n)+.1912)/n
    return np.outer(np.cos(a),X)+np.outer(np.sin(a),Z)
def overlap(q,h,v):
    result=geo.common(q.translate(v),h)
    return result["volume_mm3"] if result else 0.
def power(ax,name,bolt,cavity,p,y,lo,step,turns,r,depth,clearance,direction):
    data=[]
    for v in np.arange(.5,turns-.499,1/12):
        ctr=p+y*(lo+step*v)
        for d in rings(24):
            a=one(bolt,ctr,d,r-.45,r+depth+.2)
            b=one(cavity,ctr,d,r-.45,r+depth+clearance+.2)
            data.append([a,b,b-a])
    q=np.array(data)
    verify(q[:,2],clearance,.028)
    assert np.ptp(q[:,0])>.9*depth
    captured=overlap(bolt,cavity,y*direction*step*.5)
    assert captured>1.,(name,captured)
    return [ax,name,len(q),*q.min(0),*q.max(0),bolt.min_gap(cavity,2.),step*.5*direction,captured]
def save(filename,header,rows):
    with (folder/(filename+'.csv')).open('w',newline='') as f:
        w=csv.writer(f);w.writerow(header.split());w.writerows(rows)
def probe(pin,p,y,boxes,get):
    # A straight tool envelope in the model. Probe the occupied interval
    # with the complete assembly and exclude only the pin being serviced.
    orient=np.column_stack([X,np.cross(y,X),y,p-79.*y])
    def gauge(r):
        return man.Manifold.cylinder(48.1,r,r,96).transform(orient)
    v=np.array(gauge(64.).bounding_box())
    near=[k for k,q in boxes.items() if k!=pin and
          np.all(v[:3]<=q[3:]) and np.all(q[:3]<=v[3:])]
    def hits(r):
        cylinder=gauge(r)
        return [k for k in near if geo.common(cylinder,get(k))]
    assert not hits(11.),pin
    r13=hits(13.)
    if r13:
        lo,hi,block=11.,13.,r13
    else:
        lo,hi,block=13.,64.,hits(64.)
    if not block:return [pin,hi,None,"none through tested limit"]
    while hi-lo>.01:
        mid=(lo+hi)/2.
        q=hits(mid)
        if q:hi,block=mid,q
        else:lo=mid
    return [pin,lo,hi,' '.join(block)]


def main():
    digest=geo.sha256(vehicle)
    file=args.directory/'reports'/'wheel-end-check.json'
    report=json.loads(file.read_text()) if file.is_file() else {}
    if report.get('glb_sha256')!=digest:
        report=runpy.run_path(str(Path(__file__).with_name('wheel-end-check.py')))['run'](vehicle)
    parts={m.id:m for m in geo.glb(vehicle)}
    boxes={k:np.r_[m.vertices.min(axis=0),m.vertices.max(axis=0)] for k,m in parts.items()}
    @lru_cache(None)
    def get(k):return parts[k].solid()
    retain=[];threads=[];guard=[];checks=[];ends=[];access=[]
    for side in ['r','l']:
        hand=np.array([1,1 if side=='r' else -1,1])
        y=Y*hand
        for ax in ('front','rear'):
            corner=next(r for r in report['corners'] if r['axle']==ax and r['hand']==side)
            f=ax=='front'
            o=axle(ax)*hand
            def select(k):return get(key(ax,k,side))
            ear='caliper-inboard-casting' if f else 'slider-bracket'
            cast=select('upright');lug=select(ear);screen=select('splash-panel')
            bearing=select('bearing-envelope')
            for j,k in [('upright',ear),('splash-panel','upright'),('splash-panel','bearing-envelope'),
                        ('caliper-inboard-hose-end','caliper-inboard-feed-eye' if f else 'caliper-inboard-ferrule')]:
                checks.append((ax,side,j,k,select(j).min_gap(select(k),30.)))
            for high in [False,True]:
                p=center(ax,high)*hand
                level='upper' if high else 'lower'
                pin_name='upright-'+level+'-caliper-pin'
                pin=select(pin_name)
                sleeve=select('caliper-inboard-'+level+'-mount-sleeve')
                q=next(v for v in corner['pins'] if v['label']==pin_name)
                d=20.1 if f else 21.4
                def gap(a,b,r,lo,hi):
                    return [one(b,p+v*r,y,lo,hi)-one(a,p+v*r,y,lo,hi) for v in rings()]
                face=gap(cast,lug,10.,-1.7,.38)
                verify(face,.25 if f else .26,.002)
                lip=gap(lug,sleeve,9.6,d-.9,d+1.)
                verify(lip,.23,.002)
                a=np.array([one(cast,p-2.7*y,u,8.2,10.6) for u in rings()])
                b=np.array([one(sleeve,p-2.7*y,u,8.2,10.6) for u in rings()])
                verify(a-b,.50,.04)
                access.append(probe(key(ax,pin_name,side),p,y,boxes,get))
                # Deliberately misroute the head or lip through its seat.
                lipstop=overlap(sleeve,lug,-.55*y)
                headstop=overlap(pin,cast,.79*y)
                assert min(lipstop,headstop)>1.
                assert not overlap(sleeve,lug,np.zeros(3))
                grip=q['hosts'][1]['axial_overlap_mm']
                assert grip>17.95
                retain.append([ax,side,level,grip,min(face),max(face),min(lip),max(lip),min(a-b),max(a-b),sleeve.min_gap(cast,2.),headstop,lipstop])
                threads.append(power(ax,pin_name+'-'+side,pin,sleeve,p,y,1.,2.29,6 if f else 7,6.03,.877,.45,-1))
            out=select('inboard-hose-socket')
            hose=select('caliper-inboard-hose-end')
            if f:
                sites=[(-38,126,'high'),(110,3,'aft'),(-38,-96,'low')]
                assert screen.genus()==3
                for x,z,label in sites:
                    p=o+x*X+z*Z
                    name='splash-'+label+'-screw'
                    screw=select(name)
                    threads.append(power(ax,name+'-'+side,screw,cast,p,y,-81.66,1.81,7,2.55,.68,.35,1))
                    h=[];g=[]
                    for a in rings():
                        r=one(screen,p-65.3*y,a,2,5)
                        d=one(screw,p-65.3*y,a,2,5)
                        h.append(r-d)
                        at=p+a*5.4
                        back,face=ray(screen,at,y,-68,-63)
                        land=one(cast,at,y,-68,-64)
                        crown=one(screw,at,y,-65.,-63.)
                        g.append([back-land,face-back,crown-face])
                    verify(h,.73,.027)  # The 24-sided screw and polar hole have sag below 0.027 mm.
                    verify(g,np.array([.26,1.38,.30]),.006)
                    assert overlap(screw,screen,-.5*y)>2
                    guard.append([ax,side,label,min(h),max(h),*np.mean(g,axis=0),overlap(screen,cast,-.5*y),overlap(screen,screw,.5*y)])
                A,B,N,U=strut()
                G=(A-72*B+231.7*U)*hand
                C=(A-46*B+231.7*U)*hand
                clip=select('inboard-hose-clip')
                bolt=select('inboard-hose-clip-pin')
                grom=select('inboard-hose-grommet')
                bracket=select('brake-hose-bracket')
                for q,w,d,axispos in [(C,bolt,4.34,0.),(C,bracket,5.2,0.),(C,clip,4.94,3.5),(G,grom,4.8,3.5),
                                       (G,hose,4.33,3.5),(G,clip,7.95,3.5)]:
                    samples=[one(w,q+axispos*N*hand,hand*(B*np.cos(t)+U*np.sin(t)),d-.38,d+.38)
                             for t in np.arange(.027,np.pi*2,2*np.pi/48)]
                    verify(samples,d,.135)
                assert overlap(grom,clip,.59*N*hand)>1 and overlap(grom,clip,-.59*N*hand)>1
                socket=(A-137*B-31*N+221*U)*hand
                D=unit(-B-.14*U)*hand
                base=o+(-164*np.cos(np.deg2rad(13))*X+164*np.sin(np.deg2rad(13))*Z)-104*y
                tip=(np.sin(np.deg2rad(13))*X+np.cos(np.deg2rad(13))*Z)
                feed=select('caliper-inboard-feed-eye')
            else:
                assert screen.genus()==5
                for x,z in [(39.,45.),(-22.5,55.),(39.,-45.),(-22.5,-55.)]:
                    p=o+x*X+z*Z
                    tag=('high' if z>0 else 'low')+('-aft' if x>0 else '-forward')
                    screw=select('upright-register-'+tag)
                    h=[];g=[]
                    for a in rings():
                        c=p-55*y
                        h.append(one(screen,c,a,5,8)-one(screw,c,a,5,8))
                        at=p+a*8.
                        back,face=ray(screen,at,y,-58,-53)
                        land=one(cast,at,y,-58,-54.)
                        flange=one(bearing,at,y,-55.,-52.)
                        g.append([back-land,face-back,flange-face])
                    verify(h,.99,.03)
                    verify(g,np.array([.26,1.11,.24]),.006)
                    guard.append([ax,side,tag,min(h),max(h),*np.mean(g,axis=0),overlap(screen,cast,-.5*y),overlap(screen,bearing,.5*y)])
                verify([one(screen,o-55*y,a,45,52) for a in rings()],49.05,.01)
                c,s=np.cos(np.pi/5),np.sin(np.pi/5)
                def loc(t):
                    a,b,d=t
                    return X*(a*c-d*s)+b*y+Z*(a*s+d*c)
                socket=o+loc([202,-258,-28])
                D=unit(loc([.51,-.72,.46]))
                base=o+loc([160,-90,-37])
                tip=unit(loc([.09,-.82,-.57]))
                feed=select('caliper-inboard-ferrule')
            # A line through the centre exits the flexible part short of
            # the blind shoulder. The fitting beyond it has a real hollow.
            entry=one(hose,base,tip,33. if f else 14.,46. if f else 21.)
            verify([entry],41. if f else 16.8,.002)
            exit=one(hose,socket,D,8.,18.)
            verify([exit],13.,.002)
            cutter=unit(np.cross(D,Z))
            inner=one(out,socket+25*D,cutter,.2,5.)
            verify([inner],3.81,.012)  # 40-gon sagitta < 0.0118 mm
            assert feed.min_gap(hose,1)<.51 and out.min_gap(hose,1)<.57
            ends.append([ax,side,(53. if f else 26.)-entry,feed.min_gap(hose,1.),exit,out.min_gap(hose,1.),
                         *list(socket+30*D),out.min_gap(get('wheel-wells-'+ax+'-liner-'+side),50.)])
    assert all(min(a[-2:])>1 for a in guard)
    assert [len(q) for q in (retain,threads,guard,ends,access)]==[8,14,14,4,8]
    save("access","pin clear_radius_mm blocked_radius_mm nearest",access)
    summary=dict(fit_verified=False,glb_sha256=digest,joints=len(retain),thread_profiles=len(threads),
                 thread_pairs=sum(q[2] for q in threads),guard_seats=len(guard),hose_pairs=len(ends),
                 access=dict(method="96-sided straight probe excluding its own head, 79..30.9 mm inboard of seat",
                             minimum_clear_radius_mm=min(q[1] for q in access),r13_open=sum(q[1]>=13. for q in access)))
    (folder/'summary.json').write_text(json.dumps(summary,indent=2,allow_nan=False)+'\n')
    save("contacts","axle hand first second min_mm",checks)
    save("lugs","axle hand level penetration_mm min_face_gap_mm max_face_gap_mm min_lip_gap_mm max_lip_gap_mm min_pilot_gap_mm max_pilot_gap_mm bush_to_cast_mm shifted_head_conflict_mm3 shifted_lip_conflict_mm3",retain)
    save("ridges","axle pin samples male_min_mm socket_min_mm min_clearance_mm male_max_mm socket_max_mm max_clearance_mm min_3d_gap_mm shifted_mm shifted_conflict_mm3",threads)
    save("plates","axle hand seat min_bore_gap_mm max_bore_gap_mm mean_back_gap_mm mean_sheet_mm mean_face_gap_mm shifted_in_conflict_mm3 shifted_out_conflict_mm3",guard)
    save("ends","axle hand feed_depth_mm feed_gap_mm union_depth_mm union_gap_mm union_X_mm union_Y_mm union_Z_mm union_to_liner_mm",ends)
    print(f"{len(retain)} joints, {len(threads)} ridged stems with {sum(q[2]for q in threads)} paired radial samples, {len(guard)} plate seats and {len(ends)} terminal pairs passed.")
if __name__=='__main__':main()
