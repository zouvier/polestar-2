// Focused regression on a detachable display assembly. Source frame in mm.
#pragma once
#include "../src/pack_pumps.hpp"
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include <cmath>
#include <stdexcept>

namespace packPumpCheck {
using namespace p2;
using std::string;
constexpr V up{0.,0.,1.};
inline void expect(bool yes,const string& why){
    if(!yes)throw std::runtime_error(why);
}
inline double volume(const Solid& s){
    expect(s.Status()==Solid::Error::NoError,"Boolean operation failed");
    return s.IsEmpty()?0.:std::abs(s.Volume());
}
inline Solid post(V p,double r,double z0,double z1){
    return Solid::Cylinder(z1-z0,r,r,{48}).Translate(p+z0*up);
}
inline Solid annulus(V p,double a,double b,double z0,double z1){
    return post(p,b,z0,z1)-post(p,a,z0-1.,z1+1.);
}
inline void retained(const Solid& a,const Solid& b,V travel){
    auto event=clearance::linearContact(a,b,travel);
    expect(event.found&&event.fraction>0.&&event.fraction<1.&&
           volume(a.Translate(travel)^b)>.01,"No retaining surface");
}
inline void passage(const Solid& pump,V mouth,V bend,V centre,double bore){
    auto tube=[&](double r,V a,V b){return capsule(a,b,r,24);};
    auto out=normalize(mouth-bend);
    V probe=mouth-19.*out;
    expect(volume(tube(bore-.4,mouth+out,probe)^pump)<1.e-7,"Blocked mouth");
    expect(volume(tube(3.,probe,bend)^pump)<1.e-7&&
           volume(tube(3.,bend,centre)^pump)<1.e-7,"Disconnected volute");
    expect(volume(tube(bore+.6,mouth-5.*out,mouth-11.*out)^pump)>.5,"Oversized mouth");
}
using Parts=std::map<string,Solid>;
inline void test(const Parts& part){
    const auto& frame=part.at("carrier");
    int index=0;
    for(V p:{V{886.,54.,0.},V{886.,-54.,0.},V{1007.,-132.,0.}}){
        const auto& screw=part.at("carrier screw "+std::to_string(++index));
        expect(std::abs(low(screw).z-564.2)<.001&&std::abs(high(screw).z-611.7)<.001,
               "Changed M8 x 40 envelope");
        expect(volume(annulus(p,4.55,7.7,597.,603.95)-frame)<1.e-7&&
               volume(annulus(p,4.6,7.,604.25,605.8)-screw)<1.e-7,"Carrier land");
        expect(volume(post(p,4.25,594.,605.)^frame)<1.e-7&&
               volume(post(p,3.85,565.2,604.1)-screw)<1.e-7,"Broken M8 passage");
        retained(screw,frame,-.4*up);
        retained(screw,frame,{.75,0.,0.});
    }
    for(bool front:{false,true}){
        string suffix=front?"110 W":"50 W";
        const auto& body=part.at(suffix);
        const auto& band=part.at("brace "+suffix);
        const auto& pin=part.at("brace screw "+suffix);
        V c{front?930.:986.,-114.,669.};
        V bolt=c+V{0.,front?-50.:-46.,0.};
        expect(body.Genus()==1&&band.Genus()==(front?1:4),"Pump passage or strap holes");
        expect(volume(annulus(bolt,3.65,5.8,.6,9.)-band)<1.e-7&&
               volume(annulus(bolt,3.5,5.6,-16.7,-1.)-frame)<1.e-7,"Closure wall");
        expect(volume(post(bolt,3.12,-16.7,10.)^(frame+band))<1.e-7&&
               volume(post(bolt,2.82,-14.55,9.5)-pin)<1.e-7&&
               volume(post(bolt,3.,-18.8,-17.)-frame)<1.e-7,"M6 pilot or floor");
        expect(std::abs(low(pin).z-653.6)<.001&&std::abs(high(pin).z-684.7)<.001,
               "Changed M6 x 25 envelope");
        retained(pin,band,-.6*up);
        retained(pin,frame,{.55,0.,0.});
        retained(band,frame,-.8*up);
        for(double side:{-1.,1.}){
            retained(body,frame,{side,0.,0.});
            retained(body,band,{side,0.,0.});
            auto twisted=body.Translate(-c).Rotate(side*9.).Translate(c);
            expect(volume(twisted^frame)>.1,"Missing clocking key");
        }
        retained(body,frame,-1.*up);
        retained(body,band,up);
        V eye=front?V{863.,-114.,669.}:V{1053.,-114.,669.};
        V bend=front?V{902.,-114.,692.}:V{1014.,-95.,669.};
        V port=front?V{902.,-49.,692.}:V{1014.,-95.,734.};
        V volute{bend.x,c.y,c.z};
        double bore=front?9.4:7.9;
        passage(body,eye,volute,volute+(front?1.:-1.)*V{2.,0.,0.},bore);
        passage(body,port,bend,volute,bore);
        V socket{front?949.:967.,-114.,723.};
        expect(volume(box(socket-4.*up,{9.,13.,12.})^body)<1.e-7,"Blind socket obstructed");
        expect(volume(box(socket-10.*up,{9.,13.,10.})^body)>100.,"Missing socket floor");
    }
}
} // namespace packPumpCheck
