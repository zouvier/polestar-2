// Native display regression, local millimetres. The smooth fastener models
// check clearance and supported length only. No physical thread or fit claim.
#include "../src/display.hpp"
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
void require(bool ok,const std::string& message){
    if(!ok)throw std::runtime_error(message);
}
const Part& piece(const Model& model,const std::string& name,Mat mat){
    for(const auto& p:model.parts)if(p.name=="Centre display "+name){
        require(p.group=="Cockpit"&&p.mat==mat&&p.op==Print::Skip&&links::track(p).empty(),
                name+" attributes");
        return p;
    }
    throw std::runtime_error("Missing "+name);
}
Solid local(const Part& p){
    return p.solid.Translate(-display::origin).Rotate(0.,-display::pitch,0.).Rotate(0.,0.,90.);
}
bool overlap(const Solid& a,const Solid& b){
    auto common=a^b;
    require(common.Status()==Solid::Error::NoError,"Intersection failed");
    return !common.IsEmpty()&&common.Volume()>1.e-8;
}
void station(const Solid& tray,const Solid& lid,const Solid& screw,P c,int id){
    auto check=[&](bool ok,const char* detail){
        require(ok,"Casting screw "+std::to_string(id)+" "+detail);
    };
    auto near=[](double a,double b){return std::abs(a-b)<.001;};
    auto point=[&](double d){return V{c.x,-d,c.y};};
    auto face=[&](const Solid& s,V shift,double a,double b){
        auto h=s.RayCast(point(7.)+shift,point(21.)+shift);
        check(h.size()==2&&near(-h[0].position.y,a)&&near(-h[1].position.y,b),"axial land");
    };
    // The end web closes the bore. The lid alone has a through-hole.
    face(tray,{.11,0.,.09},8.77,9.99);
    check(lid.RayCast(point(14.),point(18.)).empty(),"blocked lid");
    check(near(-high(screw).y,10.25)&&near(-low(screw).y,18.90),"fastener reach");
    for(int i=0;i<48;++i){
        double a=(i+.37)*pi/24.;
        V r{std::cos(a),0.,std::sin(a)};
        face(tray,2.35*r,8.77,15.12);
        face(lid,2.35*r,15.44,16.96);
        auto head=screw.RayCast(point(15.)+2.35*r,point(20.)+2.35*r);
        check(!head.empty()&&near(-head.front().position.y,17.18),"head stand-off");
        auto radial=[&](const Solid& s,double d){
            return s.RayCast(point(d),point(d)+3.75*r);
        };
        for(double d:{10.25,12.,13.06}){
            auto hits=radial(tray,d);
            check(hits.size()==2,"lost annulus");
            double inner=3.75*hits[0].distance,outer=3.75*hits[1].distance;
            check(inner>1.428&&inner<1.431&&outer>3.164&&outer<3.171&&
                  outer-inner>1.734,"post wall");
        }
        for(double d:{10.66,12.,14.99,16.21}){
            auto shaft=radial(screw,d),bore=radial(d<15.12?tray:lid,d);
            check(shaft.size()==1&&!bore.empty(),"missing shank or bore");
            double gap=3.75*(bore.front().distance-shaft.front().distance);
            check(std::abs(gap-(d<15.12?.21:.63))<.003,"radial clearance");
        }
    }
    check(!overlap(tray,screw)&&!overlap(lid,screw),"installed intersection");
    check(near(screw.MinGap(tray,1.),.21)&&near(screw.MinGap(lid,1.),.22),"seat clearance");
    // A transverse shift catches the pilot while the larger lid hole is clear.
    auto shifted=screw.Translate({.25,0.,0.});
    check(overlap(tray,shifted)&&!overlap(lid,shifted),"offset control");
    auto deeper=[&](double d){return screw.Translate({0.,d,0.});};
    check(!overlap(tray,deeper(.24))&&overlap(lid,deeper(.24))&&
          overlap(tray,deeper(.29)),"separate head and tip stops");
    // Passage across this joint only. The installed carrier is a separate stop.
    V travel{0.,-8.,0.};
    for(auto wall:{&tray,&lid}){
        check(!clearance::linearContact(screw,*wall,travel).found,"withdrawal");
        check(!clearance::linearContact(screw.Translate(travel),*wall,-travel).found,"insertion");
    }
}
void test(){
    Model m;
    display::install(m);
    checkLabels(m);
    auto tray=local(piece(m,"receiver tray",Seal));
    auto lid=local(piece(m,"radio casting",Chrome));
    auto backing=local(piece(m,"backing",Graphite));
    require(std::abs(tray.MinGap(lid,1.)-.32)<.001&&std::abs(tray.MinGap(backing,1.)-.34)<.001,
            "Receiver face spacing");
    int i=0;
    for(P c:Poly{{-51.7,43.8},{10.9,43.8},{52.92,11.8},{-51.7,-66.4},{51.7,-66.4}}){
        auto screw=local(piece(m,"casting screw "+std::to_string(++i),Alloy));
        station(tray,lid,screw,c,i);
    }
    require(tray.Genus()==5,"Expected four carrier holes, one cable opening and five blind seats");
    std::cout<<"Five display posts, closed ends, 48 directions, opposed travel and interference controls passed\n";
}
}
int main()try{test();return 0;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
