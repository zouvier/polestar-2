#pragma once
#include "p2/surface.hpp"

// Estimated common half-band for the two 50 W placements. Work in pump
// millimetres with the shaft on X, the removable side at -Y and the
// tongue at +Z. The carrier on the other side is specific to each circuit.
namespace p2::pumpBrace {
inline constexpr double barrel=34.5,throat=35.,width=21.,boltZ=-46.;
inline constexpr double headSeat=-9.6,tip=headSeat+25.;

// A flat on each end leaves room for the return and the closure lug.
// Revolved shoulders stiffen the two edges of the relieved web.
inline Solid band(){
    auto ring=revolved({{throat,-9.8},{35.7,-width/2},{39.4,-width/2},
        {40.,-9.9},{40.,-8.2},{39.4,-7.6},{38.1,-7.6},{38.1,7.6},
        {39.4,7.6},{40.,8.2},{40.,9.9},{39.4,width/2},{35.7,width/2},{throat,9.8}},80);
    auto outside=ring.Rotate(0.,0.,-90.)^box({0.,-25.2,0.},{24.,49.6,84.});
    auto lug=sectionPrism(rect(-10.5,-54.,10.5,-36.,4.),-9.35,-.4);
    auto tongue=roundedPlate(rect(-7.,-4.,7.,9.5,1.5),35.6,38.6,.5);
    auto strap=unite({outside,lug,tongue})-cylinderY(3.4,-12.,1.,0.,boltZ,40);
    for(double angle:{-28.,0.,28.}){
        auto window=cylinderY(4.3,-43.,-30.,0.,0.,32).Rotate(angle);
        strap=strap-window;
    }
    return checked(strap,"Pump brace");
}

// Smooth nominal M6x25 envelope. No thread or torque data.
inline Solid screw(){
    auto stem=revolved({{0.,-1.5},{6.05,-1.5},{6.6,-1.1},{6.6,-.45},
        {6.15,0.},{2.95,0.},{2.95,24.25},{2.33,25.},{0.,25.}},48);
    auto hex=revolved({{0.,-6.1},{5.,-6.1},{5.77,-5.33},{5.77,-1.3},{0.,-1.3}},6);
    return checked(stem+hex,"Pump flange screw");
}
inline Solid closure(){
    return screw().Translate({0.,headSeat,boltZ});
}
} // namespace p2::pumpBrace
