"""Sweep each check arm against its pane at every discrete window setting.

The glass is a child of its door. Cancel that common door rotation and
compare in the door's own closed reference frame. This checks a finite
grid in the reconstruction only. It does not bound tolerances on a car.
"""
import argparse
import json
from pathlib import Path
import numpy as np
from scipy.spatial import ConvexHull
from scipy.spatial.transform import Rotation
from p2_geometry import glb, require, sha256, common


def matrices(rows):
    out = np.repeat(np.eye(4)[None],len(rows),axis=0)
    out[:,:3,:3] = Rotation.from_quat([r["q"] for r in rows]).as_matrix()
    out[:,:3,3] = [r["mm"] for r in rows]
    return out


def positions(body, poses):
    return [body.transform(m[:3]) for m in poses]


def sweep(pane, drops, moving, keys):
    # A convex hull or axis-aligned bounding box separating two solids
    # suffices to clear the state. Otherwise test the actual two solids.
    verts=pane.vertices
    hull=ConvexHull(verts)
    shape=pane.solid()
    glass=positions(shape,drops)
    glass_bounds=np.array([piece.bounding_box() for piece in glass])
    n_states=0
    booleans=0
    checks=[]
    for obj in moving:
        rel=keys[obj.track]
        mesh=obj.solid()
        trial=positions(mesh,rel)
        near=0
        for angle,pose in enumerate(trial):
            bound=np.array(pose.bounding_box())
            possible=(glass_bounds[:,:3]<=bound[3:]).all(axis=1)&(glass_bounds[:,3:]>=bound[:3]).all(axis=1)
            for down in np.flatnonzero(possible):
                # Test the candidate against each closed hull support.
                transform=np.linalg.inv(drops[down])@rel[angle]
                points=obj.vertices@transform[:3,:3].T+transform[:3,3]
                eq=hull.equations
                # The centre and half-width of a box bound the projection
                # in every direction, including for a nonconvex arm.
                lo,hi=points.min(axis=0),points.max(axis=0)
                lowest=(eq[:,:3]@((lo+hi)*.5)+eq[:,3]
                        -np.abs(eq[:,:3])@((hi-lo)*.5))
                if np.any(lowest>1.e-6):
                    continue
                near+=1
                hit=common(pose,glass[down])
                require(hit is None,f"{obj.id} hits {pane.id} at {angle} degrees, window {down}%")
        total=len(rel)*len(drops)
        checks.append(dict(id=obj.id,states=total,booleans=near))
        n_states+=total
        booleans+=near
    return n_states,booleans,checks


def check(path, controls):
    doc=json.loads(controls.read_text())
    tracks=doc["tracks"]
    result=dict(fit_verified=False,glb_sha256=sha256(path),motion_sha256=sha256(controls),
                door_window_states=0,component_pairs=0,booleans=0,checks={})
    parts=[p for p in glb(path) if "-check-" in p.id or "-window-" in p.track]
    for rear in (False,True):
        for side in ("l","r"):
            end="rear" if rear else "front"
            key=f"{end}-door-{side}"
            win=f"{end}-window-{side}"
            door=matrices(tracks[key])
            drops=matrices(tracks[win])
            require(len(door)==(66 if rear else 68) and len(drops)==101,key)
            inv=np.linalg.inv(door)
            relative={key+"/strap":inv@matrices(tracks[key+"/strap"]),
                      key+"/guide":inv@matrices(tracks[key+"/guide"])}
            moving=[p for p in parts if p.track in relative]
            # Each window now carries shoes, bushes and retainers as well as its glass.
            pane,=[p for p in parts if p.track==win and p.meta["class"]=="Side glass"]
            require(len(moving)==3,key+" arm, stop and guide")
            states,tests,details=sweep(pane,drops,moving,relative)
            s=doc["checks"]["sliders"][key+"-check"]
            pivot=np.r_[s["from_mm"],1.]
            eye=np.r_[s["to_mm"],1.]
            local_pivot=(inv@pivot)[:,:3]
            lengths=np.linalg.norm(local_pivot-eye[:3],axis=1)
            require(np.all(np.diff(lengths)>0),key+" travel reverses")
            buffer,=[p for p in moving if "buffer" in p.id]
            guide,=[p for p in moving if "swivel" in p.id]
            limits=zip(positions(buffer.solid(),relative[buffer.track]),
                       positions(guide.solid(),relative[guide.track]))
            gaps=[a.min_gap(b,60.) for a,b in limits]
            require(.3<min(gaps)<1.4 and np.argmin(gaps)==len(gaps)-1,key+" end stop")
            result["checks"][key]=dict(closed_span_mm=lengths[0],open_span_mm=lengths[-1],
                minimum_stop_gap_mm=min(gaps),components=details)
            result["door_window_states"]+=len(door)*len(drops)
            result["component_pairs"]+=states
            result["booleans"]+=tests
    require(result["door_window_states"]==27068,"Window sweep coverage")
    return result


if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("root",type=Path)
    parser.add_argument("--out",type=Path)
    parser.add_argument("--keys",type=Path)
    opts=parser.parse_args()
    dest=opts.out or opts.root/"reports/stay-check.json"
    report=check(opts.root/"vehicle.glb",opts.keys or opts.root/"reports/motion.json")
    dest.parent.mkdir(parents=True,exist_ok=True)
    dest.write_text(json.dumps(report,indent=2,allow_nan=False)+"\n")
    print(report["door_window_states"],"coupled states,",report["component_pairs"],
          "checks,",report["booleans"],"solid booleans. No collisions.")
