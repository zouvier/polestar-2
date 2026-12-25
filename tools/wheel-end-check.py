"""Independent section and clearance checks of the installed wheel ends.

Uses the stored mesh only. All dimensions in mm describe this study.
"""
import argparse
import json
from pathlib import Path

import manifold3d as man
import numpy as np

import p2_geometry as geo
from p2_geometry import require

X,Y,Z=np.eye(3)
TAU=2*np.pi


def radial(shape,p,r0,r1,angles):
    values=[]
    for a in angles:
        v=X*np.cos(a)+Z*np.sin(a)
        ray=shape.ray_cast(p+r0*v,p+r1*v)
        require(len(ray)==1, f"Expected one boundary, found {len(ray)} at {p}, {a}")
        values.append(r0+(r1-r0)*ray[0].distance)
    return np.array(values)


def spline_check(shaft,hub,origin,n):
    # Three circumferential cuts traverse the full working length. Count
    # islands above a mid-level and measure each mating surface separately.
    sections=[]
    angles=TAU*(np.arange(1600)+.3741)/1600
    for y in [-67.,-33.,-6.]:
        p=origin+n*y
        inside=radial(shaft,p,14.,17.52,angles)
        outside=radial(hub,p,16.,21.,angles)
        counts=[]
        for samples in [inside,outside]:
            level=(samples.max()+samples.min())*.5
            count=np.count_nonzero((samples>=level)&(np.roll(samples,1)<level))
            require(count==40 and np.ptp(samples)>.93,f"Spline section {p} has {count} lands")
            counts.append(int(count))
        gap=outside-inside
        require(gap.min()>.78 and gap.max()<1.1, f"Off-phase spline {p}")
        sections.append(dict(y_from_wheel_face_mm=y,shaft_teeth=counts[0],hub_teeth=counts[1],
                             rays=len(angles)*2,radial_gap_range_mm=[gap.min(),gap.max()]))
    minimum=shaft.min_gap(hub,3.)
    require(minimum>.1, f"Joint is touching the hub {minimum}")
    return dict(sections=sections,mesh_gap_mm=minimum)


def passage(p,n,a,b,clearance_radius,land_radius,pin_label,pin,hosts):
    # Axial sweep followed by a ring of offset rays. A missing or misplaced
    # casting must fail even when a gauge can pass through unobstructed air.
    tool=man.Manifold.cylinder(b-a,clearance_radius,clearance_radius,96).transform(
        np.column_stack([X,np.cross(n,X),n,p+a*n]))
    hits=pin.ray_cast(p+a*n+.13*X,p+b*n+.13*X)
    require(len(hits)>=2, f"Axial witness missed {pin_label}")
    start,end=(a+(b-a)*hits[i].distance for i in (0,-1))
    report=[]
    for name,body in hosts.items():
        require((body^tool).is_empty(), f"Gauge blocked inside {name}, {pin_label}")
        gap=body.min_gap(pin,4.)
        require(gap>.11,f"{pin_label} contacts {name}")
        wall=[]
        for t in np.arange(32)*TAU/32+.017:
            q=p+land_radius*(X*np.cos(t)+Z*np.sin(t))
            # The shaft has a blind axial bore. Capture the whole outer
            # wall even where the short gauge starts inside its projection.
            start_wall=672. if name=='joint' else a
            ray=body.ray_cast(q+start_wall*n,q+b*n)
            if ray:
                wall.extend([start_wall+(b-start_wall)*hit.distance for hit in ray])
        require(len(wall)>=24, f"Missing land at {pin_label}, {name}")
        seated=min(max(wall),end)-max(min(wall),start)
        require(seated>2., f"Pin stops short of {name}, {pin_label}")
        report.append(dict(host=name,land_hits=len(wall),axial_overlap_mm=seated,
                           min_gap_mm=gap,gauge_radius_mm=clearance_radius))
    return dict(label=pin_label,center_xz_mm=[p[0],p[2]],pin_axis_span_mm=[start,end],hosts=report)


def collar_check(n,part,casting):
    # Reconstruct axes independently and test both passages in the split clamp.
    pitch,tilt=np.deg2rad([5.,14.])
    mirror=np.array([1.,n[1],1.])
    up=np.array([np.sin(pitch)*np.cos(tilt),-np.sin(tilt),np.cos(pitch)*np.cos(tilt)])
    aft=np.array([np.cos(pitch),0.,-np.sin(pitch)])
    normal=np.cross(up,aft)
    origin=np.array([858.,660.,309.])*mirror
    up,aft,normal=up*mirror,aft*mirror,normal*mirror
    axis=origin+195.*up-44.*aft
    for p,v,r,lo,hi in [(axis,normal,6.22,-45.,45.), (origin,up,28.75,152.,224.)]:
        tool=man.Manifold.cylinder(hi-lo,r,r,96).transform(
            np.column_stack([aft,np.cross(v,aft),v,p+lo*v]))
        require((tool^casting).is_empty(),'Occluded clamp')
    bolt=part('upright-clamp-bolt')
    damper=part('inverted-damper')
    require(len(bolt.ray_cast(axis-50.*normal,axis+50.*normal))>=2,'Missing upper clamp bolt')
    gap=damper.min_gap(casting,4.)
    require(.92<gap<1.26,f"Upper strut missing or loose, gap {gap}")
    q=origin+195.*up
    hits=0
    for theta in TAU*(np.arange(96)+.43)/96:
        d=np.cos(theta)*aft+np.sin(theta)*normal
        hits+=int(bool(casting.ray_cast(q+28.7*d,q+35.*d)))
    require(90<=hits<96,f"Split collar boundary count {hits}")
    dial=part('damper-adjuster')
    cv=part('outboard-boot','drivetrain')
    dial_gap=dial.min_gap(cv,60.)
    require(5.<dial_gap<40.,'Unexpected setting wheel separation')
    return dict(collar_hits=hits,collar_rays=96,barrel_gap_mm=gap,dial_to_boot_mm=dial_gap)


def corner(db,axle,side):
    front=axle=='front'
    n=Y*(1. if side=='r' else -1.)
    x,face=(860.,851.) if front else (3595.,853.5)
    p=np.array([x,0.,345.])
    def item(leaf,group='suspension'):
        return db[f'{group}-{axle}-{leaf}-{side}']
    upright=item('upright')
    bearing=item('bearing-envelope')
    hub=item('wheel-hub-proxy')
    shaft=item('joint-shank','drivetrain')
    washer=item('axle-washer','drivetrain')
    bolt=item('axle-bolt','drivetrain')
    caliper=item('caliper-inboard-casting' if front else 'slider-bracket','brakes')
    spline=spline_check(shaft,hub,p+n*face,n)
    records=[]
    for level,zsign in [('high',1.),('low',-1.)]:
        for tag,dx,dz in [('aft',39.,45.),('forward',-22.5,55.)]:
            key=f'upright-register-{level}-{tag}'
            o=p+dx*X+zsign*dz*Z
            # Head path through the bare front upright, with shaft removed.
            if front:
                driver=man.Manifold.cylinder(face-530.-83.5,11.55,11.55,72).transform(
                    np.column_stack([X,np.cross(n,X),n,o+530.*n]))
                require((driver^upright).is_empty(), f"Blocked head path inside front casting, {key}")
            row=passage(o,n,640.,face-36.,6.35,8.1,key,item(key),
                        {'upright':upright,'bearing':bearing})
            # Recessed drive removes the first 4.8 mm at the centre.
            lo,hi=row['pin_axis_span_mm']
            require(abs(hi-lo-36.2)<.02,f"Unexpected axial section at {key}")
            records.append(row)
    for tag,k in [('lower',-1),('upper',1)]:
        if front:
            dx,dz=(-105.,-54.) if k<0 else (-74.,100.)
        else:
            angle=np.deg2rad(36.)
            dx=94.*np.cos(angle)-k*66.*np.sin(angle)
            dz=94.*np.sin(angle)+k*66.*np.cos(angle)
        key=f'upright-{tag}-caliper-pin'
        row=passage(p+dx*X+dz*Z,n,700.,face-48.,6.25,9.5,key,item(key),
                    {'upright':upright,'brake_support':caliper})
        require(row['hosts'][1]['axial_overlap_mm']>16.,'Caliper pin depth')
        records.append(row)
    records.append(passage(p,n,face-65.,face+13.,5.45,8.,'axle-bolt',bolt,
                           {'joint':shaft,'washer':washer}))
    lo,hi=records[-1]['pin_axis_span_mm']
    require(abs(hi-lo-73.55)<.02,'Central shank plus head length')
    return dict(axle=axle,hand=side,splines=spline,pins=records,
                strut=collar_check(n,item,upright) if front else None)


def run(path):
    db={obj.id:obj.solid() for obj in geo.glb(path)
        if any(k in obj.id for k in ('upright','inverted-damper','outboard-boot','damper-adjuster','slider-bracket','caliper-inboard-casting',
                                     'axle-bolt','axle-washer','bearing-envelope','wheel-hub-proxy','joint-shank'))}
    rows=[corner(db,a,s) for a in ('front','rear') for s in ('r','l')]
    return dict(fit_verified=False,glb_sha256=geo.sha256(path),corners=rows,
                pins=sum(len(r['pins']) for r in rows),
                rays=sum(s['rays'] for r in rows for s in r['splines']['sections']))


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('root',type=Path)
    parser.add_argument('--out',type=Path)
    args=parser.parse_args()
    data=run(args.root/'vehicle.glb')
    out=args.out or args.root/'reports'/'wheel-end-check.json'
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(data,indent=2,allow_nan=False)+'\n')
    print(data['pins'],'wheel-end fasteners and',data['rays'],'spline rays passed')
