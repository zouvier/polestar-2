"""Section gauges at each installed valve and bead. Uses exported GLB meshes in mm."""
import argparse
import itertools
import json
from pathlib import Path

import numpy as np
import trimesh as tr
from p2_geometry import require, glb, sha256, common

X,Y,Z=np.eye(3)
TAU=2*np.pi
# Independent of the C++ source. These angles in the vehicle XZ plane
# correspond to a window between spokes of each sample design.
PHASE={"factory20":-90.,"square20":36.,"study19":18.,"study21":23.}


def crossings(obj,p,d,a,b):
    return np.array([a+h.distance*(b-a) for h in obj.ray_cast(p+a*d,p+b*d)])


def gauge(obj,p,t,a,b,goal,eps=.025):
    cuts=crossings(obj,p,t,a,b)
    require(len(cuts)==len(goal) and (not len(goal) or np.max(abs(cuts-goal))<eps),
            f"Section {p} along {t} expected {goal}, got {cuts}")
    return cuts


def inspect(scene,setup,which,side):
    label=which.title()+" "
    spec=setup[which]
    group=label+"wheel "+side
    parts={p.meta["component"][len(label):-2]:p for p in scene if p.meta["assembly"]==group}
    rim_name="Performance rim" if setup["id"]=="factory20" else "study rim"
    names=["tyre",rim_name,"valve stem","valve sleeve","valve pin","valve core","valve"]
    silent=setup["id"]=="factory20"
    if silent:
        names.append("acoustic strip")
    m={k:parts[k].solid() for k in names}
    rim=m[rim_name]
    require(all(len(p.decompose())==1 for p in m.values()),"Loose component")
    for i,j in itertools.combinations(m,2):
        require(common(m[i],m[j]) is None,f"{group} {i} overlaps {j}")
    for k,genus in [("tyre",1),("valve stem",1),("valve sleeve",1),("valve pin",0),
                    ("valve core",1),("valve",0)]:
        require(m[k].genus()==genus,f"Unexpected through holes at {k}")
    out=Y if side=="R" else -Y
    center=spec["x_mm"]*X+spec["track_mm"]*.5*out+345.*Z
    width=spec["bead_width_in"]*12.7
    r=spec["rim_diameter_in"]*12.7
    radius=spec["nominal_free_diameter_mm"]*.5
    # Keep the branded size and unloaded OD separate from the
    # estimated sidewall width on the stock 8 and 9 inch rims.
    section=spec["section_mm"]
    if silent:
        require(spec["tyre_reference"]["article"]=="03137370000" and section==245 and
                spec["nominal_free_diameter_mm"]==704,"Wrong POL tyre or diameter")
        section=(9.8+.2*((spec["bead_width_in"]-8.5)/.5))*25.4
    ys=parts["tyre"].vertices @ out
    require(abs(np.ptp(ys)-section)<.002 and abs(section-spec["casing_width_estimate_mm"])<.002
            and abs(ys.max()-spec["casing_outer_abs_y_estimate_mm"])<.002,
            f"Unexpected casing limits {group}, {ys.min()} to {ys.max()}")
    theta=np.deg2rad(PHASE[setup["id"]])
    radial=np.cos(theta)*X+np.sin(theta)*Z
    o=center+(width-30)*out+(r-8.5)*radial
    tilt=np.deg2rad(62)
    v=np.cos(tilt)*out-np.sin(tilt)*radial
    a,b=np.cross(radial,out),np.sin(tilt)*out+np.cos(tilt)*radial
    # Parallel lands must capture the larger feet on both sides of
    # the neck. A hole alone would allow an unsupported stem.
    gaps=[]
    for angle in np.arange(48)*TAU/48+.0214:
        d=np.cos(angle)*a+np.sin(angle)*b
        gauge(rim,o+5.55*d,v,-12.,11.,[])
        gauge(rim,o+6.6*d,v,-12.,11.,[-1.8,1.8])
        t=gauge(rim,o,d,4.9,8.1,[5.65])
        outer=gauge(m["valve stem"],o,d,0,8,[3.04,5.51])
        sleeve=gauge(m["valve sleeve"],o,d,0.,4.,[1.36,2.89])
        gaps.append([t[0]-outer[1],outer[0]-sleeve[1]])
        gauge(m["valve core"],o+20.11*v,d,0.,3.,[.66,2.1],.021)
        gauge(m["valve pin"],o+20.11*v,d,0.,1.5,[.48])
        gauge(m["valve"],o+15.87*v,d,0.,7.,[4.02,5.45])
    # Probe both the internal passage and its closed end.
    gauge(m["valve"],o+.19*b,v,-14.,40.,[27.18,28.24])
    gauge(m["valve sleeve"],o+.14*a,v,-14.,40.,[])
    gauge(m["valve stem"],o+.14*a,v,-14.,40.,[])
    # An annular obstacle-free channel for withdrawing the cap past
    # the lip. Completely free parts would also pass this test, hence
    # the axial and seat witnesses above.
    for angle in np.arange(36)*TAU/36+.0435:
        d=np.cos(angle)*a+np.sin(angle)*b
        gauge(rim,o+6.5*d,v,13.9,92.,[])
    # Verify five rows of relief and all the axial slots on the cap.
    ridges=[]
    for i in range(5):
        local=o+(19.65+1.62*i)*v
        wall=[]
        for t in np.arange(24*16)*TAU/(24*16)+.0004:
            cuts=crossings(m["valve"],local,np.cos(t)*a+np.sin(t)*b,5.,6.)
            require(len(cuts)==1,"Missing knurl surface")
            wall.append(cuts[0])
        raised=np.array(wall)>5.38
        ridges.append(int(np.sum(raised & ~np.roll(raised,1))))
        require(ridges[-1]==24,"Missing knurl slot")
    for sign in [-1.,1.]:
        seat=center+sign*(width-7.21)*out
        for angle in np.arange(32)*TAU/32+.0143:
            n=X*np.cos(angle)+Z*np.sin(angle)
            edge=crossings(rim,seat,n,r-3,r+4)
            bead=crossings(m["tyre"],seat,n,r-3,r+4)
            require(len(edge)==len(bead)==1 and .18<bead[0]-edge[0]<.55,
                    f"Bead mis-registration at {seat} {edge} {bead}")
    # Air space must extend to the inside casing all the way around.
    air=[]
    for t in np.arange(96)*TAU/96+.014:
        n=X*np.cos(t)+Z*np.sin(t)
        shell=crossings(rim,center,n,r-24.,r+1.)
        tyre=crossings(m["tyre"],center,n,r-5.,radius+7.)
        require(len(shell)==len(tyre)==2,f"Cavity missing at {t}, {shell} / {tyre}")
        require(tyre[1]-tyre[0]>10. and tyre[0]-shell[1]>60.,"Solid fill or crown collapse")
        inner=tyre[0]
        if silent:
            strip=crossings(m["acoustic strip"],center,n,r-5.,radius+7.)
            require(len(strip)==2 and .17<inner-strip[1]<.62 and 14.<strip[1]-strip[0]<20.,
                    f"Foam registration {t}, {strip} / {tyre}")
            inner=strip[0]
        air.append(inner-shell[1])
    return dict(assembly=group,estimated_section_mm=section,glb_section_mm=np.ptp(ys),axis=v.tolist(),origin_mm=o.tolist(),air_at_midplane_mm=[min(air),max(air)],
                retained_radial_gaps_mm=dict(minimum=np.min(gaps,axis=0).tolist(),
                    maximum=np.max(gaps,axis=0).tolist()),knurl=ridges,
                pairs=len(m)*(len(m)-1)//2,seats=48,bead_rays=64,withdrawal_rays=36,cavity_rays=96)



def sections(root,axle,scene,spec):
    """Read the actual layered drawing and independently slice the GLB."""
    import ezdxf
    from shapely.geometry import LinearRing
    from scipy.optimize import linear_sum_assignment
    from collections import defaultdict
    name="factory20-"+axle+"-r"
    dxf=root/"sections/wheels"/(name+".dxf")
    doc=ezdxf.readfile(dxf)
    audit=doc.audit()
    require(doc.units==4 and not audit.errors and not audit.fixes,"Invalid wheel DXF")
    layers=defaultdict(list)
    for entity in doc.modelspace():
        require(entity.dxftype()=="LWPOLYLINE" and entity.closed and entity.dxf.layer in doc.layers,
                "Unlayered or open paths")
        loop=LinearRing(entity.get_points("xy"))
        require(loop.is_valid and loop.is_simple,"Invalid path in "+entity.dxf.layer)
        layers[entity.dxf.layer].append(loop)
    errors={}
    x=spec["x_mm"]+.021
    for piece in scene:
        if piece.meta["assembly_id"]!=axle+"-wheel-r":
            continue
        mesh=tr.Trimesh(piece.vertices,piece.faces,process=False)
        cut=mesh.section(X,[x,0,0])
        if cut is None:
            require(piece.id not in layers,"Unexpected cut present")
            continue
        independent=[LinearRing(p[:,1:]) for p in cut.discrete]
        paths=layers[piece.id]
        require(len(independent)==len(paths)>0,"Loop count for "+piece.id)
        costs=np.array([[p.hausdorff_distance(q) for q in paths] for p in independent])
        gaps=costs[linear_sum_assignment(costs)]
        require(gaps.max()<.008,f"Wrong cut {piece.id} / {gaps}")
        errors[piece.id]=gaps.tolist()
    # At six o'clock the top lug lies on the same longitudinal plane.
    counts={"acoustic-strip":2,"performance-rim":6,"tyre":2,"valve-core":2,"valve-sleeve":2,"valve-stem":2,
            "centre-cap":1,"lug-bolt-1":1,"lug-collar-1":2,"valve-pin":1,"valve":1}
    expected={f"{axle}-wheels-{axle}-{k}-r":v for k,v in counts.items()}
    require(set(errors)==set(layers) and {k:len(v) for k,v in errors.items()}==expected,
            "Unexpected wheel cuts")
    diagram(root,axle,x,spec,layers)
    return dict(file=str(dxf.relative_to(root)),sha256=sha256(dxf),station_mm=x,
                dxf_to_glb_hausdorff_mm=errors)


def diagram(root,axle,station,spec,layers):
    # Plot points are read from the DXF. The scale bars, guides and
    # text are annotations and are never exported as component paths.
    front=axle=="front"
    title=("Front" if front else "Rear")+" right"
    width=spec["bead_width_in"]*25.4
    c=spec["track_mm"]*.5
    eta=spec["offset_mm"]
    port=c+width*.5-30
    prefix=axle+"-wheels-"+axle+"-"
    ink="#18242c"
    grey="#62747c"
    accent="#bd6800"
    rule="#c2cdd0"
    label={"tyre":("Tire casing","#28363f"),"acoustic-strip":("Acoustic foam","#7295a2"),"performance-rim":("Forging","#a8bac2"),
           "valve-stem":("Rubber stem","#475560"),"valve-sleeve":("Sleeve","#9bbba9"),
           "valve-core":("Core","#637b87"),"valve-pin":("Pin","#28363f"),
           "valve":("Gold cap","#f2ae32")}
    g=[f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1600 910" width="1600" height="910" role="img" aria-label="{title} wheel section and valve detail">',
       '<defs><clipPath id="detail"><rect x="893" y="194" width="653" height="489"/></clipPath></defs>',
       '<rect width="1600" height="910" fill="#f8faf9"/>',
       '<g font-family="Arial, Helvetica, sans-serif" font-size="19" fill="'+ink+'">']
    def text(x,y,value,size=19,weight=400,color=ink,anchor="start"):
        g.append(f'<text x="{x}" y="{y}" font-size="{size}" font-weight="{weight}" fill="{color}" text-anchor="{anchor}">{value}</text>')
    def stroke(points,color=ink,w=1.4,dash=""):
        path=" ".join(f"{x:.2f},{y:.2f}" for x,y in points)
        g.append(f'<polyline points="{path}" fill="none" stroke="{color}" stroke-width="{w}" stroke-dasharray="{dash or "none"}"/>')
    def line(x1,y1,x2,y2,*opt):
        stroke([(x1,y1),(x2,y2)],*opt)
    def block(x,y,w,h,fill="none",edge="none",lw=1):
        g.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" fill="{fill}" stroke="{edge}" stroke-width="{lw}"/>')
    def dot(x,y,r,col):
        g.append(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{col}"/>')
    def draw(xc,zc,origin,base,scale):
        for key,(name,color) in label.items():
            paths=[]
            for loop in layers[prefix+key+"-r"]:
                if loop.bounds[1]>145:
                    continue
                pts=np.asarray(loop.coords)
                points=" ".join(f"{xc+(y-origin)*scale:.3f},{zc-(z-base)*scale:.3f}" for y,z in pts)
                paths.append("M"+points+"Z")
            require(paths,"Empty section "+name)
            g.append(f'<path d="{" ".join(paths)}" fill="{color}" stroke="{ink}" stroke-width=".92" fill-rule="evenodd"/>')
    def bar(x,y,size,txt):
        line(x,y,x+size,y,ink,2.5)
        for dx in [0,size]:
            line(x+dx,y-5,x+dx,y+5,ink,1.5)
        text(x+size+13,y+5,txt,16,500)
    text(54,52,"POLESTAR 2     /     MY24     /     LONG RANGE DUAL MOTOR     +     PERFORMANCE",16,700,grey)
    text(1546,52,"WHEEL STUDY     /     "+("01" if front else "02"),16,700,grey,"end")
    text(52,123,title+" wheel",49,700)
    text(1546,118,f'20 × {spec["bead_width_in"]:g} J     /     ET {eta:g}     /     245/40 R20',25,600,ink,"end")
    line(54,152,1546,152,rule)
    text(54,190,"A    Installed section",22,700)
    text(848,189,f"X = {station:.3f} mm",17,500,grey,"end")
    text(895,190,"B    Valve seat",22,700)
    text(1546,189,"Enlarged",17,500,grey,"end")
    scale=2.93
    draw(449,628,c,0.,scale)
    left,right=449-width*.5*scale,449+width*.5*scale
    for xx in [left,right]:
        line(xx,227,xx,350,grey,1.15)
        line(xx-4,238,xx+4,230)
    line(left,234,right,234,grey,1.15)
    block(312,218,274,33,"#f8faf9")
    text(449,240,f"Bead width   {width:.1f} mm",18,600,ink,"middle")
    text(449,463,"Air cavity",21,500,grey,"middle")
    text(449,488,"Assumed casing profile",15,400,grey,"middle")
    line(68,629,832,629,grey,1.1)
    text(74,667,"Inboard",17,400,grey)
    text(828,667,"Outboard",17,400,grey,"end")
    bar(338,662,50*scale,"50 mm")
    xx=449+scale*(port-c)
    block(xx-47,238,121,155,"none",accent,1.85)
    block(xx-47,238,28,28,accent)
    text(xx-33,259,"B",17,700,"white","middle")
    line(869,190,869,700,rule)
    g.append('<g clip-path="url(#detail)">')
    zoom=9.36
    ox,oz=1217,469
    draw(ox,oz,port,99.5,zoom)
    line(ox-104,oz+195,ox+141,oz-265,grey,1.2,"10 5 2 5")
    g.append("</g>")
    def tag(dy,z,mx,y,l,word):
        x0,y0=ox+dy*zoom,oz-(z-99.5)*zoom
        stroke([(x0,y0),(mx,y),(l,y)],grey)
        dot(x0,y0,3.1,ink)
        text(l+(8 if l>mx else -8),y+6,word,17,600,ink,"start" if l>mx else "end")
    tag(16.82,120.8,1408,302,1439,"Cap")
    tag(7.96,104.78,1407,377,1439,"Stem")
    tag(4.86,112.56,1131,312,1093,"Sleeve")
    tag(-8.75,99.22,1075,566,1025,"Foot")
    bar(920,664,10*zoom,"10 mm")
    line(54,720,1546,720,rule)
    for i,(name,color) in enumerate(label.values()):
        x=[54,258,491,667,901,1091,1234,1361][i]
        block(x,749,19,19,color,ink,.5)
        text(x+31,765,name,19,500)
    text(54,821,"Nominal wheel size and offset follow the MY24 chart. The well, bead, tire liner and valve interfaces are reconstructed.",20,500)
    text(54,858,"Study only. Thread forms, air sealing, deflection and physical fit remain unverified.",19,600,accent)
    g.append("</g></svg>")
    (root/"sections/wheels"/("factory20-"+axle+"-r.svg")).write_text("\n".join(g))


def run(root):
    setups=json.loads((root/"reports/wheels.json").read_text())
    rows={}
    for setup in setups:
        name=setup["id"]
        file=root/"layers"/(name+".glb")
        scene=list(glb(file))
        corners=[inspect(scene,setup,k,s) for k in ("front","rear") for s in "LR"]
        rows[name]=dict(sha256=sha256(file),corners=corners)
        if name=="factory20":
            rows[name]["sections"]={k:sections(root,k,scene,setup[k]) for k in ("front","rear")}
        print(name, "four port, bead and cavity checks passed")
    require(set(rows)==set(PHASE),"Missing wheel sets")
    return dict(fit_verified=False,scope="Inferred sections, no thread, load, pneumatic or compatibility validation.",
                wheel_layers=rows)


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    args=parser.parse_args()
    data=run(args.root)
    (args.root/"reports/inflation-check.json").write_text(json.dumps(data,indent=2,allow_nan=False)+"\n")
