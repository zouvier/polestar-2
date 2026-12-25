#include "roof_return.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2::roofside {
namespace {
constexpr V aft{1,0,0},out{0,1,0},up{0,0,1};
// The front pair is placed about 310 mm ahead of the upper door split.
// 70 mm projected pitch and the 765 mm spacing scenario are approximate.
// The rear pitch and slopes are assumptions. The web, backing and barrels
// always share a construction axis. None is a surveyed vehicle datum.
struct Region {
    const char* name;
    V middle;
    double ySlope,zSlope,frontDepth,backDepth,frontRelief,backRelief;
    V at(double dx)const{return middle+V{dx,dx*ySlope,dx*zSlope};}
};
const Region spans[]={
    {"Front roof carrier",{2254.,598.,1369.65},0.,4.1/70.,12.10,11.31,.82,1.92},
    {"Rear roof carrier",{3019.,598.94,1377.04},.577/70.,-3.24/70.,9.72,10.0,.35,.18}
};
constexpr double halfPitch=35.;

// A joggled local doubler returns to the side channel at its ends. The
// small clearances intentionally leave the lap and two pierced sheets
// separately inspectable. Welds, adhesive and hidden gauges are unknown.
BodyPanel plate(const Region& s){
    std::string name=std::string(s.name)+" doubler R";
    Patch f{name,{},false},g{name+" inside",{},false};
    for(P p:Poly{{-76,1},{-72,1},{-65,1},{-61,.97},{-57,.55},{-53,.08},{-49,0},
            {-45,0},{-35,0},{-21,0},{0,0},{21,0},{35,0},{45,0},{49,0},{53,.08},
            {57,.55},{61,.97},{65,1},{72,1},{76,1}}){
        auto& a=f.poles.emplace_back();
        auto& b=g.poles.emplace_back();
        double step=1.-std::abs(2.*p.y-1.);
        double chamfer=std::max(0.,(std::abs(p.x)-72.)*.63);
        for(double edge:{-1.,-.9,-.46,.38,.88,1.}){
            double dz=edge*(8.5-chamfer)-.65;
            // Roll the feet up the lower radius of the roof-side channel.
            double depth=p.x<0?s.frontDepth:s.backDepth;
            depth-=(p.x<0?s.frontRelief:s.backRelief)*ease((-dz-2.6)/5.6);
            auto v=s.at(p.x)+V{0.,-mix(.38,depth,p.y),dz};
            a.push_back(v);
            b.push_back(v+V{std::copysign(.79*step,-p.x),-1.28,0.});
        }
    }
    return {name,closeSheet(std::move(f),std::move(g))};
}
}
std::vector<BodyPanel> doublers(){return {plate(spans[0]),plate(spans[1])};}
bool isWall(const std::string& name){
    return name.starts_with("Roof rail facing ")||name.starts_with("A pillar facing ")||
           name.find(" roof carrier doubler ")!=std::string::npos;
}
void holes(const std::string& name,std::vector<openings::Hole>& cut){
    if(!isWall(name))return;
    for(auto& r:spans){
        bool doubler=name.starts_with(std::string(r.name)+" doubler ");
        if(!doubler&&!name.starts_with("Roof rail facing "))continue;
        for(double dx:{-halfPitch,halfPitch}){
            V p=r.at(dx);
            if(name.ends_with(" L"))p=mirrorY(p);
            cut.push_back({p,out,doubler?4.05:3.98,5.,64});
        }
    }
}
std::vector<Piece> nuts(){
    std::vector<Piece> pieces;
    for(auto& r:spans)for(double dx:{-halfPitch,halfPitch}){
        // Model the rolled lip, collapsed bulb and open barrel separately
        // from the pierced sheets. The smooth socket omits the thread.
        std::string name=std::string(r.name)+(dx<0?" forward insert":" aft insert");
        auto& stud=pieces.emplace_back(Piece{name,Graphite,{aft,out,up,r.at(dx)},{},{},{}});
        stud.y.turn({{2.88,-8.82},{3.34,-8.82},{3.68,-8.46},{3.68,-4.30},
            {3.94,-4.05},{4.54,-3.56},{4.87,-3.14},{4.92,-2.74},{4.56,-2.30},
            {4.16,-2.03},{3.72,-2.03},{3.72,2.58},{4.91,2.58},{5.14,2.82},
            {5.14,3.08},{4.83,3.39},{3.12,3.39},{2.68,3.03},{2.68,.92},
            {2.54,.54},{2.54,-8.48}},80);
    }
    return pieces;
}
void install(Model& m){
    for(auto& p:nuts()){
        auto part=profile::fromAxes(p.x,p.y,p.z,p.label).Transform(p.frame);
        m.both("Roof hardware",p.label,p.finish,part,Print::Skip,
               "Rivet nut concept. Position, axis, size and thread unverified");
    }
}
Json evidence(){
    // Keep study locations out of the surveyed mounts schema.
    Json pairs=Json::array();
    for(auto& r:spans)for(int hand:{-1,1}){
        Json ids=Json::array();
        for(double dx:{-halfPitch,halfPitch}){
            auto p=r.at(dx);
            ids.push_back({{"label",dx<0?"forward":"aft"},{"model_web_point_mm",{p.x,hand*p.y,p.z}}});
        }
        pairs.push_back({{"group",std::string(r.name)+(hand<0?" L":" R")},
            {"inward_model_axis",{0,-hand,0}},{"illustrative",ids}});
    }
    return {{"fit_verified",false},{"measured_mounts",Json::array()},
        {"source","https://www.polestar.com/us/manual/polestar-2/2024/article/a7a28377c8895798c0a801512be7171f/"},
        {"known","Two rivet nuts in each fixed upper door frame. Clip pins engage the pair."},
        {"unresolved",{"MY24 vehicle positions and axes","thread and diameter","rear pitch",
           "seal and clamp profile","body joint construction","MY22 dimensional equivalence"}},
        {"scope","Illustrative model axes only. No drill pattern, load rating or accessory fit."},
        {"survey","Measure all four pairs in one body frame with the doors open. Capture lip and seal profiles separately."},
        {"study_only",pairs}};
}
} // namespace p2::roofside
