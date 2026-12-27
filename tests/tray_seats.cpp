// Focused p2core test. Vehicle mm, +Z from the existing head seats.
// Inspect the model solids independently of the fastener recipes.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/front_floor.hpp"
#include "p2/impact.hpp"
#include "p2/linkages.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
constexpr V up{0,0,1};
void require(bool ok,const std::string& detail){
    if(!ok)throw std::runtime_error(detail);
}
const Solid& part(const Model& m,const std::string& label){
    for(const auto& p:m.parts)if(p.name==label){
        require(links::track(p).empty(),label+" moved");
        if(label.starts_with("Tray seat ")||label.starts_with("Tray service collar "))
            require(classify(p).role=="hardware"&&p.op==Print::Skip,label+" classification");
        return p.solid;
    }
    throw std::runtime_error("Missing "+label);
}
std::vector<double> cuts(const Solid& s,V o,V axis,double lo,double hi){
    std::vector<double> hits;
    for(auto h:s.RayCast(o+lo*axis,o+hi*axis)){
        double t=lo+(hi-lo)*h.distance;
        if(hits.empty()||t-hits.back()>1e-6)hits.push_back(t);
    }
    return hits;
}
bool intersects(const Solid& s,const Solid& t){
    auto common=s^t;
    require(common.Status()==Solid::Error::NoError,"Boolean failed");
    return !common.IsEmpty()&&common.Volume()>0;
}
double gap(const Solid& s,const Solid& t){
    double d=s.MinGap(t,4.);
    require(d>.1&&!intersects(s,t),"Interference or insufficient model relief");
    return d;
}
Solid rearRail(){
    for(const auto& p:impact::fittings())if(p.name=="Front lower frame rear rail"){
        auto f=p.datum;
        auto raw=profile::mesh(p.section).Transform({f.u,f.normal,-f.v,f.origin});
        return openings::pierce(raw,p.name);
    }
    throw std::runtime_error("Missing rear rail");
}
void station(const Model& m,const Solid& rail,int id,V o){
    auto tag=std::to_string(id);
    const auto& bolt=part(m,"Tray seat screw "+tag);
    const auto& sleeve=part(m,"Tray seat keeper "+tag);
    const auto& collar=part(m,"Tray service collar "+tag);
    const auto& tray=part(m,"Front service shield");
    const auto& guard=part(m,"Front splash shield");
    const auto& host=id<=5?part(m,"Lower radiator support"):rail;
    auto check=[&](bool ok,const char* what){require(ok,"Tray "+tag+" "+what);};
    auto axial=[&](const Solid& s,V offset){return cuts(s,o+offset,up,-5.,30.);};
    auto flange=axial(bolt,{9.6,0.,0.});
    check(flange.size()==2&&std::abs(flange.back())<.001,"flange seat");
    double tip=high(bolt).z-o.z;
    check(std::abs(tip-flange.back()-21.5)<.001&&std::abs(low(bolt).z-o.z+4.1)<.001,"tip or head");
    check(sleeve.Genus()==1&&collar.Genus()==1&&axial(collar,{}).empty()&&
          axial(sleeve,{}).empty()&&axial(host,{}).empty()&&
          axial(tray,{}).empty()&&axial(guard,{}).empty(),"blocked centre");
    // A full-diameter gauge through the occupied depth. Deliberately
    // wider and translated gauges must fail against the actual bore.
    auto gauge=[&](const Solid& target,double r,double dx){
        auto rod=Solid::Cylinder(tip,r,r,{72}).Translate(o+V{dx,0,0});
        return intersects(rod,target);
    };
    check(!gauge(sleeve,3.,0)&&gauge(sleeve,3.45,0)&&gauge(sleeve,3.,.48),"keeper controls");
    check(!gauge(collar,3.,0)&&gauge(collar,3.95,0)&&gauge(collar,3.,.95),"collar controls");
    check(!clearance::linearContact(tray,sleeve,{0,0,-176.}).found,"tray catches keeper lip");
    double inner=gap(bolt,sleeve),outer=gap(sleeve,host),foot=gap(sleeve,tray);
    gap(bolt,tray);gap(bolt,host);gap(bolt,collar);gap(collar,host);gap(collar,tray);
    check(std::abs(gap(collar,sleeve)-.24)<.001,"collar end clearance");
    if(id<=5){gap(sleeve,guard);gap(bolt,guard);gap(collar,guard);}
    double overlap=100.,past=100.;
    for(int i=0;i<48;++i){
        double angle=(i+.37)*2.*pi/48.;
        V r{std::cos(angle),std::sin(angle),0};
        auto depth=[&](const Solid& s,double t,double radius){
            auto h=cuts(s,o+t*up,r,0.,11.);
            check(!h.empty()&&std::abs(h.front()-radius)<.025,"radius or axis");
        };
        for(double t:{1.,10.,20.9}){
            depth(bolt,t,3.);
            depth(t<2.?collar:sleeve,t,t<2.?3.72:3.26);
        }
        auto head=axial(bolt,6.*r),keeper=axial(collar,6.*r),back=axial(sleeve,6.*r);
        check(keeper.size()==2&&back.size()==6,"shoulder count");
        keeper.insert(keeper.end(),back.begin(),back.end());
        auto panel=axial(tray,6.*r),wall=axial(host,6.*r);
        check(head.size()==2&&std::abs(head.back())<.001,"bearing datum");
        check(keeper.size()==8&&panel.size()==2&&wall.size()==(id<=5?2:4),"missing land");
        auto relief=[&](double d){check(d>.1&&d<2.,"unsupported shoulder");};
        relief(keeper[0]-head[1]);relief(panel[0]-keeper[1]);relief(keeper[2]-panel[1]);
        relief(wall[0]-keeper[5]);relief(keeper[6]-wall[1]);
        check(std::abs(panel[1]-panel[0]-4.6)<.002,"tray wall");
        check(std::abs(wall[1]-wall[0]-(id<=5?4.8:2.8))<.002,"support wall");
        depth(tray,.5*(panel[0]+panel[1]),5.4);
        depth(host,.5*(wall[0]+wall[1]),5.2);
        if(id<=5){
            auto splash=axial(guard,9.6*r);
            check(splash.size()==2&&std::abs(splash[1]-splash[0]-4.1)<.002,"splash wall");
            depth(guard,.5*(splash[0]+splash[1]),9.15);
            past=std::min(past,tip-splash[1]);
            // The keeper spans the support, not the short screw.
            check(tip>wall[0]&&tip<wall[1],"support depth");
        }else{
            past=std::min(past,tip-wall[1]);
            check(wall[2]-tip>2.6&&wall[2]>high(sleeve).z-o.z,"upper rail wall");
            depth(host,.5*(wall[2]+wall[3]),5.2);
        }
        // Bound the full-radius overlap conservatively. Avoid counting
        // the two entry chamfers as possible thread-bearing length.
        auto guide=axial(sleeve,3.30*r),stem=axial(bolt,2.98*r);
        check(guide.size()==2&&stem.size()==2&&guide[0]>panel[1]&&guide[1]>tip,
              "guide, receiver or shaft");
        overlap=std::min(overlap,stem[1]-guide[0]-.10);
    }
    check(overlap>11.8&&past>6.,"short reach");
    std::cout<<"Tray "<<id<<" length "<<tip-flange.back()
             <<(id<=5?" past splash >= ":" past rail lower wall >= ")<<past
             <<" sampled straight overlap >= "<<overlap<<" gaps to bolt/support/tray "
             <<inner<<" "<<outer<<" "<<foot<<'\n';
}
} // namespace
int main()try{
    Model m;
    foredeck::addFrontShields(m);
    checkLabels(m);
    auto rail=rearRail();
    int id=0;
    for(V o:std::array<V,7>{{{332,0,165.456},{332,360,165.456},{332,-360,165.456},
            {430,487,158.652},{430,-487,158.652},{686,283,154.4},{686,-283,154.4}}})
        station(m,rail,++id,o);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
