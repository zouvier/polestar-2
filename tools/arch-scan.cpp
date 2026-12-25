// Independent audit on the decoded GLB. No model code, wheel profile or CAD
// dependency. The caller feeds triangles in the original vehicle frame.
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
struct Point {
    double x,y,z;
    double r2() const {return x*x+z*z;}
    double det(Point b) const {return x*b.z-b.x*z;}
    Point lerp(Point b,double t) const {return {x+t*(b.x-x),y+t*(b.y-y),z+t*(b.z-z)};}
};

// Intersect the three triangle edges with a pair of parallel planes.
// Candidate vertices are original corners and crossings. In projection
// the closest point of their convex hull must lie on a chord unless the
// origin is inside. The stationary patches must all exclude the origin.
double radial(const Point (&t)[3],double low,double high,bool rolling){
    Point p[9];
    int n=0;
    for(int k=0;k!=3;++k){
        auto a=t[k], b=t[(k+1)%3];
        if(a.y>=low && a.y<=high)p[n++]=a;
        if(a.y>b.y)std::swap(a,b);
        for(double h:{low,high})
            if(h>a.y && h<b.y)p[n++]=a.lerp(b,(h-a.y)/(b.y-a.y));
    }
    if(!n)return -1;
    double best=p[0].r2();
    if(rolling){
        for(int i=1;i<n;++i)best=std::max(best,p[i].r2());
    }else{
        for(int i=0;i<n;++i){
            best=std::min(best,p[i].r2());
            for(int j=0;j<i;++j){
                auto a=p[i], b=p[j];
                double dx=b.x-a.x,dz=b.z-a.z,rr=dx*dx+dz*dz;
                if(rr>0)best=std::min(best,a.lerp(b,std::clamp(-(a.x*dx+a.z*dz)/rr,0.,1.)).r2());
            }
        }
    }
    return std::sqrt(best);
}
}

extern "C" int sweep_edges(const double* ptr,int count,double centre,double z0,double spacing,
                           double start,int len,int rolling,double* envelope){
    for(int f=0;f<count;++f,ptr+=9){
        Point t[3];
        for(int i=0;i<3;++i)t[i]={ptr[3*i]-centre,std::abs(ptr[3*i+1]),ptr[3*i+2]-z0};
        if(!rolling){
            double a=t[0].det(t[1]),b=t[1].det(t[2]),c=t[2].det(t[0]);
            // Strict interior cannot be inside a stationary triangle.
            if((a>0&&b>0&&c>0)||(a<0&&b<0&&c<0))return 2;
        }
        int first=int(std::floor((std::min({t[0].y,t[1].y,t[2].y})-start)/spacing));
        int last=int(std::floor((std::max({t[0].y,t[1].y,t[2].y})-start)/spacing));
        if(first<0||last>=len)return 1;
        for(int j=first;j<=last;++j){
            double r=radial(t,start+j*spacing,start+(j+1)*spacing,rolling);
            if(r>=0)envelope[j]=rolling?std::max(envelope[j],r):std::min(envelope[j],r);
        }
    }
    return 0;
}

// +Y or -Y depth buffer with a 1 mm grid. Input triangles are already shifted to the viewport.
extern "C" void raster(const double* ptr,int n,double* z,int* id,int w,int h,int index){
    for(int i=0;i<n;i++,ptr+=9){
        Point a{ptr[0],ptr[1],ptr[2]},b{ptr[3],ptr[4],ptr[5]},c{ptr[6],ptr[7],ptr[8]};
        int x0=std::max(0,int(std::ceil(std::min({a.x,b.x,c.x}))));
        int x1=std::min(w-1,int(std::floor(std::max({a.x,b.x,c.x}))));
        int z0=std::max(0,int(std::ceil(std::min({a.z,b.z,c.z}))));
        int z1=std::min(h-1,int(std::floor(std::max({a.z,b.z,c.z}))));
        Point d{b.x-a.x,b.y-a.y,b.z-a.z},e{c.x-a.x,c.y-a.y,c.z-a.z};
        double det=d.x*e.z-d.z*e.x;
        if(std::abs(det)<1.e-14)continue;
        for(int k=z0;k<=z1;k++)for(int j=x0;j<=x1;j++){
            double u=((j-a.x)*e.z-(k-a.z)*e.x)/det,v=((k-a.z)*d.x-(j-a.x)*d.z)/det;
            if(u< -1.e-9||v< -1.e-9||u+v>1.+1.e-9)continue;
            int pt=k*w+j;
            double t=a.y+u*d.y+v*e.y;
            if(t>z[pt]){
                z[pt]=t;
                id[pt]=index;
            }
        }
    }
}
