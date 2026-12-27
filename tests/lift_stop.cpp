// Standalone geometry regression for the estimated inboard front thrust faces.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/seat_tracks.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
void expect(bool ok,const std::string& message){
    if(!ok)throw std::runtime_error(message);
}
double common(const Solid& a,const Solid& b){
    auto cut=a^b;
    expect(cut.Status()==Solid::Error::NoError,"Common volume");
    return cut.IsEmpty()?0.:cut.Volume();
}
void station(const std::map<std::string,Solid>& parts,int hand){
    auto get=[&](std::string key)->const Solid&{
        return parts.at("front-seats-"+key+(hand<0?"-l":"-r"));
    };
    const auto& pin=get("inner-front-lift-pin");
    const auto& ear=get("inner-front-lift-ear");
    const auto& rail=get("inner-lift-rail");
    const auto& tube=get("front-lift-tube");
    const auto& other=get("outer-lift-rail");
    const V o{1898.,hand*tracks::inboard,393.},d{0.,double(hand),0.};
    expect(pin.Status()==Solid::Error::NoError&&pin.Volume()>0.&&pin.Decompose().size()==1&&
           !pin.NumDegenerateTris()&&pin.Genus()==0,"Pivot shell");
    auto stop=[&](const Solid& a,const Solid& b,V dir,double limit){
        auto h=clearance::linearContact(a,b,dir*2.);
        expect(h.found&&std::abs(2.*h.fraction-limit)<.0002,"Missing axial stop");
        expect(common(a.Translate((limit-.01)*dir),b)<1.e-7&&
               common(a.Translate((limit+.01)*dir),b)>.1,"Thrust overrun");
    };
    stop(pin,rail,-d,.15);
    stop(pin,tube,d,.15);
    stop(tube,other,d,1.);
    auto gauge=cylinderY(7.45,o.y-36.,o.y+36.,o.x,o.z,64);
    for(auto part:{&rail,&tube,&ear}){
        expect(common(*part,gauge)==0.&&common(*part,pin)==0.,"Bore intrusion");
        expect(pin.MinGap(*part,2.)>.09,"Running clearance");
    }
    for(double r:{7.85,8.35,8.68})for(int i=0;i<64;++i){
        auto a=(i+.21)*pi/32.;
        V q=o+r*V{std::cos(a),0.,std::sin(a)};
        auto hit=[&](const Solid& part,double off,double end,double first,double last){
            auto line=part.RayCast(q+off*d,q+end*d);
            expect(line.size()==2&&std::abs(dot(line[0].position-q,d)-first)<.0002&&
                   std::abs(dot(line[1].position-q,d)-last)<.0002,"Incomplete bearing ring");
        };
        hit(rail,10.,20.,12.,16.);
        hit(pin,10.,20.,16.15,16.85);
        hit(tube,10.,400.,17.,393.);
    }
    auto clear=[&](const Solid& moved,const Solid& target,V release){
        expect(!clearance::linearContact(moved,target,release).found&&
               !clearance::linearContact(moved.Translate(release),target,-release).found,
               "Axial assembly route");
    };
    clear(pin,tube,-d*36.);
    clear(rail,pin,-d*26.);
    clear(ear,pin,-d*12.);
    for(int i=0;i<24;++i){
        auto s=pin.Translate(-o).Rotate(0.,15.*i,0.).Translate(o+V{0.,0.,-.26});
        for(auto body:{&rail,&ear,&tube})expect(s.MinGap(*body,1.)>.01,"Eccentric rotation");
        expect(common(s.Translate({0.,0.,-.06}),rail)>.001,"Radial overrun");
    }
}
}
int main()try{
    p2::Model m;
    p2::tracks::install(m);
    p2::Catalogue ids;
    std::map<std::string,p2::Solid> parts;
    for(auto& p:m.parts)parts.emplace(ids.next(p),p.solid);
    station(parts,-1);
    station(parts,1);
    std::cout<<"Inboard front pivots passed on both hands with registered rails.\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
