#include "p2/surface.hpp"
#include <manifold/polygon.h>
#include <stdexcept>
#include <algorithm>
namespace p2 {
namespace {
// Convert the first and last spans of a uniform periodic B-spline into
// clamped spans by knot insertion. Adjacent patches share their exact edge.
Loop interval(const Loop& row,int first,int last){
    int n=int(row.size());
    auto pt=[&](int i){return row[(i+n)%n];};
    auto evaluated=[&](int i){return (pt(i-1)+pt(i)*4.+pt(i+1))/6.;};
    Loop out{evaluated(first),(pt(first)*2.+pt(first+1))/3.};
    for(int i=first+1;i<last;i++)out.push_back(pt(i));
    out.push_back((pt(last)*2.+pt(last-1))/3.);
    out.push_back(evaluated(last));
    return out;
}
template<class T> std::vector<T> periodic(const std::vector<T>& p,int steps) {
    if(p.size()<3||steps<1)throw std::invalid_argument("Invalid periodic contour");
    std::vector<T> q;
    auto at=[&](size_t i){return p[i%p.size()];};
    for(size_t i=0;i<p.size();++i){
        T a=at(i+p.size()-1), b=at(i), c=at(i+1), d=at(i+2);
        for(int j=0;j<steps;j++){
            double t=double(j)/steps,u=1-t;
            q.push_back((a*(u*u*u)+b*(4.-6.*t*t+3.*t*t*t)+c*(4.-6.*u*u+3.*u*u*u)+d*(t*t*t))/6.);
        }
    }
    return q;
}
template<class T> std::vector<T> clamped(const std::vector<T>& p,int steps){
    if(p.size()<4||steps<1)throw std::invalid_argument("Invalid clamped contour");
    std::vector<T> q;
    int spans=int(p.size())-3;
    for(int k=0;k<spans;++k)for(int j=0;j<steps;j++){
        double t=k+double(j)/steps;
        T local[]{p[k],p[k+1],p[k+2],p[k+3]};
        for(int r=1;r<=3;r++)for(int i=3;i>=r;i--){
            double lo=std::max(0,k+i-3), hi=std::min(spans,k+i+1-r);
            auto w=(t-lo)/(hi-lo);
            local[i]=local[i-1]*(1.-w)+local[i]*w;
        }
        q.push_back(local[3]);
    }
    q.push_back(p.back());return q;
}
} // namespace
std::vector<Patch> rolledBand(std::string name,const std::vector<Bands>& sections) {
    if(sections.empty()||sections[0].size()<4||sections[0][0].size()<4)
        throw std::invalid_argument("Insufficient control points for "+name);
    int n=int(sections[0][0].size());
    std::vector<Patch> faces;
    for(const auto& rows:sections){
        if(rows.size()<4)throw std::invalid_argument("Too few section poles in "+name);
        for(auto& r:rows)if(int(r.size())!=n)throw std::invalid_argument("Inconsistent rails in "+name);
        for(int k=0;k<4;++k){
            auto& f=faces.emplace_back(Patch{name+" "+std::to_string(faces.size()),{},false});
            for(const auto& rail:rows){
                auto part=interval(rail,k*n/4,(k+1)*n/4);
                f.poles.resize(part.size());
                for(size_t i=0;i<part.size();i++)f.poles[i].push_back(part[i]);
            }
        }
    }
    return faces;
}
Solid sampleCapped(const Bands& net,int lengthSteps,int ringSteps){
    // Use the same clamped lengthwise and periodic section splines that
    // the native exporter sews into a solid, with two planar ends.
    Bands along;
    for(size_t j=0;j<net.front().size();j++){
        Loop column;
        for(auto& row:net)column.push_back(row[j]);
        along.push_back(openSpline(column,lengthSteps));
    }
    Bands skin;
    for(size_t i=0;i<along.front().size();i++){
        Loop row;
        for(auto& col:along)row.push_back(col[i]);
        skin.push_back(closedSpline(row,ringSteps));
    }
    return loftRings(skin);
}
Solid sampleBand(const std::vector<Patch>& faces,int along,int across){
    if(faces.empty()||along<1||across<1)throw std::invalid_argument("Invalid band sampling");
    Net n;
    for(auto& p:faces){
        int nu=p.spansU()*along,nv=p.spansV()*across;
        Loop prev;
        for(int i=0;i<=nu;i++){
            Loop cur;cur.reserve(nv+1);
            for(int j=0;j<=nv;j++){
                cur.push_back(p.at(double(i)/along,double(j)/across));
                if(i&&j)n.quad(prev[j-1],cur[j-1],cur[j],prev[j],p.flip);
            }
            prev=std::move(cur);
        }
    }
    return n.solid(faces.front().name);
}
Loop clampedInterval(const Loop& ring,int first,int last){return interval(ring,first,last);}
Loop closedSpline(const Loop& p,int s){return periodic(p,s);}
Poly closedSpline(const Poly& p,int s){return periodic(p,s);}
Loop openSpline(const Loop& p,int s){return clamped(p,s);}
Poly openSpline(const Poly& p,int s){return clamped(p,s);}
Poly roundedPath(const Poly& p,double step){
    Poly q;
    for(size_t i=0;i+1<p.size();i++){
        int n=std::max(1,int(std::ceil(length(p[i+1]-p[i])/step)));
        for(int j=0;j<n;j++)q.push_back(p[i]+(p[i+1]-p[i])*(double(j)/n));
    }
    if(!p.empty())q.push_back(p.back());
    return q;
}
std::vector<Patch> closeSheet(Patch outer,Patch inner){
    if(outer.poles.size()!=inner.poles.size()||outer.poles.empty()||
       outer.poles[0].size()!=inner.poles[0].size())
        throw std::invalid_argument("Incompatible sheet faces");
    std::vector<Patch> faces{outer,inner};
    faces.front().flip=false;faces.back().flip=true;
    auto a=int(outer.poles.size()),b=int(outer.poles[0].size());
    auto next=[&](int edge){
        auto& side=faces.emplace_back(Patch{outer.name+" edge "+std::to_string(edge),{},true});
        int n=edge%2?b:a;
        for(int j=0;j<n;++j){
            int x=edge==1?a-1:edge==3?0:edge==0?j:n-1-j;
            int y=edge==0?0:edge==2?b-1:edge==1?j:n-1-j;
            V p=outer.poles[x][y],q=inner.poles[x][y];
            side.poles.push_back({p,(p*2.+q)/3.,(p+q*2.)/3.,q});
        }
    };
    for(int k=0;k<4;++k)next(k);
    return faces;
}
std::vector<Patch> closeSheet(Patch outer,V depth){
    auto inner=outer;
    for(auto& r:inner.poles)for(auto& v:r)v+=depth;
    inner.name+=" inside";
    return closeSheet(std::move(outer),std::move(inner));
}
double greville(int i,int count){
    const int n=count-3;
    double t=0;
    for(int j=-2;j<=0;++j)t+=std::clamp(i+j,0,n);
    return t/(3.*n);
}
Solid roundedPlate(Poly xy,double low,double high,double radius) {
    return roundedPlate(std::move(xy),low,high,radius,4);
}
Solid roundedPlate(Poly xy,double low,double high,double radius,int steps) {
    if(steps<=0)throw std::invalid_argument("Empty rolled edge");
    size_t n=xy.size();
    if(n<3||!(high>low)||!(radius>0))throw std::invalid_argument("Invalid edge radius or plate");
    double area=0;
    for(size_t i=0;i<n;++i)area+=cross(xy[i],xy[(i+1)%n]);
    if(area<0)std::reverse(xy.begin(),xy.end());
    radius=std::min(radius,.49*(high-low));
    Poly inset;
    for(size_t i=0;i<n;++i){
        P u=normalize(xy[i]-xy[(i+n-1)%n]),v=normalize(xy[(i+1)%n]-xy[i]);
        P t=normalize(u+v);
        inset.push_back(xy[i]+P{-t.y,t.x}*(radius/std::max(.45,dot(t,u))));
    }
    auto point=[&](size_t i,double scale,double z){
        P p=xy[i]+(inset[i]-xy[i])*scale;
        return V{p.x,p.y,z};
    };
    Net mesh;
    Loop prev;
    for(int side:{0,1}){
        for(int j=0;j<=steps;++j){
            double angle=(side?j:j-steps)*pi/(2.*steps);
            double z=(side?high-radius:low+radius)+radius*std::sin(angle);
            Loop cur;
            for(size_t i=0;i<n;i++)cur.push_back(point(i,1.-std::cos(angle),z));
            if(!prev.empty())for(size_t i=0;i<n;i++){
                size_t next=(i+1)%n;
                mesh.quad(prev[i],prev[next],cur[next],cur[i]);
            }
            prev=std::move(cur);
        }
    }
    for(auto f:manifold::Triangulate({inset})){
        auto cap=[&](double z,bool rev){
            V a=point(f.x,1,z),b=point(f.y,1,z),c=point(f.z,1,z);if(rev)std::swap(b,c);
            mesh.quad(a,b,c,a);
        };
        cap(low,true);cap(high,false);
    }
    return mesh.solid("Rolled plate");
}
} // namespace p2
