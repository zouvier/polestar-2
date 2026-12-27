// Supplemental oblique probes of both screen posts, in model mm.
// The two original screen tests retain the area, step and 3D gap limits.
#include "p2/assembly.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
const Solid& get(const Model& model,const std::string& name){
    for(auto& p:model.parts)if(p.name==name)return p.solid;
    throw std::runtime_error("Missing "+name);
}
struct Probe {
    double x,y,u,v,level;
    bool fold;
    V at(int hand,double z)const{
        return {x-u*(z-1378.),hand*(y-v*(z-1378.)),z};
    }
};
// Image coordinates follow the visible glass edge. Include the turn
// beyond the upper corner and the low run-in above the wiper channel.
constexpr Probe views[]{
    {1020.529,687.190,.8,0.,996.,false},
    {1400.875,445.478,0.,.7,1044.,false},
    {1403.875,429.076,0.,.75,1045.,false},
    {1406.375,412.701,0.,.8,1045.,false},
    {1659.197,486.719,-.6,.6,1070.,false},
    {1957.7834992,608.3098399,-.8,.25,1366.,false},
    {1959.721,611.887,-.8,0.,1345.,true},
    {1961.484,611.625,-.8,0.,1346.,true},
    // Along the upper post into the underside of the seal.
    {1971.3,608.5,-1.35,.15,1336.,false},
    // Approach the inner wall from below, then graze the outer roll.
    {1976.375,605.875,-1.5,0.,1347.,false},
    {1975.625,607.125,-1.5,-.15,1344.,false},
    {1960.6875,612.5625,-.9,0.,1329.,false},
    // Bracket the lower roll and the forward end of the post return.
    {1972.1,608.8,-1.2,.20,1327.,false},
    {1971.8,608.6,-1.2,.225,1327.,false},
    {1964.2,610.3,-1.4,.225,1332.,false},
    {1965.2,610.9,-1.45,.20,1332.,false},
    {1966.2,610.2,-1.45,.225,1332.,false},
    {1967.7,609.9,-1.5,.225,1332.,false}
};
void check(bool ok,std::string reason){
    if(!ok)throw std::runtime_error(reason);
}
void inspect(const Model& model,const Solid& plate){
    auto& rubber=get(model,"Windscreen seal");
    auto& glass=get(model,"Windscreen");
    check(plate.Decompose().size()==1&&plate.Genus()==0,"Split leading sheet");
    check(rubber.Decompose().size()==1&&rubber.Genus()==1,"Broken seal loop");
    for(int hand:{-1,1}){
        const std::string side=hand<0?" L":" R";
        auto& cover=get(model,"A pillar applique"+side);
        check(rubber.MinGap(cover,3.)>1.54,"Crowded post"+side);
        // The open side seam beyond the return must stay clear.
        const Probe seam{1962.125,597.625,0.,.75,1332.,false};
        check(rubber.RayCast(seam.at(hand,1450.),seam.at(hand,seam.level)).empty(),
              "Closed side seam"+side);
        const auto& end=views[std::size(views)-1];
        auto notch=box(end.at(hand,end.level),{22.,12.,14.});
        auto cut=(rubber-notch).RayCast(end.at(hand,1450.),end.at(hand,950.));
        check(cut.empty(),"Missed cut in post return"+side);
        for(auto probe:views){
            const auto& body=probe.fold?plate:rubber;
            auto name=(probe.fold?"metal":"rubber")+side+" at "+std::to_string(probe.x);
            auto a=probe.at(hand,1450.),b=probe.at(hand,950.);
            auto hits=body.RayCast(a,b);
            check(hits.size()==2,"Missing material on "+name);
            auto top=hits[0].position,base=hits[1].position;
            if(top.z<base.z)std::swap(top,base);
            check(std::abs(top.z-probe.level)<3.,"Wrong first surface on "+name);
            check(length(top-base)>.9,"Grazing edge on "+name);
            for(auto piece:{&glass,&cover,probe.fold?&rubber:&plate})
                check(piece->RayCast(a,top).empty(),"Masked probe on "+name);
            std::cout<<name<<" Z "<<top.z<<" chord "<<length(top-base)<<'\n';
        }
        // At the tangent the line just crosses the rounded shoulder.
        // This is a silhouette check. The deeper cuts below test thickness.
        for(double x:{1964.859375,1964.921875}){
            const Probe edge{x,610.578125,-1.45,.225,1329.5,false};
            auto hits=rubber.RayCast(edge.at(hand,1450.),edge.at(hand,950.));
            check(hits.size()==2&&std::abs(hits.front().position.z-edge.level)<.5,
                  "Missed post shoulder"+side);
        }
    }
}
}
int main()try{
    using namespace p2;
    Skin skin{makePatches(),{},{}};
    Model m;
    addGlazing(m,skin);
    for(auto& p:bodyPanelPatches(skin))if(p.name=="Roof leading panel"){
        inspect(m,adaptiveBand(p.faces,.039));
        return 0;
    }
    throw std::runtime_error("Missing leading panel");
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
