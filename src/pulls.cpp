#include "p2/pulls.hpp"
#include <algorithm>
#include <cmath>

namespace p2::pulls {
using openings::Plane;
Plane seat(bool front,bool right){
    // Slightly rising fore to aft. Align U aft, V up the door and depth
    // out of the skin on both sides. Rake and tilt remain estimates.
    double slope=front?.361:.469,lead=front?.027:.018;
    double gradient=front?-.001:-.022;
    Plane f{front?V{2260.,862.7,925.}:V{3233.,849.6,950.},{-gradient-lead*slope,1.,slope}};
    f.u=normalize(V{1.,gradient,lead});
    f.v=cross(f.u,f.normal);
    if(!right)for(auto p:{&f.origin,&f.u,&f.v,&f.normal})*p=mirrorY(*p);
    return f;
}
V draw(V p,bool front){
    auto f=seat(front);
    if(std::abs(p.x-f.origin.x)>223.||std::abs(p.z-f.origin.z)>114.)return p;
    V flat=p;
    flat.y-=dot(p-f.origin,f.normal)/f.normal.y;
    double x=dot(flat-f.origin,f.u),h=dot(flat-f.origin,f.v);
    double a=std::abs(x)-113.,b=std::abs(h)-12.75;
    double d=std::hypot(std::max(0.,a),std::max(0.,b))+std::min(std::max(a,b),0.);
    // Roll into the flat seat. In the loose skin its upper lip is
    // a compact return directly under the belt line. Its lower land
    // flows smoothly into the main stamping.
    double lower=ease((3.-h)/16.);
    double side=ease((std::abs(x)-104.)/23.);
    double length=9.+6.*lower+4.*side;
    double smooth=ease((66.-d)/49.)*ease((164.-std::abs(x))/28.)*ease((38.-h)/16.);
    double relief=std::clamp(p.y-flat.y-4.9,-2.2,6.4);
    p.y-=relief*smooth;
    double land=ease((10.9+length-d)/length);
    // Preserve two flat pads. Behind the bridge the pressing rolls
    // a further 11 mm inward to accommodate fingers.
    double detail=std::hypot((x+10.1)/55.8,(h-2.)/23.);
    double well=ease((1.16-detail)/.56);
    p.y=mix(p.y,flat.y-11.*well/f.normal.y,land);
    return p;
}
namespace {
bool host(const std::string& name){
    return name=="Front door R"||name=="Rear door R"||name=="Front door L"||name=="Rear door L";
}
Poly tailHole(bool front){
    return roundCorners({{78.,-13.2},{91.,-13.},{front?114.:104.,-9.},
        {front?114.:104.,8.},{93.,12.3},{78.,12.3}},3.4,4);
}
}
void slots(const std::string& part,std::vector<openings::Slot>& list){
    bool front=part.starts_with("Front");
    auto f=seat(front,part.ends_with(" R"));
    if(host(part)){
        // Bare 32228592 and 32228594 show three windows plus a small
        // round hole. The trailing cut-out is shorter in the rear skin.
        list.push_back({f,rect(-112.,-10.9,-84.,10.9,2.7,4)});
        list.push_back({f,rect(51.,-15.7,72.,15.7,2.8,4)});
        list.push_back({f,tailHole(front)});
    }
    if(part=="Front door pull R"||part=="Front door pull L"||
       part=="Rear door pull R"||part=="Rear door pull L"){
        list.push_back({f,rect(47.2,-1.05,86.6,2.25,1.55,5),35.35,44.});
    }
}
void holes(const std::string& part,std::vector<openings::Hole>& list){
    if(!host(part))return;
    auto f=seat(part.starts_with("Front"),part.ends_with(" R"));
    list.push_back({f.at({-76.7,.05},0.),f.normal,2.8});
}
// Cross sections of the detachable grip. There is an actual through space
// below the finger bridge. The two end shoes sweep inwards to their seals.
Bands bridge(bool front){
    auto f=seat(front);
    Bands sections;
    for(double u:{-1.,-.997,-.989,-.974,-.947,-.905,-.84,-.75,-.66,-.6,-.574,
                   -.557,-.534,-.522,-.505,-.486,-.461,-.412,-.325,-.244,-.17,-.055,
                   .065,.165,.223,.269,.31,.334,.357,.377,.402,.428,.452,.5,.59,.71,.82,
                   .906,.95,.978,.99,.997,1.}){
        double gap=ease((u+.576)/.127)*ease((.417-u)/.132);
        double toe=ease((std::abs(u)-.956)/.044);
        double back=3.35+22.7*gap;
        double cap=39.2-1.75*sqr(u)-2.05*toe;
        double h=22.2-8.8*gap-5.8*toe;
        double k=13.15-.45*sqr(u)-3.25*toe;
        auto& ring=sections.emplace_back();
        // The painted grip tapers from the longer footprint to the
        // narrow outer face. Keep walls and corner rounds continuous.
        for(P q:rect(0.,-1.,1.,1.,.093,3)){
            double w=q.x;
            double depth=mix(back,cap,w);
            double x=u*(122.4-.502*(depth-3.35));
            double z=q.y*mix(h,k,w);
            ring.push_back(f.at({x,z},depth));
        }
    }
    return sections;
}
std::vector<Layer> carrier(bool front){
    // Inboard lattice, separate saddles, shower seals and operating
    // fingers. Depth increases outwards from the mounting pad.
    std::vector<Layer> layers;
    auto part=[&](std::string label,Mat mat,double lo,double hi,Poly shape,std::vector<Poly> voids={}){
        layers.push_back({std::move(label),mat,lo,hi,std::move(shape),std::move(voids)});
    };
    auto axle=rect(-111.4,-10.35,-84.7,10.35,2.45,4);
    auto eye=rect(53.3,-13.4,69.4,13.4,2.45,4);
    auto link=rect(79.6,-8.1,front?109.:99.,8.1,3.,4);
    Poly rib=roundCorners({{-134.,-13.},{-127.,-18.},{-114.,-18.},{-111.,-34.},
        {-97.,-34.},{-94.,-18.},{-62.,-18.},{-19.,-25.},{26.,-39.},{107.,-39.},
        {109.,-24.},{119.,-22.},{124.,0.},{119.,22.},{109.,24.},{107.,39.},
        {26.,39.},{-19.,25.},{-62.,18.},{-94.,18.},{-97.,34.},{-111.,34.},
        {-114.,18.},{-127.,18.},{-134.,13.}},4.1,3);
    std::vector<Poly> clearance={axle,eye,link,ellipse({-76.7,.05},{3.,3.},24),
         ellipse({-104.,27.},{3.25,3.25},24),ellipse({-104.,-27.},{3.25,3.25},24)};
    for(auto shape:std::vector<Poly>{
            {{-66.,-14.},{-41.,-16.7},{-41.,16.7},{-66.,14.}},
            {{-33.,-18.},{-9.,-23.},{-9.,23.},{-33.,18.}},
            {{-2.,-25.},{39.,-34.},{39.,34.},{-2.,25.}},
            {{46.,-34.},{102.,-34.},{102.,-20.},{46.,-20.}},
            {{46.,20.},{102.,20.},{102.,34.},{46.,34.}}})
        clearance.push_back(roundCorners(shape,2.65,3));
    part("pull carrier",Seal,-24.1,-15.9,rib,clearance);
    auto socket=rect(-117.7,-14.9,-69.2,14.9,3.5,4);
    auto cradle=rect(48.3,-18.35,117.,18.35,4.3,5);
    auto pin=ellipse({-76.7,.05},{2.95,2.95},24);
    part("pivot socket",Black,-15.55,-2.75,socket,{axle,pin});
    part("release socket",Black,-15.55,-2.75,cradle,{eye,link});
    part("pull front seal",Seal,.82,2.95,rect(-121.6,-21.1,-70.5,21.1,6.1,6),{axle,pin});
    part("pull rear seal",Seal,.82,2.95,rect(48.5,-21.1,121.6,21.1,6.1,6),{eye,link});
    part("pull pivot",Graphite,-27.,3.,rect(-108.,-8.25,-87.1,8.25,2.2,4),
         {rect(-104.,-5.25,-93.,5.25,2.2,4)});
    part("release finger",Graphite,-29.,3.,rect(56.2,-10.,66.4,10.,1.4,3),
         {rect(59.,-6.8,63.5,6.8,1.3,3)});
    part("pull locator",Black,-23.6,3.,rect(82.,-6.,front?105.:96.,6.,2.6,4));
    return layers;
}
void add(Model& car){
    for(bool front:{true,false}){
        auto seatR=seat(front);
        std::string tag=front?"Front door ":"Rear door ";
        auto add=[&](std::string name,Mat material,Solid local){
            car.both("Handles",tag+name,material,local.Transform(seatR.matrix()),Print::Skip,
                "Handle hardware study. Reconstructed from loose pulls and bare doors. No verified fit, force or tolerance");
        };
        for(auto& piece:carrier(front)){
            auto part=prism(piece.outline,piece.back,piece.face-piece.back);
            for(auto& h:piece.holes)part=part-prism(h,piece.back-.5,piece.face-piece.back+1.);
            add(piece.name,piece.finish,part);
        }
        add("pull stud",Chrome,Solid::Cylinder(26.1,2.18,2.18,{32}).Translate({-76.7,.05,-23.1}));
        auto grip=openings::pierce(sampleCapped(bridge(front)),tag+"pull R");
        car.both("Handles",tag+"pull",Paint,grip,Print::Skip,
            "Reconstructed grip and recessed touch line. Installed position, shape and sweep not measured");
        add("keyless pad",Chrome,roundedPlate(rect(47.55,-.75,86.25,1.95,1.28,6),35.64,36.94,.33));
    }
}
} // namespace p2::pulls
