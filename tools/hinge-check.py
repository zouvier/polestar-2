"""Test hinge bores, clamp stacks, and stationary and moving groups.

All values in this test are independent expectations for the C++ geometry
in mm. They are not vehicle measurements or bolt specifications.
"""
import argparse
import json
import math
from pathlib import Path

import numpy as np
from p2_geometry import glb, require, sha256


def unit(v):
    return np.asarray(v)/np.linalg.norm(v)


def passage(parts, hand, pin, axis, pt, length, shank, hosts, track=""):
    """Probe the bolt and the actual material encircling it at each level."""
    x, y, z = np.eye(3)
    u = unit(np.cross(axis, x if abs(axis[0]) < .9 else y))
    v = np.cross(axis, u)
    def body(label, moving):
        part = parts[label + " " + hand]
        require(part.track == moving, f"{label} expected motion {moving}, got {part.track}")
        return part.solid()
    bolt = body(pin, track)
    # Evaluate on the smooth portion, away from the end and socket.
    ray = bolt.ray_cast(pt - axis*length + u*.14, pt + axis*length + u*.14)
    require(len(ray) >= 2, f"Missed pin {pin}")
    low, high = [length*(2*hit.distance-1) for hit in (ray[0], ray[-1])]
    rows = []
    for host, radius, turns in hosts:
        part = body(host, turns)
        permitted = True
        coverage = 0
        for theta in np.arange(16)*np.pi/8 + .037:
            direction = u*np.cos(theta)+v*np.sin(theta)
            c = pt+direction*shank
            # A smaller concentric gauge must pass through the host.
            blocked = part.ray_cast(c-axis*length, c+axis*length)
            if host=="Wheel arch jamb":
                # New additional host. The deeper fold behind the tip has
                # to stay intact and clear, including at the upper screw.
                offsets = [length*(2*hit.distance-1) for hit in blocked]
                permitted &= all(t > high for t in offsets)
            else:
                permitted &= len(blocked)==0
            r = pt+direction*radius
            rays = part.ray_cast(r-axis*length,r+axis*length)
            # Require an actual wall or washer on this shaft, not an
            # unrelated hole on the other side of a hollow pressing.
            if any(low < length*(2*hit.distance-1) < high for hit in rays):
                coverage += 1
        require(permitted and coverage==16, f"{hand} {pin} against {host}, clear={permitted}, wall rays={coverage}")
        rows.append(dict(component=host, radial_probes=coverage))
    return dict(hand=hand, pin=pin, moving=track, probe_center_mm=pt.tolist(),
                direction=axis.tolist(), through=rows)


def swept_arm(arm, surface, origin, axis, sign, limit):
    """Bound rigid swing of a door face relative to one stationary arm.

    In the door frame only the small arm rotates, so the motion allowance
    depends on the radius of that local part, not the full length of the door.
    Only these two exact installed mesh solids are covered.
    """
    from scipy.spatial.transform import Rotation
    from p2_geometry import common
    fixed=surface.solid()
    body=arm.solid()
    delta=arm.vertices-origin
    radius=float(np.linalg.norm(np.cross(delta,axis),axis=1).max())
    stack=[(0.,float(limit))]
    minimum=math.inf
    closest=math.inf
    count=0
    at=None
    while stack:
        lo,hi=stack.pop()
        mid=(lo+hi)/2.
        m=Rotation.from_rotvec(-sign*math.radians(mid)*axis).as_matrix()
        trial=body.transform(np.column_stack((m,origin-m@origin)))
        # One additional micron is reserved for floating-point arithmetic.
        travel=2.*radius*math.sin(math.radians(hi-lo)/4.)+.001
        gap=trial.min_gap(fixed, max(10.,travel+1.))
        count+=1
        if gap<closest:
            closest,at=gap,mid
        if gap>travel+.05:
            minimum=min(minimum,gap-travel)
            continue
        require(gap>.05 and hi-lo>.0002,
                f"{arm.id} at {mid} vs {surface.id}, gap {gap}, overlap {common(trial,fixed)}")
        stack.extend(((lo,mid),(mid,hi)))
    return dict(fixed=arm.id, moving=surface.id, degrees=limit, max_radius_mm=radius,
                intervals_checked=count, conditional_lower_mm=minimum,
                closest_query_deg=at, closest_query_mm=closest)


def stack_shape(parts, pil, leaf, hand, frame, centre, rear):
    def shape(label):
        return parts[label+" "+hand].solid()
    def pt(x,y,z):
        return centre+frame@np.array([x,y,z])
    mount=shape(pil+"arm")
    mover=shape(leaf+"leaf")
    a=13.5 if rear else 11.5
    # One knuckle on each side of the split. A fork or a symmetric eye
    # gives a different interval count, even if all the pin rays pass.
    for stock,target in ((mount,(a-25.5,a-9.5)),(mover,(a-6.8,a+6.8))):
        for r in np.arange(32)*np.pi/16+.017:
            q=pt(7.9*np.cos(r),7.9*np.sin(r),0.)
            hits=stock.ray_cast(q-32.*frame[:,2], q+32.*frame[:,2])
            require(len(hits)==2 and np.allclose([h.distance*64.-32. for h in hits],target,rtol=0.,atol=.001),
                    f"Offset knuckle changed on {pil} {hand}")
    # The centre window must be separate from the two screw seats.
    for yy,zz,clear in ((-16.2,-5.35,True),(-16.2,-15.,False),(-25.,-5.,False),(-7.5,-5.,False)):
        require((not mover.ray_cast(pt(11.,yy,zz),pt(24.,yy,zz)))==clear, "Leaf window "+leaf)
    return dict(hinge=pil.strip()+" "+hand, lug_offset_mm=a, eye_thickness_mm=13.6,
                split_mm=2.7, pin_rays=64, window_rays=4)


def check(source, keys):
    wanted = ("Front door ", "Rear door ", "Front lower hinge ", "Front upper hinge ",
              "Rear lower hinge ", "Rear upper hinge ", "B pillar ", "C pillar ", "Wheel arch jamb ", "Hinge post ",
              "Front striker ", "Rear striker ", "Front check ", "Rear check ")
    parts = {p.meta['component']:p for p in glb(source) if p.meta['component'].startswith(wanted)}
    pivots = json.loads(keys.read_text())['checks']['joints']
    x,y,z = np.eye(3)
    checks = []
    sweeps,knuckles=[],[]
    for rear in (False,True):
        axle = "Rear " if rear else "Front "
        origin = np.array([2491.,852.,650.] if rear else [1424.,842.,650.])
        slope = np.array([89.8,17.,1000.] if rear else [62.,14.,1000.])
        n=unit(slope)
        u=unit(np.cross(y,n))
        v=np.cross(n,u)
        for hand,reflection in [('L',np.array([1,-1,1])),('R',np.ones(3))]:
            track=axle.strip().lower()+"-door-"+hand.lower()
            for upper in (False,True):
                pos="upper " if upper else "lower "
                pil=axle+pos+"hinge "
                leaf=axle+"door "+pos+"hinge "
                h=(812 if upper else 436) if rear else (782 if upper else 458)
                center=origin+(h-650)*slope/1000
                key=track+("-high" if upper else "-low")
                require(np.allclose(center*reflection,pivots[key]['point_mm'],rtol=0.,atol=1.e-7), key)
                checks.append(passage(parts,hand,pil+"spindle",n*reflection,center*reflection,32.,4.1,
                    [(pil+"arm",7.,""),(pil+"bushing",5.6,""),(leaf+"leaf",8.,track)]))
                knuckles.append(stack_shape(parts,pil,leaf,hand,np.column_stack((u,v,n))*reflection[:,None],
                                            center*reflection,rear))
                for panel in ("door ", "door inner pressing "):
                    sweeps.append(swept_arm(parts[pil+"arm "+hand],parts[axle+panel+hand],center*reflection,
                                            n*reflection,-1 if hand=="L" else 1,65 if rear else 67))
                x0=(2467 if upper else 2417.5) if rear else (1336 if upper else 1350)
                y0=(773 if upper else 780) if rear else (781 if upper else 784)
                pitch=(34 if upper else 68) if rear else 50
                heel=(x0-center[0])/u[0]
                base=(y0+.98-center[1])/v[1]
                for sign in (-1,1):
                    at=center+(heel+sign*pitch/2)*u+base*v
                    stem=pil+("aft " if sign>0 else "forward ")
                    checks.append(passage(parts,hand,stem+"bolt",v*reflection,at*reflection,19.,4.7,
                        [(pil+"arm",7.,""),(pil+"keeper",7.,""),(stem+"nut",6.45,""),
                         ("B pillar" if rear else "Hinge post",10.1,"")]))
                    at=center-21*v+sign*35.*n+24*u
                    stem=leaf+("top " if sign>0 else "bottom ")
                    checks.append(passage(parts,hand,stem+"screw",u*reflection,at*reflection,17.,3.9,
                        [(leaf+"leaf",8.9,track),(leaf+"cleat",6.2,track),
                         (stem+"nut",5.32,track),(axle+"door inner pressing",6.6,track)],track))
            # The restraint link is a separate pivot on the upright.
            # The moving carriage has two studs through its own pressing.
            h=575. if rear else 624.
            o=origin+(h-650.)*slope/1000
            anchor=o+(-43. if rear else -49.)*u+(-77.2 if rear else -61.95)*v
            link=o-16.*u+(-53. if rear else -43.)*v
            roller=o+53.*u+(-29. if rear else -21.)*v
            prefix=axle+"check "
            guide=axle+"door check "
            checks.append(passage(parts,hand,prefix+"anchor screw",v*reflection,anchor*reflection,16.,4.,
                [(prefix+"anchor",6.5,""),(prefix+"anchor seat",6.2,""),
                 ("B pillar" if rear else "Hinge post",6.7,"")]))
            checks.append(passage(parts,hand,prefix+"pivot",n*reflection,link*reflection,19.,3.6,
                [(prefix+"anchor",5.6,""),(guide+"strap",6.1,track+"/strap")]))
            for sign in (-1.,1.):
                stem=guide+("upper " if sign>0 else "lower ")
                at=roller+n*sign*25.-21.*u
                checks.append(passage(parts,hand,stem+"stud",u*reflection,at*reflection,13.,3.45,
                    [(guide+"carrier",5.3,track),(stem+"nut",5.,track),
                     (axle+"door inner pressing",5.8,track)],track))
            frame=np.array([3253.,779.,650.]if rear else [2393.0785197383752,764.,750.])
            angle=math.radians(45. if rear else 6.6)
            normal=x*np.cos(angle)-z*np.sin(angle)
            vertical=z*np.cos(angle)+x*np.sin(angle)
            for sign in (-1,1):
                prefix=axle+"striker "
                stem=prefix+("bottom " if sign<0 else "top ")
                names=[(prefix+"plate",5.7,""),(prefix+"saddle",6.1,""),
                       (prefix+"anchor",5.8,""),(stem+"nut",5.45,"")]
                names.append(("C pillar" if rear else "B pillar",5.75,""))
                if rear:
                    names.append(("Wheel arch jamb",9.6,""))
                point=frame+vertical*sign*18.+normal*5.
                if not rear:
                    point-=3.5*y
                checks.append(passage(parts,hand,stem+"head",normal*reflection,point*reflection,
                                      19.,3.5,names))
    count=sum(len(c["through"]) for c in checks)
    require(len(checks)==64 and count==240,"Hinge coverage")
    require(len(sweeps)==16 and len(knuckles)==8, 'Door arm scope')
    return dict(knuckles=knuckles,arm_sweeps=sweeps,fit_verified=False,glb_sha256=sha256(source),motion_sha256=sha256(keys),
                axes=len(checks), hosts=count, wall_rays=16*count, checks=checks)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("root",type=Path)
    parser.add_argument("--keys",type=Path)
    parser.add_argument("--out",type=Path)
    args = parser.parse_args()
    report=check(args.root/"vehicle.glb",args.keys or args.root/"reports/motion.json")
    out=args.out or args.root/"reports/hinge-check.json"
    out.parent.mkdir(parents=True,exist_ok=True)
    out.write_text(json.dumps(report,indent=2,allow_nan=False)+"\n")
    print(report["axes"],"axes,",report["hosts"],"pierced components,",report["wall_rays"],"wall probes passed.")
