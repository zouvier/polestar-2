"""Check proportions against uncalibrated 800 x 450 donor photographs.
The stations are documented pixel picks, never body coordinates. No network access required.
"""
import argparse
import csv
import itertools
from pathlib import Path
import numpy as np

import p2_geometry as geo

up=np.array([np.sin(np.deg2rad(19.)),0.,np.cos(np.deg2rad(19.))])

def landmarks(models):
    def xyz(q):return models[q].vertices
    def local_h(q,centre=False):
        v=xyz(q)
        if centre:
            planes=models[q].solid().transform([[1,0,0,0],[0,0,1,0],[0,-1,0,0]]).slice(0.)
            u=np.vstack(planes.to_polygons())
            v=np.c_[u[:,0],np.zeros(len(u)),u[:,1]]
        return (v-[3074.,0.,642.])@up
    full=local_h('backrest-r-backrest-carrier-r')
    height=np.ptp(full)
    def ordinate(h):return (full.max()-h)/height
    def midpoint(a):return (a.min()+a.max())*.5
    door='ski-hatch-through-load-door'
    collar='backrest-r-through-load-bezel'
    z=local_h(door,True)
    wide=xyz('backrest-r-backrest-carrier-r')[:,1]
    left=xyz('backrest-l-backrest-carrier-l')[:,1]
    all_parts=np.concatenate([left,wide])
    width=np.ptp(xyz(door)[:,1])
    p={'leaf_top':ordinate(z.max()),'leaf_bottom':ordinate(z.min()),
       'bezel_top':ordinate(local_h(collar).max()),'bezel_base':ordinate(local_h(collar).min()),
       'leaf_pull':ordinate(midpoint(local_h('ski-hatch-through-load-pull'))),
       'side_recess':ordinate(midpoint(local_h('backrest-r-top-tether-bar-r'))),
       'leaf_width_in_wide':width/np.ptp(wide),'leaf_width_in_pair':width/np.ptp(all_parts),
       'split_in_pair':(wide.min()+left.max()-2*left.min())*.5/np.ptp(all_parts)}
    if 'backrest-r-centre-tether-bar' in models:
        p['centre_recess']=ordinate(midpoint(local_h('backrest-r-centre-tether-bar')))
        p['jaw'] =ordinate(midpoint(local_h('rear-seats-rear-catch-pin-r')))
        def span(n):return xyz('rear-seats-bench-'+n+'-r')[:,0]
        begin,end=span('nose').min(),span('seat-insert').max()
        p['front_break']=(span('nose').max()-begin)/(end-begin)
        p['rear_break']=(span('pad').max()-begin)/(end-begin)
        p['guide_span']=(midpoint(xyz('rear-seats-outer-guide-cover-r')[:,1])-midpoint(xyz('rear-seats-inner-guide-cover-r')[:,1]))/(2.*xyz('rear-seats-bench-outer-wrap-r')[:,1].max())
    p["hatch_centre"]=(midpoint(xyz(door)[:,1])-left.min())/np.ptp(all_parts)
    p["armrest"]=np.ptp(xyz("rear-armrest-centre-armrest")[:,1])/np.ptp(all_parts)
    return p
# Four scalar picks per ratio, all on the noted image coordinate.
data=[]
for key,px in zip(['bezel_top','leaf_top','leaf_pull','leaf_bottom','bezel_base','side_recess','centre_recess'],[153,164,197,291,342,235,320]):
    data.append(('aleR1',key,'v',84,px,84,397))
data.append(('aleR1','leaf_width_in_wide','u',261,353,232,577))
for key,px in zip(['bezel_top','leaf_top','leaf_pull','leaf_bottom','bezel_base','side_recess','centre_recess','jaw'],[170,181,214,313,367,249,343,186]):
    data.append(('aleG2',key,'v',96,px,96,416))
data.extend([('aleG2','leaf_width_in_pair','u',366,463,99,706),('aleG2','split_in_pair','u',99,334,99,706),
             ('aleB8','front_break','v',377,311,377,178),('aleB8','rear_break','v',377,254,377,178),
             ('aleB8','guide_span','u',147,294,88,709)])
data.extend([("aleG2","hatch_centre","u",99,414.5,99,706),("aleG0","armrest","u",305,462,37,748)])


def check(path,out):
    groups={"Rear seats","Backrest L","Backrest R","Rear armrest","Ski hatch"}
    measured=landmarks({v.id:v for v in geo.glb(path) if v.meta["class"] in groups})
    with out.open("w",newline="") as handle:
        w=csv.writer(handle)
        w.writerow(["photo","landmark","axis","start","stop","zero","end",
                    "observed","pick_3px_low","pick_3px_high","model","model_minus_observed"])
        for image,key,axis,x,y,s,t in data:
            ratio=(y-x)/(t-s)
            unknown=sorted(set((x,y,s,t)))
            # Shared reference pixels receive the same perturbation in each trial.
            options=[]
            for v in itertools.product((-3,3),repeat=len(unknown)):
                q={r:r+delta for r,delta in zip(unknown,v)}
                options.append((q[y]-q[x])/(q[t]-q[s]))
            w.writerow((image,key,axis,x,y,s,t,ratio,min(options),max(options),measured[key],measured[key]-ratio))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root",type=Path)
    parser.add_argument("--out",type=Path)
    args=parser.parse_args()
    out=args.out or args.root/"reports"/"rear-seat-proportions.csv"
    out.parent.mkdir(parents=True,exist_ok=True)
    check(args.root/"vehicle.glb",out)
    print(len(data),"proportions saved",out)
