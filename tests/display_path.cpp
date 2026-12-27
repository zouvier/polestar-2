// Display inspection translations only. No physical removal sequence implied.
#include "../src/display.hpp"
#include "../src/cockpit_frame.hpp"
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
void require(bool ok,const std::string& why){
    if(!ok)throw std::runtime_error(why);
}
const Part& find(const Model& m,const std::string& name){
    for(auto& p:m.parts)if(p.name=="Centre display "+name)return p;
    throw std::runtime_error("Missing "+name);
}
void check(){
    Model m;
    display::install(m);
    for(auto& p:m.parts)p.solid=instrument::fitted(p.solid);
    const auto& receiver=find(m,"receiver tray");
    const auto tray=classify(receiver);
    // The display origin is inset from the dashboard anchor along its normal.
    const auto normal=normalize(instrument::anchor-instrument::point(display::origin));
    int pairs=0;
    for(int i=1;i<=5;++i){
        const auto& screw=find(m,"casting screw "+std::to_string(i));
        const auto a=classify(screw);
        require(a.role=="hardware"&&a.title==tray.title,"Display hardware assignment");
        require(length(a.stack-tray.stack-62.*normal)<1.e-8,"Off-axis "+screw.name);
        for(auto& peer:m.parts){
            if(&peer==&screw)continue;
            const auto other=classify(peer);
            require(length(a.apart-other.apart)<1.e-10,"Display spacing split");
            const auto step=a.stack-other.stack;
            require(!clearance::linearContact(screw.solid,peer.solid,step).found,"Outward hit "+peer.name);
            require(!clearance::linearContact(screw.solid.Translate(step),peer.solid,-step).found,"Return hit "+peer.name);
            ++pairs;
        }
        for(double sign:{-1.,1.}){
            V tilt=62.*normal+sign*4.*cross(normal,V{0.,1.,0.});
            require(clearance::linearContact(screw.solid,receiver.solid,tilt).found,"Tilt control missed");
        }
    }
    require(pairs==240,"Display coverage");
}
}
int main()try{
    check();
    std::cout<<"Five display screws, 240 directed pairs clear both ways, ten tilt controls caught.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
