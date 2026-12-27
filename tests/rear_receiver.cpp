// Local geometry regression on an estimated display joint. No vehicle
// specification, retention mechanism, or tool access is established here.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/seat.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using std::string;

void expect(bool ok,const string& message){
    if(!ok)throw std::runtime_error(message);
}

const Solid& part(const Model& model,const string& id,const string& track={}){
    for(const auto& p:model.parts)if(fileId(p.group+" "+p.name)==id){
        expect(p.op==Print::Skip&&links::track(p)==track,"Assignment "+id);
        expect(p.solid.Status()==Solid::Error::NoError&&p.solid.Volume()>0.&&
               p.solid.Decompose().size()==1,"Invalid part "+id);
        return p.solid;
    }
    throw std::runtime_error("Missing "+id);
}

double volume(const Solid& s){
    expect(s.Status()==Solid::Error::NoError,"Boolean error");
    return s.IsEmpty()?0.:s.Volume();
}

void side(const Model& m,int hand){
    string end=hand>0?"-r":"-l",track="backrest"+end;
    const auto& pin=part(m,"rear-seats-backrest-outboard-pin"+end);
    const auto& socket=part(m,"rear-seats-backrest-side-foot"+end);
    const auto& wing=part(m,"rear-seats-side-squab"+end);
    const auto& bush=part(m,track+"-outboard-pivot-sleeve"+end,track);
    const auto& ear=part(m,track+"-backrest-carrier"+end,track);
    V out{0.,double(hand),0.};
    auto rotor=[&](double angle){
        return pin.Translate(-seat::axis).Rotate(0.,angle).Translate(seat::axis);
    };
    // Leave the central bore and continuous outer wall. The quarter
    // pocket is confined between the land and the outer entry face.
    auto core=[&](double r,double a,double b){
        return cylinderY(r,hand>0?a:-b,hand>0?b:-a,seat::axis.x,seat::axis.z,64);
    };
    auto wall=core(10.4,511.1,519.9)-core(8.65,510.,521.);
    auto lip=core(8.8,511.1,513.)-core(6.6,510.,514.);
    expect(volume(socket^core(6.35,510.,521.))<1.e-6&&volume(wall-socket)<1.e-6&&
           volume(lip-socket)<1.e-6,"Receiver bore or wall"+end);
    auto open=rotor(-90.);
    for(auto peer:{&socket,&bush,&ear}){
        expect(volume(open^*peer)<1.e-6&&!clearance::linearContact(open,*peer,out*40.).found,
               "Key must enter with the squab aside"+end);
    }
    // Half of the sample spacing gives a rigid chord bound of 0.088 mm
    // at the head. The initial overlap check also excludes containment.
    expect(volume(pin^socket)<1.e-6,"Seated clash"+end);
    for(int i=0;i<=90;++i)
        expect(clearance::surfaceSeparation(rotor(-i),socket)>.35,"Turn"+end);
    auto stop=clearance::linearContact(pin,socket,out*1.5);
    auto reverse=clearance::linearContact(pin,socket,-out);
    expect(stop.found&&std::abs(stop.fraction*1.5-.65)<.001&&
           volume(pin.Translate(out*1.5)^socket)>1.,"Axial key stop"+end);
    expect(reverse.found&&std::abs(reverse.fraction-.65)<.001&&
           volume(pin.Translate(-out)^socket)>50.,"Head stop"+end);
    expect(volume(rotor(15.)^socket)>.1&&volume(rotor(-105.)^socket)>.1,"Angular stops"+end);
    expect(volume(open.Translate(out*3.)^socket)<1.e-6&&
           volume(rotor(-60.).Translate(out*3.)^socket)>1.,"Gate indexing"+end);
    auto blocked=clearance::linearContact(open,wing,40.*out);
    expect(blocked.found&&std::abs(40.*blocked.fraction-1.5)<.01,"Squab order"+end);
    for(int a=0;a<=108;++a){
        auto moving=bush.Transform(links::transform(track,a).matrix());
        double gap=pin.MinGap(moving,1.);
        expect(gap>.48&&gap<.51&&volume(pin^moving)<1.e-6,"Pivot gap"+end);
    }
    std::cout<<track<<" local key path, wall, stops and fold passed\n";
}
}
int main()try{
    p2::Model model;
    p2::seat::benchTrim(model);
    p2::seat::backrests(model);
    side(model,-1);
    side(model,1);
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
