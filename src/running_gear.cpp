#include "p2/wheel.hpp"
#include "p2/inflation.hpp"
#include "p2/rolling.hpp"
#include <algorithm>

namespace p2 {
namespace {
void axle(Model& m,const Axle& a,const Setup& setup) {
    const Wheel& w=a.wheel;
    std::string where=a.isFront?"Front":"Rear";
    auto place=[&](Solid s){return s.Translate({a.x(),a.center(),Car::centerZ});};
    auto add=[&](const std::string& name,Mat mat,const Solid& s,const std::string& basis="Wheel styling approximation"){
        m.both(where+" wheels",where+" "+name,mat,place(s),Print::Wheel,basis);
    };
    auto casing=inflation::casing(w,setup.isStock());
    for(int side:{1,-1}){
        auto shape=side>0?casing:casing.Rotate(0.,0.,180.);
        m.add(where+" wheels",where+(side>0?" tyre R":" tyre L"),Tyre,
            shape.Translate({a.x(),side*a.center(),Car::centerZ}),Print::Wheel,
            setup.isStock()?"POL summer reference, 9/32 inch new tread. Unmeasured casing, tread and embossing":
                            "Nominal section, generic tread and sidewall study");
    }
    // Pick out the letter faces on the installed casing, including the
    // slight tread deflection at the contact patch. The inner side is blank.
    for(auto& part:m.parts)if(part.name.starts_with(where+" tyre ")){
        part.tone=[a,w,half=.5*w.casingWidth(setup.isStock())](V p,V n)->uint8_t{
            double out=std::abs(p.y)-a.center();
            if(out<half-2.8||std::abs(n.y)<.68)return 255;
            double r=std::hypot(p.x-a.x(),p.z-Car::centerZ);
            double t=(r-w.rimRadius())/(w.radius()-w.rimRadius());
            double y=half-.42-1.26*sqr((t-.436)/.195);
            return t>=.284&&t<=.616&&out>y+.20?(t>.386?102:188):255;
        };
    }
    if(setup.isStock())
        add("acoustic strip",Fabric,inflation::foam(w),"Foam band on POL summer casing. Shape and mounting gap inferred");
    Forging profile(w,setup.design);
    const bool stock=setup.isStock();
    const std::string name=stock?"Performance rim":"study rim";
    inflation::Port port(w,setup.design);
    auto tool=port.locate(profile::mesh(inflation::counterbore()));
    auto forging=wheelMesh(profile);
    auto rim=checked(forging-tool,"Perforated "+name);
    if(rim.Genus()!=forging.Genus()+1)throw std::runtime_error("Air passage does not cross the well");
    add(name,Alloy,rim,"Nominal bead-seat dimensions and ET. Reconstructed rim, valve port and web");
    // The bright lands are raised faces of the same physical rim. Give
    // their connected mesh per-vertex contrast without stacking shells.
    for(auto& part:m.parts)if(part.name.starts_with(where+" "+name)){
        part.tone=[a,profile](V p,V n)->uint8_t{
            double r=std::hypot(p.x-a.x(),p.z-Car::centerZ);
            double h=std::abs(p.y)-a.center();
            if(r>=a.wheel.rimRadius()+5.9&&h>=a.wheel.half()+11.98&&std::abs(n.y)>.68)return 231;
            if(r>profile.root()&&r<profile.edge()&&std::abs(n.y)>.67){
                auto dy=h-profile.rise(r);
                if(std::abs(dy-1.9)<.08)return 255;
                if(std::abs(dy-2.2)<.08)return 21;
            }
            return 4;
        };
    }
    auto mount=[&](const rolling::Recipe& r){return rolling::mesh(r).Translate({0,w.et,0});};
    add("centre cap",Alloy,mount(rolling::cap(profile.scale)),"Broad removable cover. Assumed depth, ribs and star");
    for(auto& part:m.parts)if(part.name.starts_with(where+" centre cap"))
        part.tone=[a](V p,V)->uint8_t{return std::abs(p.y)>a.face()+35.5?245:4;};
    for(int k=0;k<5;k++){
        auto index=std::to_string(k+1);
        add("lug bolt "+index,Graphite,mount(rolling::bolt(k)),
            "Smooth nominal M14 shank. Assumed 19 mm hex. No retention, thread or installed fit claim");
        add("lug collar "+index,Alloy,mount(rolling::collar(k)),
            "Loose 60 degree catalogue cone. Model relief 0.10 mm radial and 0.16 mm under head. Seat depth and contact unverified");
    }
    for(auto& p:inflation::parts())
        add(p.name,p.material,port.locate(profile::mesh(p.recipe)),p.material==Gold?
             "Knurled cap inferred from Performance photos. Threads omitted":
             "Short rubber snap-in valve study. Seat and internal geometry unconfirmed");
    auto rot=rolling::mesh(rolling::disc(a)).Translate(rolling::origin(a));
    m.both("Brakes",where+" replacement disc",Brake,rot,Print::Skip,
           a.isFront?"Brembo 09.D841.33/43 reference. Approximate bridges, drilling and pillar positions":
           "ATE ED20247, A.B.S. 18590, Brembo 09.C939.11/.21 composite. Bore and fin details unverified");
    addCaliper(m,a);
}
} // namespace
Model buildWheels(const Setup& setup) {
    Model m; axle(m,setup.front,setup); axle(m,setup.rear,setup);return m;
}
} // namespace p2
