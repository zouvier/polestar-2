#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace p2 {
namespace {
// The distance of two points minimized over rotation about the axle is
// exactly hypot(axial offset, radial offset). Project the two triangulated
// surfaces into that plane. This includes the web and inboard barrel and
// does not assume that a single cross-section captures the spoke shape.
//
// Within an axial slab, clip each triangle on both boundaries. The radius
// of this convex polygon attains every value between its closest and
// farthest projected points. An interval comparison then bounds the
// surface distance from below and above to within two slab widths.
// The bounds concern these triangles alone. They imply no tolerance on
// the vehicle or either of the unmeasured caliper and forging contours.
constexpr double pitch=.1;
using Interval=std::pair<double,double>;
using Slabs=std::map<int,std::vector<Interval>>;
struct Polygon{
    std::array<V,8> p;
    int n=0;
    Polygon clip(double y,bool greater)const{
        Polygon out;
        for(int i=0;i<n;++i){
            auto a=p[i],b=p[(i+1)%n];
            bool start=greater?a.y>=y:a.y<=y;
            if(start)out.p[out.n++]=a;
            if((a.y>y&&b.y<y)||(a.y<y&&b.y>y)){
                auto c=a+(b-a)*((y-a.y)/(b.y-a.y));c.y=y;
                out.p[out.n++]=c;
            }
        }
        return out;
    }
    Interval radius()const{
        double lo=1e30,hi=0;
        bool left=false,right=false;
        for(int i=0;i<n;++i){
            auto a=p[i],b=p[(i+1)%n];
            P q{a.x,a.z},d{b.x-a.x,b.z-a.z};
            double s=dot(d,d);
            auto v=q+d*(s>0?clamp(-dot(q,d)/s):0);
            lo=std::min(lo,dot(v,v));
            hi=std::max(hi,dot(q,q));
            double turn=a.x*b.z-b.x*a.z;
            left|=turn>0;right|=turn<0;
        }
        // If the axle passes through the projected polygon it may be
        // closer than the nearest edge. These wheel contours do not cross
        // the axle. Reject only a strict interior, never a collinear face.
        if(n>=3&&left!=right){
            double area=0;
            for(int i=1;i<n-1;i++){
                auto a=p[i]-p[0],b=p[i+1]-p[0];
                area+=a.x*b.z-b.x*a.z;
            }
            if(std::abs(area)>1.e-10)lo=0.;
        }
        return {std::sqrt(lo),std::sqrt(hi)};
    }
};
template<class Accept>
void visitRadial(const Solid& solid,const Axle& axle,bool left,Accept accept){
    V origin{axle.x(),axle.face(),Car::centerZ};
    auto mesh=solid.GetMeshGL64();
    for(size_t i=0;i<mesh.triVerts.size();i+=3){
        Polygon face;
        double lo=1.e9,hi=-1.e9;
        for(int j=0;j<3;j++){
            auto p=V(&mesh.vertProperties[mesh.triVerts[i+j]*mesh.numProp]);
            if(left)p.y=-p.y;
            p-=origin;
            face.p[face.n++]=p;
            lo=std::min(lo,p.y);
            hi=std::max(hi,p.y);
        }
        for(int j=int(std::floor(lo/pitch));j<=int(std::floor(hi/pitch));++j){
            auto patch=face.clip(j*pitch,true).clip((j+1)*pitch,false);
            if(patch.n)accept(j,patch.radius());
        }
    }
}
Slabs radial(const Solid& solid,const Axle& axle){
    Slabs bins;
    visitRadial(solid,axle,false,[&](int j,Interval d){bins[j].push_back(d);});
    for(auto& [index,edges]:bins){
        std::sort(edges.begin(),edges.end());
        size_t n=0;
        for(auto e:edges){
            if(!n||e.first>edges[n-1].second+1.e-10)edges[n++]=e;
            else edges[n-1].second=std::max(edges[n-1].second,e.second);
        }
        edges.resize(n);
    }
    return bins;
}
Json sweep(const Solid& rim,const Solid& caliper,const Axle& axle,const Slabs& b,bool valve=false){
    auto a=radial(rim,axle);
    double lo=1.e30,hi=1.e30;
    Json near;
    for(auto& [i,aa]:a)for(auto& [j,bb]:b){
        double delta=std::abs(i-j)*pitch;
        if(delta>hi+pitch)continue;
        for(auto [u,v]:aa)for(auto [s,t]:bb){
            double dr=std::max({0.,s-v,u-t});
            double lb=std::hypot(dr,std::max(0.,delta-pitch));
            double ub=std::hypot(dr,delta+pitch);
            lo=std::min(lo,lb);
            if(ub<hi){
                hi=ub;
                near={{valve?"valve_y_from_face_mm":"rim_y_from_face_mm",{i*pitch,(i+1)*pitch}},{"caliper_y_from_face_mm",{j*pitch,(j+1)*pitch}},
                      {valve?"valve_r_mm":"rim_r_mm",std::clamp(s,u,v)},{"caliper_r_mm",std::clamp(u,s,t)}};
            }
        }
    }
    if(near.is_null())throw std::logic_error("No rim or caliper triangles");
    const auto shared=rim^caliper;
    double volume=shared.IsEmpty()?0.:shared.Volume();
    auto gap=volume>0.?0.:clearance::surfaceSeparation(rim,caliper);
    if(volume>0.)lo=hi=0.;
    if(lo>gap+1.e-5||hi-lo>2.*pitch+1.e-6)throw std::runtime_error("Inconsistent wheel sweep");
    return {{"state",volume>0?"intersects_at_rest":lo>1.e-6?"separated_in_model":"rotation_unresolved"},
            {"static_shared_mm3",volume},{"static_surface_gap_mm",gap},
            {"rotating_surface_gap_bounds_mm",{lo,hi}},{"nearby_slabs",near}};
}
// For the liner and edge trim the relevant surfaces face inwards, well
// outside the hub. Bound the complete rim, tyre and wheel hardware
// outwards. If those envelopes overlap, their relative order is unknown
// and this test must not certify separation.
struct Limit {
    double r{};
    const Part* from=nullptr;
};
struct Edge {
    bool outer;
    int count=0;
    std::map<int,Limit> bins;
    explicit Edge(bool moving):outer(moving){}
    void add(const Part& part,const Axle& axle,bool left,double width=0.,double diameter=0.){
        auto solid=exchangeMesh(part);
        if(width>0.){
            V center{axle.x(),left?-axle.center():axle.center(),Car::centerZ};
            double dr=diameter/(2.*axle.wheel.radius()),dy=width/(high(solid).y-low(solid).y);
            // Only scale the tyre around the installed axle. The maximum
            // standard diameter includes growth. Leave the hub, arch,
            // brake, rim, hardware and body datums where they were.
            solid=solid.Translate(-center).Scale({dr,dy,dr}).Translate(center);
        }
        ++count;
        visitRadial(solid,axle,left,[&](int axis,Interval d){
            double r=outer?d.second:d.first;
            auto& p=bins[axis];
            if(!p.from||(outer?r>p.r:r<p.r))p={r,&part};
        });
    }
};
Json envelope(const Edge& rolling,const Edge& fixed){
    if(!rolling.count||!fixed.count)throw std::logic_error("Empty wheel envelope group");
    double lo=1.e30,hi=1.e30;
    Json witness;
    for(auto& [i,w]:rolling.bins)for(auto& [j,f]:fixed.bins){
        double delta=std::abs(i-j)*pitch;
        if(delta>hi+pitch)continue;
        double dr=f.r-w.r;
        // If the radii go through one another, the extrema still
        // provide two real witness points for an upper bound.
        double upper=std::hypot(dr,delta+pitch);
        lo=std::min(lo,std::hypot(std::max(0.,dr),std::max(0.,delta-pitch)));
        if(upper<hi){
            hi=upper;
            witness={{"rotating_part",w.from->name},{"stationary_part",f.from->name},
                     {"rotating_radius_mm",w.r},{"fixed_radius_mm",f.r},
                     {"wheel_y_from_face_mm",{i*pitch,(i+1)*pitch}},
                     {"fixed_y_from_face_mm",{j*pitch,(j+1)*pitch}}};
        }
    }
    if(witness.is_null()||hi+1.e-7<lo)throw std::runtime_error("Bad arch sweep");
    return {{"state",lo>1.e-6?"separated_in_model":"rotation_unresolved"},
            {"rotating_surface_gap_bounds_mm",{lo,hi}},{"upper_witness",witness},
            {"rotating_parts",rolling.count},{"fixed_parts",fixed.count}};
}
// Continental UK Tyre Databook 2025, printed pages 54, 60 and 66.
// Use explicit section, aspect, bead diameter and rim width matches.
// These are generic passenger-car limits, not measurements of POL tyres.
struct Casing {
    double width=0., diameter=0.;
    int page=0;
};
Casing maximum(const Wheel& w){
    if(w.section!=245.||(w.widthInches!=8.&&w.widthInches!=8.5&&w.widthInches!=9.))return {};
    double width=w.widthInches==8.?253.:w.widthInches==8.5?258.:263.;
    if(w.inches==19.&&w.aspect==45.)return {width,711.,54};
    if(w.inches==20.&&w.aspect==40.)return {width,712.,60};
    if(w.inches==21.&&w.aspect==35.)return {width,711.,66};
    return {};
}
Json archStudy(const Model& layer,const Model& body,const Axle& axle,bool left,Casing limit){
    const std::string end=left?" L":" R";
    const std::string row=axle.isFront?"Front":"Rear";
    Edge rolling(true),liners(false),arches(false);
    const Part* tyre=nullptr;
    for(auto& p:layer.parts){
        if(p.group!=row+" wheels"||!p.name.ends_with(end))continue;
        if(p.name==row+" tyre"+end)tyre=&p;
        else rolling.add(p,axle,left);
    }
    if(!tyre)throw std::logic_error("Missing casing");
    Edge sensitivity=rolling;
    rolling.add(*tyre,axle,left);
    for(auto& p:body.parts){
        if(!p.name.ends_with(end))continue;
        if(p.group=="Wheel wells"&&classify(p).title==row+" liner"+end)
            liners.add(p,axle,left);
        if(p.group=="Cladding"&&classify(p).title==row+" arch"+end)
            arches.add(p,axle,left);
    }
    Json gaps={{"liner_assembly",envelope(rolling,liners)},{"arch_trim",envelope(rolling,arches)}};
    if(limit.page){
        sensitivity.add(*tyre,axle,left,limit.width,limit.diameter);
        gaps["maximum_case"]={{"liner_assembly",envelope(sensitivity,liners)},
                              {"arch_trim",envelope(sensitivity,arches)}};
    }
    return gaps;
}
} // namespace
Json wheelStudy(const Model& layer,const Setup& chosen,const Model& body) {
    Json result={{"fit_verified",false},{"axial_slab_width_mm",pitch},{"motion_deg",360},
        {"scope","Right rim and valve against caliper assembly, pads, fittings and shield. Complete wheels against each liner and arch with fasteners on both sides. Y measured outwards from the inferred mounting face."},
        {"posture","Installed axes, zero steering and suspension travel. Includes the modelled tyre footprint swept rigidly. No road or other parts in the arch calculation."},
        {"limits","Numerical bounds apply to these triangulated proxies only. No vehicle tolerance, dynamic margin, real product fit or manufacturer conclusion."}};
    for(auto a:{chosen.front,chosen.rear}){
        std::string label=a.isFront?"Front":"Rear";
        const Part *rim=nullptr;
        std::vector<Solid> caliper,valve;
        for(auto& p:layer.parts){
            if(p.group==label+" wheels"&&p.name.ends_with(" rim R"))rim=&p;
            if(p.group==label+" wheels"&&p.name.ends_with(" R")&&p.name.find(" valve ")!=std::string::npos)
                valve.push_back(exchangeMesh(p));
            if(p.group=="Brakes"&&p.name.starts_with(label+" ")&&p.name.ends_with(" R")
               &&p.name.find("disc")==std::string::npos)caliper.push_back(exchangeMesh(p));
        }
        if(!rim||caliper.empty()||valve.size()!=5)throw std::logic_error("Incomplete wheel study");
        auto brakes=unite(caliper);
        auto fixed=radial(brakes,a);
        auto& axle=result[a.isFront?"front":"rear"];
        axle=sweep(exchangeMesh(*rim),brakes,a,fixed);
        axle["valve"]=sweep(unite(valve),brakes,a,fixed,true);
        auto limit=maximum(a.wheel);
        if(limit.page){
            double outside=a.center()+limit.width*.5;
            axle["maximum_case"]={{"width_mm",limit.width},{"diameter_mm",limit.diameter},
                {"outer_abs_y_mm",outside},{"inboard_of_body_extreme_mm",Car::width*.5-outside},
                {"source","Continental UK Tyre Databook 2025"},{"page",limit.page},
                {"scope","Separate scaled casing sensitivity. Maximum standard in-service dimensions include growth. No deflection model or fender coverage test."}};
        }
        for(bool left:{false,true})
            axle["wheelhouse"][left?"left":"right"]=archStudy(layer,body,a,left,limit);
    }
    return result;
}
} // namespace p2
