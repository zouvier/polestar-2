"""Estimate scale on the advertised, damaged 32262382 photographed on a mat.

See docs/STRUCTURE.md. The values below are hand-picked image landmarks
in the original 1920 x 1080 first and third photographs. The origins of the
working crops are added explicitly. No photos, network or CAD required.
This checks a broad layout assumption only. Do not transfer the points.
"""
import json
import numpy as np
from scipy.optimize import least_squares
from scipy.spatial.transform import Rotation


def fit(markers, offset, focus=None):
    grid=np.asarray([[10*x-1100,10*y-400,0.] for x,y,_,_ in markers])
    obs=np.asarray([[i,j] for _,_,i,j in markers])+offset
    mid=np.array([960.,540.])

    def camera(q):
        pitch,roll,yaw,f=q[:4]
        R=Rotation.from_euler("zyx",[yaw,roll,pitch],degrees=True).as_matrix()
        return R,float(f if focus is None else focus),q[4:]

    def residual(q):
        R,f,t=camera(q)
        xyz=grid@R.T+t
        return (mid+f*xyz[:,:2]/xyz[:,2:]-obs).ravel()

    result=least_squares(residual,[-62,0,0,1480.,-20,118,1400])
    if not result.success:
        raise ValueError("Mat calibration failed")
    R,f,t=camera(result.x)
    pixels=np.linalg.norm(residual(result.x).reshape(-1,2),axis=1)

    def intersect(points,origin=(0.,0.,0.),normal=(0.,0.,1.)):
        eye=-R.T@t
        d=np.c_[(np.asarray(points)-mid)/f,np.ones(len(points))]@R
        return eye+d*((origin-eye)@normal/(d@normal))[:,None]

    return intersect,dict(points=len(grid),focal_px=round(f,1),
                          median_px=round(float(np.median(pixels)),2),
                          worst_px=round(float(pixels.max()),2))


def samples(rows,ticks):
    return [(x,y,u,v) for y,a,b,c,d in rows
            for x,u,v in ((72.5,a,b),(147.5,c,d))]+ticks


def calibration(focus=None):
    # Each numeral is centred in a tile. A 5 cm label increment is
    # interpreted as 50 mm. This scale is an assumption.
    first=[(60,412,369,1234,367),(65,399,397,1255,395),
           (70,387,425,1277,425),(75,374,459,1301,459)]
    row=[(65+5*i,37.5,u,v) for i,(u,v) in enumerate([
         (385,269),(432,269),(479,268),(525,267),(572,267),(619,266),
         (665,266),(712,266),(758,266),(806,265),(851,265),(898,265),
         (945,264),(991,264),(1038,264)])]
    row += [(72.5,k,a,b) for k,a,b in [(15,490,186),(20,483,202),
            (25,476,219),(35,460,257),(40,453,278),(45,446,298),(50,434,320)]]
    mat,primary=fit(samples(first,row),[265,419],focus)
    third=[(25,464,56,1213,56),(35,443,106,1244,104),(40,431,132,1262,129),
           (45,418,162,1280,158),(50,404,193,1300,189),(60,373,262,1347,260),
           (65,356,301,1371,299),(70,337,343,1400,343),(75,317,390,1430,393)]
    other=[(60+5*i,37.5,u,v) for i,(u,v) in enumerate([
           (299,122),(354,122),(408,122),(463,121),(517,121),
           (571,121),(626,121),(680,120),(734,120),(788,120),
           (843,119),(897,119),(952,118),(1007,118),(1061,118),
           (1116,118),(1170,118),(1226,118),(1280,117)])]
    rear,secondary=fit(samples(third,other),[210,515],focus)
    return mat,primary,rear,secondary


def distance(pair):
    return float(np.linalg.norm(pair[0]-pair[1]))


def estimate(focus=None):
    mat,primary,rear,secondary=calibration(focus)
    # Hole centres on both feet. The thickness and any stand-off from
    # the mat affect scale. Z is positive down in this camera frame.
    one=np.array([[156,329],[246,336],[1250,313],[1340,305]])+[265,419]
    heights={}
    for z in (0.,-5.,-10.):
        p=mat(one,[0.,0.,z])
        heights[str(abs(z))]=np.array([distance(p[[0,3]]),distance(p[[1,2]]),
                                   distance(p[:2]),distance(p[2:])]).round(1).tolist()
    # Angle of the plate to the bed is unknown. Compare two plausible
    # interpretations, plus an orientation fitted to the first view.
    a,b=rear([[414,760],[1589,762]])
    d=(b-a)/distance([a,b])
    left=np.array([[193,139],[307,124],[198,341],[343,351]])+[39,364]
    right=np.array([[256,136],[139,122],[254,343],[105,353]])+[1507,364]
    def span(lean):
        n=np.array([-d[1],d[0],lean])
        p,q=rear(left,a,n),rear(right,a,n)
        return np.linalg.norm(p-q,axis=1)

    target=np.array(heights["5.0"][:2])
    adjusted=least_squares(lambda x: span(x[0])[:2]-target,[-.2]).x[0]
    return dict(mat_first=primary,mat_third=secondary,
                first_outer_inner_and_pitches_mm=heights,
                third_upright_mm=span(0.).round(1).tolist(),
                third_lean_minus_0_20_mm=span(-.2).round(1).tolist(),
                fitted_lean=round(float(adjusted),3),
                third_with_fitted_lean_mm=span(adjusted).round(1).tolist())


if __name__=="__main__":
    print(json.dumps(dict(estimated_focus=estimate(),fixed_1350_px=estimate(1350.),
                          physical_datum=False),indent=2))
