// Focused p2core check for the four overlapping tray edge stations.
// All depths in vehicle mm, measured from the screw bearing along +Z.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/front_floor.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
constexpr V up{0,0,1};
void check(bool ok,const std::string& error){
    if(!ok)throw std::runtime_error(error);
}
const Solid& find(const Model& m,const std::string& label){
    for(const auto& p:m.parts)if(p.name==label){
        check(links::track(p).empty()&&p.op==Print::Skip,label+" classification");
        if(label.starts_with("Tray edge "))
            check(classify(p).role=="hardware",label+" hardware");
        return p.solid;
    }
    throw std::runtime_error("Missing "+label);
}
bool crosses(const Solid& a,const Solid& b){
    auto v=a^b;
    check(v.Status()==Solid::Error::NoError,"Intersection failed");
    return !v.IsEmpty()&&v.Volume()>1.e-8;
}
std::vector<double> ray(const Solid& s,V o,V d,double length){
    std::vector<double> r;
    for(const auto& h:s.RayCast(o,o+d*length)){
        double t=h.distance*length;
        if(r.empty()||t-r.back()>1.e-6)r.push_back(t);
    }
    return r;
}
void inspect(const Model& m,int number,double y){
    auto n=std::to_string(number);
    const auto& bolt=find(m,"Tray edge screw "+n);
    const auto& tray=find(m,"Front service shield");
    const auto& plate=find(m,"Front lower transverse panel");
    const auto& guide=find(m,"Tray edge service collar "+n);
    const auto& spacer=find(m,"Tray edge service spacer collar "+n);
    const auto& keeper=find(m,"Tray edge keeper "+n);
    auto need=[&](bool b,const char* msg){check(b,"Tray edge "+n+" "+msg);};
    V o{1014.,y,151.774};
    double tip=high(bolt).z-o.z;
    need(std::abs(tip-17.1)<.001&&std::abs(low(bolt).z-o.z+4.1)<.001,"screw extent");
    for(auto p:{&guide,&spacer,&keeper}){
        need(p->Genus()==1&&p->Volume()>0,"receiver topology");
        for(auto q:{&bolt,&guide,&tray,&spacer,&plate,&keeper})if(p!=q)
            need(p->MinGap(*q,3.)>.12&&!crosses(*p,*q),"installed interference");
    }
    for(auto p:{&tray,&plate,&guide,&spacer,&keeper})
        need(ray(*p,o-up,up,32.).empty(),"blocked axis");
    double past=100.,overlap=100.;
    for(int j=0;j<48;++j){
        double a=(j+.31)*pi/24.;
        V d{std::cos(a),std::sin(a),0.};
        auto section=[&](const Solid& s,double r){
            auto h=ray(s,o-5.*up+r*d,up,30.);
            need(h.size()==2,"missing annular land");
            return P{h[0]-5.,h[1]-5.};
        };
        auto radial=[&](const Solid& s,double h,double r){
            auto wall=ray(s,o+h*up,d,9.);
            need(!wall.empty()&&std::abs(wall[0]-r)<.012,"bore, stem or axis");
        };
        auto head=section(bolt,5.),lip=section(guide,5.),shield=section(tray,5.);
        auto ring=section(spacer,5.),wall=section(plate,5.),flange=section(keeper,5.);
        need(std::abs(head.y)<.001,"bearing");
        for(double gap:{lip.x-head.y,shield.x-lip.y,ring.x-shield.y,wall.x-ring.y,flange.x-wall.y})
            need(gap>.12&&gap<.32,"unsupported shoulder");
        need(std::abs(shield.y-shield.x-4.6)<.002&&std::abs(wall.y-wall.x-4.5)<.002&&
             std::abs(wall.x-shield.y-4.10)<.01,"sheet thickness or gap");
        radial(tray,3.,3.85);radial(plate,11.,3.85);
        radial(guide,3.,3.18);radial(spacer,7.,3.89);
        for(double h:{6.15,9.,12.,15.39}){
            radial(keeper,h,3.08);radial(bolt,h,2.88);
        }
        // Sample just inside the screw's outer radius and just outside
        // the straight bore. Exclude both entry and tip bevels.
        auto stem=section(bolt,2.87),barrel=section(keeper,3.09);
        need(barrel.x>shield.y&&barrel.x<ring.y&&barrel.y>stem.y,"unsupported span");
        overlap=std::min(overlap,stem.y-barrel.x-.05);
        past=std::min(past,tip-wall.y);
        need(tip-flange.y>.54&&tip-flange.y<.58,"open tip");
    }
    need(past>2.95&&overlap>9.20,"insufficient coverage");
    auto gauge=[&](double radius,double offset){
        return Solid::Cylinder(18.,radius,radius,{72}).Translate(o+V{offset,0,0});
    };
    need(!crosses(keeper,gauge(2.88,0.))&&crosses(keeper,gauge(3.20,0.))&&
         crosses(keeper,gauge(2.88,.35)),"receiver controls");
    need(crosses(keeper.Translate({.4,0.,0.}),plate)&&crosses(guide.Translate({0.,.4,0.}),tray)
         &&crosses(spacer.Translate(.4*up),plate),"displaced controls");
    for(auto p:{&guide,&tray,&spacer,&plate,&keeper})
        need(!clearance::linearContact(bolt,*p,-25.*up).found,"screw withdrawal");
    for(auto p:{&guide,&tray,&spacer})
        need(!clearance::linearContact(*p,keeper,-176.*up).found,"shield withdrawal");
    for(auto p:{&plate,&spacer})
        need(!clearance::linearContact(keeper,*p,12.*up).found,"keeper release");
    need(clearance::linearContact(keeper,plate,-up).found,"keeper lacks stop");
    std::cout<<"Edge "<<n<<" past panel >= "<<past<<", past keeper "<<tip-(high(keeper).z-o.z)
             <<", conservative smooth overlap >= "<<overlap<<" mm. Controls passed.\n";
}
} // namespace

int main()try{
    using namespace p2;
    Model m;
    foredeck::addFrontShields(m);
    checkLabels(m);
    int n=6;
    for(double y:{349.,-349.,191.,-191.})inspect(m,++n,y);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
