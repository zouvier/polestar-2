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
    {1961.484,611.625,-.8,0.,1346.,true}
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
