"""Compare the generated silhouette to the same MY24 drawings used to build it.

This checks the tracing and export, never real surface accuracy. The input
Polestar PDF is downloaded separately. See docs/SOURCES.md.
"""
from hashlib import sha256
from io import BytesIO
import argparse
import json
from pathlib import Path

import numpy as np
import pymupdf
from PIL import Image
from scipy.optimize import least_squares
import trimesh


FLEET_SHA256 = "a4cfd575d59a69d52552bf97dc2988fc9419937bb84984f89bf835c4f1a1af9b"
SIDE = dict(x0=84., length=978., ground_row=316.7, height=314.4)
PLAN = dict(x0=1.2, length=956.3, width=383.)


def artwork(path):
    if sha256(path.read_bytes()).hexdigest() != FLEET_SHA256:
        raise ValueError("Drawing edition changed. Check the page, images and registrations first.")
    with pymupdf.open(path) as pdf:
        refs = {(w,h):i for i,_,w,h,*_ in pdf[56].get_images()}
        def pixels(key):
            data = pdf.extract_image(refs[key])["image"]
            return np.asarray(Image.open(BytesIO(data)).convert("RGB"), dtype=float)
        return pixels((1204,483)), pixels((1128,412))


def span(img, x):
    """Mean of up to three pixels at each extreme of the neutral dark stroke."""
    color = img[:,round(x),:]
    dark = np.flatnonzero((color.max(1) < 154) & (np.ptp(color,axis=1) < 30))
    if not len(dark):
        raise ValueError("Missing outline")
    runs = np.split(dark,np.where(np.diff(dark)>1)[0]+1)
    return runs[0][:3].mean(), runs[-1][-3:].mean()


def axle_guess(side, x):
    mask = (side.max(2)<70) & (np.ptp(side,axis=2)<30)
    a = np.arange(0,2*np.pi,.006)
    unique = set()
    for angle in a:
        for radius in np.arange(76,63,-.15):
            u,v = np.rint([x+np.cos(angle)*radius,242+np.sin(angle)*radius]).astype(int)
            if v<312 and mask[v,u]:
                unique.add((u,v))
                break
    points = np.array(sorted(unique))
    best = least_squares(lambda q: np.linalg.norm(points-q[:2],axis=1)-q[2],
                         [x,242,73], loss="soft_l1", f_scale=.6)
    return {"center_px":best.x[:2].tolist(),"radius_px":float(best.x[2]),
            "illustrated_height_equivalent_mm":(SIDE["ground_row"]-best.x[1])*1473/SIDE["height"]}


def section_sampler(path):
    # This layer stores all positions in metres with X rearward, Y up and Z left.
    scene = trimesh.load_scene(path,process=False)
    pts = np.concatenate([m.triangles for m in scene.geometry.values()])*1000
    x = pts[:,:,0]
    lo,hi = x.min(1),x.max(1)
    def sample(x):
        v = pts[(lo<=x)&(hi>=x)]
        u = np.roll(v,1,1)
        mask = (v[:,:,0]<=x)&(u[:,:,0]>x)
        v,u = v[mask],u[mask]
        q = v+(u-v)*(x-v[:,0:1])/(u[:,0:1]-v[:,0:1])
        return float(q[:,1].max()),float((q[:,2].max()-q[:,2].min())/2)
    return sample


def stats(rows,key):
    arr = np.array([r[key] for r in rows])
    return {"rms_px":float(np.sqrt(np.mean(arr**2))),
            "absolute_max_px":float(max(abs(arr))),
            "largest_at_x_mm":rows[int(np.argmax(abs(arr)))]["x_mm"]}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("folder",type=Path)
    ap.add_argument("pdf",type=Path)
    args = ap.parse_args()
    side,plan = artwork(args.pdf)
    sample = section_sampler(args.folder/"layers/exterior.glb")
    rows = []
    for x in range(100,4601,100):
        top,half = sample(x)
        z = SIDE["ground_row"]-span(side,SIDE["x0"]+SIDE["length"]*x/4606)[0]
        a,b = span(plan,PLAN["x0"]+PLAN["length"]*x/4606)
        rows.append(dict(x_mm=x,upper_delta_px=top*SIDE["height"]/1473-z,
                         half_width_delta_px=half*PLAN["width"]/1859-(b-a)/2))
    report = {
        "scope":"Drawing-to-model agreement at selected stations. Same artwork used for fitting. No independent accuracy claim.",
        "source":"MY24 EU fleet brochure, page 57",
        "sha256":FLEET_SHA256,"registration_px":{"side":SIDE,"plan":PLAN},
        "mm_per_pixel":{"side_vertical":1473/SIDE["height"],"plan_lateral":1859/PLAN["width"]},
        "notes":["Positive means higher or wider than the drawn stroke. Edge labels, handles, tyres and mirrors can affect detection.",
                 "The exterior layer includes trim and excludes wheels. The drawing includes wheels.",
                 "The assumed loaded pose is a visual estimate. No vehicle has been measured."],
        "wheel_pose_estimates":[axle_guess(side,x) for x in (265,847)],
        "count":len(rows),"upper":stats(rows,"upper_delta_px"),
        "half_width":stats(rows,"half_width_delta_px"),"stations":rows}
    (args.folder/"reports/illustration.json").write_text(json.dumps(report,indent=2,allow_nan=False)+"\n")
    print(report["upper"], report["half_width"],report["wheel_pose_estimates"])


if __name__ == "__main__":
    main()
