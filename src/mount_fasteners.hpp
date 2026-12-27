#pragma once
#include "p2/surface.hpp"

namespace p2::mounts {
// All three studies use smooth, turned stock and a polygonal blind recess.
// The section stores (radius, axial distance). A socket is drawn looking
// down local Z. No thread, retention, drive specification or tool fit.
struct Turning {
    Poly section,drive;
    double start,depth;
};
inline Poly lobes(double radius,double amplitude){
    Poly drive;
    for(int i=0;i<72;++i){
        double a=2.*pi*i/72.;
        drive.push_back(polar(radius+amplitude*std::cos(6.*a),a));
    }
    return drive;
}
} // namespace p2::mounts

namespace p2::cooling {
// Keep the fan, receiver pockets and both screw exports on the same axes.
// The fan listing covers the complete unit only. The four joints below
// are a packaging estimate in vehicle mm.
constexpr double height=423.,tabY=360.,tabFront=292.,tabBack=302.;
struct Tab {
    double rise;
    const char* level;
    V seat()const{return {tabBack,tabY,height+rise};}
    std::string name()const{return std::string("Fan tab screw ")+level;}
};
constexpr Tab tabs[]={{-118.,"lower"},{121.,"upper"}};
constexpr double driveRadius=2.65,driveStart=2.7,driveEnd=7.;
constexpr int driveSides=6;
inline Poly tabSection(){
    return {{0.,-22.},{2.4,-22.},{3.,-21.4},{3.,-.4},{3.4,0.},
            {6.3,0.},{6.55,.25},{6.55,1.35},{6.1,1.8},{5.25,1.8},
            {4.95,2.1},{4.95,5.3},{4.35,5.9},{0.,5.9}};
}
} // namespace p2::cooling

namespace p2::pulls {
constexpr P ears[]={{-104.,27.},{-104.,-27.}};
constexpr double earDepth=-24.32;
inline std::string earName(bool front,P p){
    return std::string(front?"Front door ":"Rear door ")+(p.y>0.?"upper":"lower")+" carrier pilot";
}
// A flanged pilot study. The lock drawings separate the bracket screw
// (986062, rear item 5 lists PF5 x 16) from grip hardware. Use the nominal
// length and diameter only. Two seats, insertion sense, register, drive
// and smooth receiver are inferred from this model. No thread or clamp.
inline mounts::Turning pilotProfile(){
    return {{{0.,-3.},{3.7,-3.},{4.14,-2.82},{4.45,-2.4},{4.6,-1.25},
        {5.25,-1.1},{5.5,-.85},{5.5,-.14},{5.36,0.},{2.96,0.},
        {2.96,7.96},{2.78,8.14},{2.5,8.14},{2.5,15.45},{2.08,16.},{0.,16.}},
        mounts::lobes(2.04,.26),-3.5,2.5};
}
Bands retainerSections(bool pivotEnd);
inline std::string retainerName(bool front,bool top,bool pivotEnd){
    return std::string(front?"Front door ":"Rear door ")+(top?"upper ":"lower ")+
           (pivotEnd?"pivot":"release")+" retainer";
}
} // namespace p2::pulls
