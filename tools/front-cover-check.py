"""Recheck the estimated front cover attachment stack in the full installed GLB."""
import argparse
from functools import lru_cache
import json
from pathlib import Path
import numpy as np

import p2_geometry as geo

X,Y,Z=np.eye(3)
def unit(v):return v/np.linalg.norm(v)
def tube(o,d,lo,hi,r):
    # Circumscribed regular polygon. Every axial level encloses the
    # circular section, including between the 72 directions.
    v=Y if abs(d[1])<.5 else Z
    u=unit(np.cross(v,d));v=np.cross(d,u)
    return geo.man.Manifold.cylinder(hi-lo,r/np.cos(np.pi/72),quality=72).transform(np.array([u,v,d,o+d*lo]).T)
prefix='front-bumper-fascia-'
deck='front-compartment-'
cover='panels-front-bumper-cover'
nose='panels-nose-header'
beam='end-supports-front-upper-tie-bar'
support='end-supports-front-lamp-outboard-stanchion-'
bridge=prefix+'upper-bridge'


def inspect(path):
    keep=(prefix,deck,support,'headlights-headlamp-carrier-','panels-front-fender-',
          'cladding-front-wheel-flare-')
    meshes={m.id:m for m in geo.glb(path) if m.id.startswith(keep) or m.id in (cover,nose,beam)}

    @lru_cache(None)
    def solid(key):
        return meshes[key].solid()

    land=[];rad=[];void=[];shut=[]
    def axis_hits(k,o,d,l,h):
        hits=solid(k).ray_cast(o+l*d,o+h*d)
        return sorted(float((np.array(p.position)-o)@d) for p in hits)
    def check(k,o,d,pos,r0,r1,inside=False):
        a=unit(np.cross(Y,d));b=np.cross(d,a);p=o+d*pos
        angles=.0135+np.arange(48)*np.pi/24
        values=[axis_hits(k,p,a*np.cos(t)+b*np.sin(t),0,r1+3) for t in angles]
        geo.require(all(values),(k,pos,values[:3]))
        hit=np.array([q[0] for q in values])
        # Point at the bore centre must begin outside a ring or inside a shank.
        geo.require(min(hit)>r0 and max(hit)<r1,(k,pos,min(hit),max(hit)))
        probe=tube(o,d,pos-.04,pos+.04,r0*.9)
        difference=(probe-solid(k)) if inside else (probe^solid(k))
        geo.require(difference.status()==geo.man.Error.NoError and difference.is_empty(),(k,pos))
        rad.append([k,*o,*d,pos,'pin' if inside else 'receiver',len(hit),min(hit),max(hit)])
    def throat(k,o,d,pos,r0,r1):
        # Embossed land has a steep ridge across the lower bore. A plane
        # perpendicular to the shank does not cut all its edges.
        a=unit(np.cross(Y,d));b=np.cross(d,a)
        angles=.0135+np.arange(48)*np.pi/24
        hits=[]
        for t in angles:
            ray=a*np.cos(t)+b*np.sin(t)
            p=o+(r1+.25)*ray
            layer=axis_hits(k,p,d,pos-10,pos+10)
            geo.require(len(layer)==2 and 2.22<layer[1]-layer[0]<2.7,(k,layer))
            geo.require(not axis_hits(k,o+r0*ray,d,pos-10,pos+10),k)
            point=o+d*np.mean(layer)
            edge=axis_hits(k,point,ray,0,r1+1.)
            geo.require(edge and r0<edge[0]<r1,(k,t,edge))
            hits.append(edge[0])
        rad.append([k,*o,*d,pos,'formed land',len(hits),min(hits),max(hits)])
    def witness(label,a,b,lim=.75):
        d=solid(a).min_gap(solid(b),4.)
        geo.require(.10<d<lim,(label,a,b,d))
        land.append((label,a,b,d))
    def between(tag,a,b,o,d,l,h,e1,e2):
        A=axis_hits(a,o,d,l,h)
        B=axis_hits(b,o,d,l,h)
        if tag.startswith('locator'):
            geo.require(len(A)==4, (tag, A))
            A=[A[0],A[-1]]
        geo.require(len(A)==2 and len(B)==2 and B[0]<A[0]<A[1]<B[1],(a,b,A,B))
        gaps=A[0]-B[0],B[1]-A[1]
        geo.require(min(gaps)>e1 and max(gaps)<e2,(tag,gaps))
        void.append([tag,a,b,*o,*d,*A,*B,*gaps])
    for h,s in [('r',1),('l',-1)]:
        for y,x,z,dx,dy in [(110,231,786.18,.238,0.),(223,239,787.90,.221,-.003)]:
            o=np.array([x,y*s,z])
            d=unit(np.array([-dx,-dy*s,1.]))
            stem=prefix+f'trim-plunger-{y}-'+h
            shell=deck+f'deck-clip-{y}-'+h
            trim=deck+'bin-front-moulding'
            check(stem,o,d,-4.,2.07,2.12,True)
            check(shell,o,d,-4.,2.33,2.42)
            check(trim,o,d,-4.,4.,4.14)
            check(nose,o,d,(775.5-z)/d[2],4.20,4.32)
            check(bridge,o,d,(771.35-z)/d[2],4.44,4.71)
            witness('plunger',shell,stem)
            witness('sleeve',shell,trim)
            witness('retained foot',shell,bridge,1.05)
            # First four points on the common bore pitch. Check load path locally
            # through the angled underside of the trim, ledge and bridge boss.
            xx=x+dx*(z-775.5)
            for q in [-6.,6.]:
                p=np.array([xx,s*(y+q),0.])
                A=axis_hits(bridge,p,Z,765,793)
                B=axis_hits(nose,p,Z,765,793)
                C=axis_hits(trim,p,Z,765,793)
                geo.require(len(A)==len(B)==len(C)==2,(p,A,B,C))
                gaps=(B[0]-A[1],C[0]-B[1])
                geo.require(.29<min(gaps)<=max(gaps)<.44,(A,B,C))
                shut.append([h,y,q,*A,*B,*C,*gaps])
        for y,level,high,kind in [(133,732.98,736.92,'inner'),(255,728.02,731.76,'outer')]:
            o=np.array([226.+83.*(y/644.)**2+(7 if y==133 else -1.3),s*y,0.])
            key=prefix+'bridge-'+kind+'-'
            a,b,c=(key+p+h for p in ['screw-','sleeve-','socket-'])
            check(a,o,Z,level-4.,2.96,3.02,True)
            check(c,o,Z,level-4.,3.33,3.38)
            check(beam,o,Z,(level+high)/2,4.24,4.99)
            check(bridge,o,Z,770.,3.73,3.79)
            check(b,o,Z,748.,3.52,3.60)
            for label,p,q in [('head',a,bridge),('foot',b,beam),('socket',c,beam),('shaft',a,c),('sleeve',bridge,b)]:witness(label,p,q)
        u=unit(X-.817*Z);n=np.cross(u,Y)
        for t,y,kind in [(36.,864.,'fore'),(117.,891.,'aft')]:
            o=np.array([594.,s*y,846.])+t*u
            key=prefix+'wing-'+kind+'-'
            a,b,c=(key+p+h for p in ['screw-','washer-','clip-'])
            shoe=prefix+'wing-shoe-'+h;fender='panels-front-fender-'+h
            check(a,o,n,9.,2.88,2.95,True)
            check(b,o,n,-9.5,3.29,3.38)
            check(cover,o,n,-7.4,6.42,9.12)
            check(shoe,o,n,-7.4,3.54,3.61)
            check(fender,o,n,3.6,3.83,3.90)
            check(c,o,n,9.,3.21,3.28)
            for label,p,q in [('head',a,b),('washer',b,cover),('boss',shoe,cover),('plate',shoe,fender),('U clip',c,fender),('tapped end proxy',a,c)]:witness(label,p,q)
            for d in [s*Y,u]:
                between('locator '+kind,shoe,cover,o-7.6*n,d,-8.7,8.7,.65,.86)
        for y,z,x,b,kind,z0,end in [(833.,585.,451.,465.8,'lower',593.,449.2),(835.,647.,482.56,490.81,'upper',635.,477.2)]:
            key=prefix+'lamp-'+kind+'-'
            bolt,sleeve,nut=(key+p+h for p in ['pin-','ferrule-','keeper-'])
            o=np.array([0.,s*y,z])
            slide=prefix+'lamp-slide-'+h
            check(bolt,o,X,b+5.,2.91,2.96,True)
            check(nut,o,X,b+5.,3.22,3.29)
            check(slide,o,X,x+.72,3.45,3.52)
            check(sleeve,o,X,x+3.67,3.17,3.24)
            throat(support+h,o,X,463. if z<600 else 488.,4.8 if z>600 else 5.36,6.55)
            for label,p,q in [('pin',bolt,slide),('pin end',bolt,nut),('foot',slide,sleeve),('cone',sleeve,support+h),('nut',nut,support+h)]:witness(label,p,q)
            for pos in [429.,end-4.9]:
                p=np.array([pos,s*871.,z0])
                between('jaw '+kind,cover,slide,p,Z,-5.,4.8,.59,2.02)
                # Inboard bearing and open outboard edge.
                ledge=axis_hits(slide,p,s*Y,-7.4,14.8)
                tongue=axis_hits(cover,p,s*Y,-7.4,6.7)
                geo.require(len(ledge)==1 and len(tongue)==2 and .55<tongue[0]-ledge[0]<.61,(ledge,tongue))
            p=np.array([end,s*871.,z0])
            d=axis_hits(slide,p,X,-2.,2.)
            geo.require(len(d)==1 and 1.06<d[0]<1.08,d)
    # Negative controls are model checks only. Keep the full cover for the
    # straight translation. Other hardware and panel flexure are omitted.
    contacts={}
    for h,s in [('l',-1.), ('r',1.)]:
        lamp=solid('headlights-headlamp-carrier-'+h)
        skin=solid(cover)
        lo,hi=4.,5.
        clear=skin.translate(-lo*X).min_gap(lamp,2.)
        contact=geo.common(skin.translate(-hi*X),lamp)
        geo.require(clear>.2 and contact and contact['volume_mm3']>.01, (h,'straight',clear,contact))
        for _ in range(10):
            mid=(lo+hi)/2
            if skin.translate(-mid*X).min_gap(lamp,.2)>0:
                lo=mid
            else:
                hi=mid
        block=geo.common(skin.translate([-7.,s*5.5,-1.6]),solid('cladding-front-wheel-flare-'+h))
        geo.require(block and block['volume_mm3']>0,(h,'retained arch'))
        contacts[h]=dict(headlamp_overlap_at_5_mm=contact,headlamp_transition_mm=[lo,hi],
                         headlamp_gap_at_4_mm=clear,retained_arch_oblique_overlap=block)
    geo.require([len(a) for a in (rad,land,void,shut)]==[84,76,16,8],"Missing witnesses")

    def records(keys,rows):
        return [dict(zip(keys.split(),row,strict=True)) for row in rows]

    return dict(vehicle_sha256=geo.sha256(path),fit_verified=False,
                scope="Rigid samples of estimated parts in mm. The transition brackets a change in lamp contact between 4 and 5 mm. No complete removal path, load or fastener specification.",
                rings=records('component x y z nx ny nz axial role directions radius_min radius_max',rad),
                seats=records('type left right gap_mm',land),
                guides=records('position key slot x y z nx ny nz key_from key_to slot_from slot_to air_minus air_plus',void),
                stacks=records('hand y offset base_low base_top tab_low tab_top trim_low trim_top gap1 gap2',shut),
                blocked=contacts)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('root',type=Path)
    root=parser.parse_args().root
    report=inspect(root/'vehicle.glb')
    (root/'reports').mkdir(parents=True,exist_ok=True)
    (root/'reports'/'front-cover-check.json').write_text(json.dumps(report,indent=2,allow_nan=False)+'\n')
    print(len(report['rings']),'rings,',len(report['guides']),'guides,',len(report['seats']),
          'seats, both headlamp controls blocked at 5 mm')
