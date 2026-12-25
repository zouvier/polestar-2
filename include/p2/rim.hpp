#pragma once
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <stdexcept>

namespace p2::rim {
struct Rail{
    Loop points;
    std::vector<double> travel;
    Rail(const Loop& ring,int start,int end,double vertical=1.){
        if(ring.empty())throw std::invalid_argument("Empty cut edge");
        int n=int(ring.size());
        double d=0;
        for(int j=start;;j+=start<end?1:-1){
            auto p=ring.at((j%n+n)%n);
            if(!points.empty()){
                auto delta=p-points.back();
                delta.z*=vertical;
                d+=length(delta);
            }
            points.push_back(p);
            travel.push_back(d);
            if(j==end)break;
        }
    }
    V operator()(double t)const{
        double d=t*travel.back();
        auto it=std::upper_bound(travel.begin(),travel.end(),d);
        if(it==travel.begin())return points.front();
        if(it==travel.end())return points.back();
        auto j=size_t(it-travel.begin());
        double a=(d-travel[j-1])/(travel[j]-travel[j-1]);
        return points[j-1]+a*(points[j]-points[j-1]);
    }
};
// Four exact boundary rails. Longitudinal travel is measured in the
// opening plane. The jamb curvature dies away towards mid-span.
struct Opening{
    Rail bottom,top,left,right;
    V outward;
    double width;
    Opening(const Loop& edge,int bl,int br,int tr,int tl,V n,double w):
        bottom(edge,bl,br,.28),top(edge,tl,tr-int(edge.size()),.28),
        left(edge,bl,tl),right(edge,br,tr),outward(normalize(n)),width(w){}
    V base(double u,double v)const{
        auto interp=[&](V a,V b){return a+(b-a)*v;};
        V a=interp(bottom(u),top(u));
        auto l=left(v)-interp(left(0),left(1));
        auto r=right(v)-interp(right(0),right(1));
        return a+l*std::pow(1.-u,7.)+r*std::pow(u,7.);
    }
    Patch fit(std::string name,int cols,int rows,double dx,double dz,double offset,
              double camber=0)const{
        Patch patch{name,{},false};
        for(int i=0;i<cols;++i){
            auto& line=patch.poles.emplace_back();
            double u=mix(dx/width,1.-dx/width,greville(i,cols));
            double vz=std::min(.25,dz/std::max(1.,top(u).z-bottom(u).z));
            for(int j=0;j<rows;++j){
                double v=mix(vz,1.-vz,greville(j,rows));
                double bulge=16.*u*(1.-u)*v*(1.-v);
                line.push_back(base(u,v)+outward*(offset+camber*bulge));
            }
        }
        return patch;
    }
};
// Map coordinates to a molded surface by distance along the component
// and physical Z. Intended for the strips of an optical assembly.
struct Face{
    const Patch& plate;
    V n;
    double width;
    double (*height)(double)=nullptr;
    V point(P p,double offset=0.)const{
        if(height)p.y=height(p.y);
        double u=clamp(p.x/width)*plate.spansU();
        double lo=0,hi=plate.spansV();
        V a=plate.at(u,lo),b=plate.at(u,hi);
        for(int i=0;i<14;++i){
            if(p.y<a.z||p.y>b.z)break;
            double v=mix(lo,hi,(p.y-a.z)/(b.z-a.z));
            V q=plate.at(u,v);
            if(std::abs(q.z-p.y)<1.e-7)return q+n*offset;
            if(q.z<p.y){lo=v;a=q;}else{hi=v;b=q;}
        }
        return a+(b-a)*((p.y-a.z)/(b.z-a.z))+n*offset;
    }
    // A ruled band on the face, including a pair of returns at the ends.
    Solid ribbon(const Loop& stations,double height,double depth,double step=6.)const{
        Net out;
        int nv=1;
        for(auto station:stations)
            nv=std::max(nv,int(std::ceil((station.z-station.y)/step)));
        Loop previous;
        auto h=n*depth;
        for(size_t i=0;i+1<stations.size();i++){
            auto p=stations[i],q=stations[i+1];
            int nu=std::max(1,int(std::ceil(length(q-p)/step)));
            for(int j=(i?1:0);j<=nu;j++){
                auto station=p+(q-p)*(double(j)/nu);
                Loop row;
                for(int k=0;k<=nv;k++){
                    V a=point({station.x,mix(station.y,station.z,double(k)/nv)},height);
                    row.push_back(a);
                    if(k&&previous.empty())out.quad(row[k-1],a,a-h,row[k-1]-h);
                    if(k&&i+2==stations.size()&&j==nu)out.quad(a,row[k-1],row[k-1]-h,a-h);
                    if(previous.empty())continue;
                    if(!k)out.quad(a,previous[k],previous[k]-h,a-h);
                    if(k==nv)out.quad(previous[k],a,a-h,previous[k]-h);
                    if(k){
                        out.quad(previous[k-1],row[k-1],a,previous[k]);
                        out.quad(previous[k-1]-h,previous[k]-h,a-h,row[k-1]-h);
                    }
                }
                previous=std::move(row);
            }
        }
        return out.solid("Light strip");
    }
    Solid piece(Poly path,double height,double depth,double step=7.)const{
        return drape(path,step,[&](P p){return point(p,height);},n*depth);
    }
};
inline void pair(std::vector<BodyPanel>& parts,BodyPanel right){
    if(!right.name.ends_with(" R"))throw std::logic_error("Missing side designation");
    parts.push_back(right);right.name.back()='L';
    for(auto& f:right.faces){
        for(auto& r:f.poles)for(auto& p:r)p=mirrorY(p);
        f.flip=!f.flip;
    }
    parts.push_back(std::move(right));
}
} // namespace p2::rim
