#pragma once
#include "p2/rolling.hpp"
#include "p2/surface.hpp"
#include "mount_fasteners.hpp"
#include "moulded.hpp"

namespace p2::pickup {
// Sensor drawings indicate a top entry at the front and a leading entry
// at the rear. The boss, clocking and air space are model estimates.
// No encoder, electrical mate or mount dimensions have been established.
struct Seat {
    Axle axle;
    // Inboard face of the bearing envelope in rolling::bearing(). The
    // flattened probe lies just inside the flared opening, beside the
    // annulus. No material is taken out of the cylindrical bearing seat.
    double station()const{return axle.face()-69.-4.5;}
    double reach()const{return axle.isFront?35.:32.;}
    double height()const{return 34.5+reach();}
    double angle()const{
        auto high=normalize(rolling::registerPoint(0))+normalize(rolling::registerPoint(1));
        return axle.isFront?std::atan2(high.x,high.y)/deg:-78.;
    }
    V offset()const{return {0.,station(),height()};}
    V origin()const{return {axle.x(),0.,Car::centerZ};}
    std::string prefix()const{return axle.isFront?"Front wheel speed ":"Rear wheel speed ";}
    Solid local(const Solid& part)const{
        return part.Translate(offset()).Rotate(0.,angle());
    }
};

constexpr double pitch=12.,faceGap=.24,eyeTop=4.2;
inline V eye(){return {0.,-pitch,0.};}
inline Solid turn(const Poly& rz,int n=48){return revolved(rz,n).Rotate(90.);}

// The two buttresses grow together from the ring. Flare the inboard
// heel beneath the eye, leaving a reduced waist between the two bosses.
inline Solid lug(Seat s){
    double foot=49.-s.height();
    auto barrel=turn({{0.,foot},{8.75,foot},{8.5,foot+5.8},{7.65,foot+8.4},
                      {7.12,-5.6},{7.12,-2.},{0.,-2.}});
    auto heel=turn({{0.,foot},{8.45,foot},{8.15,foot+5.2},{6.68,-6.4},
                    {6.56,-2.},{0.,-2.}}).Translate(eye());
    auto rib=roundedPlate(rect(-4.5,-13.9,4.5,1.5,3.4,6),foot+.3,-1.2,.85);
    auto land=roundedPlate(rect(-7.36,-19.18,7.36,7.36,7.1,8),-4.85,0.,.64);
    return s.local(unite({barrel,heel,rib,land}));
}

inline Solid receiver(Seat s){
    // The short collar register opens into a narrower profiled guide.
    // Continue only to free space above the joint shank. Keep the eye
    // pilot blind, with a plain clearance envelope in lieu of threads.
    auto guide=prism(rect(-4.42,-3.36,4.42,3.36,1.90,7),-s.reach(),s.reach()+1.);
    auto mouth=turn({{0.,-3.4},{4.86,-3.4},{5.22,-2.97},{5.22,-.48},
                     {5.55,0.},{5.55,1.},{0.,1.}});
    auto pilot=turn({{0.,-10.8},{2.18,-10.1},{2.68,-9.65},{2.68,-.72},
                     {3.17,0.},{3.17,1.},{0.,1.}}).Translate(eye());
    return s.local(guide+mouth+pilot);
}

template<class Tools> auto sensorBody(Seat s){
    auto mould=[](double x,double y,double r,double lo,double hi,double blend){
        return Tools::plate(-x,-y,x,y,r,7,lo,hi,blend);
    };
    auto turn=[](const Poly& p){return Tools::turned(p,48);};
    // Radiused, flattened tip. Leave the end solid below the long
    // flute on each side and stop the flutes under the locating collar.
    double tip=-s.reach();
    auto probe=mould(4.,2.94,1.48,tip,3.8,.52);
    for(double hand:{-1.,1.}){
        auto flute=mould(2.45,.98,.84,tip+9.,-2.6,.42);
        probe=probe-flute.Translate({0.,hand*3.17,0.});
    }
    auto collar=turn({{0.,-2.4},{4.38,-2.4},{4.85,-1.92},{4.85,1.7},{0.,1.7}});
    auto tab=Tools::plate(-6.32,-18.32,6.32,6.32,6.27,9,faceGap,3.32,.38,4);
    auto eyelet=turn({{0.,2.7},{5.28,2.7},{5.28,3.64},{4.92,eyeTop},{0.,eyeTop}});
    auto bore=turn({{0.,-1.},{3.33,-1.},{3.33,faceGap},{2.81,.8},
                    {2.81,3.68},{3.27,eyeTop},{3.27,6.},{0.,6.}});
    auto shoulder=turn({{0.,2.74},{5.25,2.74},{5.25,4.05},{4.4,4.9},
                        {4.4,10.7},{5.4,11.85},{5.4,13.},{0.,13.}});
    std::vector<typename Tools::Body> ribs;
    for(int i=0;i<10;++i)
        ribs.push_back(mould(.44,.46,.39,3.86,11.7,.21)
                       .Translate({4.34,0.,0.}).Rotate(0.,0.,i*36.));
    auto body=mould(7.65,5.94,2.75,11.35,27.35,.58);
    auto mouth=mould(6.24,4.49,1.85,15.,29.,.35);
    auto lip=mould(7.96,6.25,3.,25.72,27.48,.34);
    // An open guide on the back of the shroud, no pins or key assignment.
    // Ease just the two rail entries around the swept head. The design
    // stroke clears the eye before the transverse return. The mouth,
    // bridge and inner guide faces at the return keep their positions.
    auto relief=Tools::turned({{0.,12.},{5.26,12.},{5.26,17.8},{5.10,18.38},
                      {4.55,19.2},{3.50,19.89},{0.,19.89}},96).Translate(eye());
    std::vector<typename Tools::Body> rails;
    for(double x:{-3.4,3.4})
        rails.push_back(mould(.72,1.92,.62,13.2,24.8,.32).Translate({x,-7.36,0.})-relief);
    rails.push_back(mould(3.97,.72,.62,20.6,24.69,.3).Translate({0.,-8.56,0.}));
    auto shroud=Tools::join({body,lip,Tools::join(rails)})-mouth;
    return Tools::join({probe,collar,tab,eyelet.Translate(eye()),shoulder,Tools::join(ribs),shroud})
           -bore.Translate(eye());
}
inline Solid sensor(Seat s){return sensorBody<mounts::MeshTools>(s);}

inline V screwSeat(){return eye()+V{0.,0.,eyeTop+.2};}
inline mounts::Turning screwProfile(){
    // Nominal M5 x 12 study. Smooth shank and a shallow six-lobed recess.
    // Neither the drive form nor the third catalogue dimension is resolved.
    return {{{0.,-12.},{1.85,-12.},{2.43,-11.37},{2.43,0.},
                    {4.55,0.},{4.94,.28},{4.94,.91},{4.76,1.43},
                    {4.26,2.18},{3.28,2.79},{2.72,2.94},{0.,2.94}},
                    mounts::lobes(1.91,.28),.89,2.7};
}
inline Solid fastener(){
    auto screw=screwProfile();
    return (turn(screw.section,64)-prism(screw.drive,screw.start,screw.depth)).Translate(screwSeat());
}

inline void add(Model& m,Seat s){
    auto both=[&](const char* label,Mat material,Solid item,const char* basis){
        auto part=s.local(item).Translate(s.origin());
        // Resolve short edges in vehicle coordinates before mirroring.
        part=part.WithPrecision(3.e-7).RemoveDegenerates().WithPrecision(part.GetPrecision());
        m.both("Suspension",s.prefix()+label,material,part,Print::Skip,basis);
    };
    both("sensor",Sensor,sensor(s),s.axle.isFront?
         "Estimated front pickup with a separate plug and short lead section. Twin bands mark the cut. "
         "No encoder or onward harness modeled. Position, termination, pinout and fit unverified":
         "Estimated rear pickup with a separate plug and short lead section. Twin bands mark the cut. "
         "No encoder or onward harness modeled. Position, termination, pinout and fit unverified. FC19 variant unresolved");
    both("sensor screw",Chrome,fastener(),
         "M5 x 12 reference. Smooth model stem in a blind envelope. No thread or retention claim");
}
} // namespace p2::pickup
