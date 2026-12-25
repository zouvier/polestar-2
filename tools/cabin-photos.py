"""Reproduce the seat and tunnel photo checks in docs/CABIN.md.

These are uncalibrated manual pixel picks. No dimension is certified.
The comparisons use public image references and require no downloads.
"""
import numpy as np
from scipy.optimize import least_squares
# board X=100, Y50 as origin. Right and near increase.
u=np.array([[70,20,301,40],[75,20,365,40],[90,20,559,40],[100,20,688,40],[115,20,881,40],
[80,30,411,124],[100,30,688,124],[115,30,896,124],[65,40,149,221],[100,40,688,221],[110,40,840,221],[130,40,1147,221],
[70,50,180,336],[75,50,268,336],[100,50,688,336],[115,50,939,336],[125,50,1104,336],
[85,60,412,478],[95,60,595,478],[100,60,688,478],[105,60,780,478],
[90,65,489,562],[100,65,688,562],[115,65,986,562],[85,70,373,657],[100,70,688,657],[115,70,1006,657],
[75,75,117,765],[90,75,459,765],[110,75,915,765],[125,75,1254,765]],float)
u[:,:2]=(u[:,:2]-[100,50])*10
p=np.c_[u[:,:2],np.ones(len(u))]
def res(l):
 H=np.r_[l,1.].reshape(3,3)
 a=p@H.T
 return (a[:,:2]/a[:,2:]-u[:,2:]).ravel()
l=least_squares(res,[1.68,0,688,0,1.38,336,0,-.001],loss='soft_l1').x
H=np.r_[l,1.].reshape(3,3)

c=np.array([696.,391.5]);z=H[:2,:2]-np.outer(c,H[2,:2]);a,b=np.linalg.norm(z,axis=0)
f=np.sqrt((a*a-b*b)/(H[2,1]**2-H[2,0]**2))
m=H.copy();m[:2,:]-=np.outer(c,H[2,:]);m[:2]/=f
m=m/np.linalg.norm(m[:,0]);x,y,q=m.T
n=np.cross(x,y)

def at(h,v):
 J=H.copy()
 t=q-h*n
 J[:,2]=np.r_[t[:2]*f+c*t[2],t[2]]/q[2]
 a=np.linalg.inv(J)@np.r_[v,1]
 return a[:2]/a[2]

print("Grid residual px, median and maximum",np.round(np.quantile(np.linalg.norm(
    res(l).reshape(-1,2),axis=1),[.5,1]),2))
print("Parallel plane above grid, bolt pitch, total length, mean slot interval, all mm")
# Aleto 32338541, scaled to 1392 x 783. Mount holes, ends and
# two circular features, then the 15 windows in the base.
pts=[[382,317],[1213,562],[319,298],[1250,573],[451,335],[1146,540],
     [526,353],[563,363],[600,375],[636,385],[674,397],[711,408],[749,419],
     [788,431],[828,443],[867,455],[908,467],[949,479],[991,491],[1033,504],[1075,516]]
for height in (0.,20.,40.,50.,60.):
    points=np.array([at(height,v) for v in pts])
    spans=np.linalg.norm(points[[0,2,6]]-points[[1,3,-1]],axis=1)
    print(height,*np.round(spans/[1.,1.,14.],2))
direction=points[1]-points[0]
scalar=((points[1]-points)@direction)/(direction@direction)*426.
windows=scalar[6:][::-1]
slope,intercept=np.polyfit(np.arange(15),windows,1)
print("Positions conditional on a 426 mm mount spacing",np.round(scalar[:6],1))
print("Window interval and first position",round(slope,3),round(intercept,3))
print("Maximum residual to linear window train",round(np.abs(
    windows-slope*np.arange(15)-intercept).max(),2))

# Homographies of inferred tangent rectangles. Ignore corner radius
# and lens distortion. Use the image centre and vary the focal length.
def ratio(title,size,pts,range_f):
    uv=np.asarray(pts,float)-np.array(size)*.5
    mat=[]
    for (x,y),(a,b) in zip(uv,[(0,0),(1,0),(0,1),(1,1)]):
        mat.append([a,b,1,0,0,0,-a*x,-b*x])
        mat.append([0,0,0,a,b,1,-a*y,-b*y])
    fit=np.r_[np.linalg.solve(mat,uv.ravel()),1.].reshape(3,3)
    results=[]
    for focal in range_f:
        x,y=(fit[:,:2]*np.array([1.,1.,focal])[:,None]).T
        results.append([np.linalg.norm(x)/np.linalg.norm(y),
                        (x@y)/np.linalg.norm(x)/np.linalg.norm(y)])
    print(title,"ratio, cosine at each trial focal length",np.round(results,3).tolist())

for title,pts in [("A5",[(257,193),(644,201),(262,560),(620,568)]),
                  ("B6",[(141,131),(451,30),(425.5,338.3),(760,133)])]:
    ratio(title,(914,609),pts,[650,800,930,1100])
ratio("Holder in vehicle",(870,870),[(61,236),(569,231),(30,717),(613,706)],[609,783,957])
ratio("Loose cassette",(940,529),[(337,57),(318,265),(523,64),(533,268)],[658,846,1034])
ratio("Open MY24",(800,533),[(145,274),(316,219),(176,432),(363,367)],[560,720,880])
