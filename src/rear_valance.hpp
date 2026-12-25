#pragma once
#include <cmath>
#include "p2/model.hpp"

// The lower bumper, openings in the separate dark moulding and the two
// lamp cassettes share a level at their outside corners. This is a photo
// constraint, not an OEM section or a tow receiver coordinate.
namespace p2::valance {
inline constexpr double cornerRise=48.;
inline constexpr double beltRise=60.;
inline constexpr double plateRise=13.;
// Return around the lamp corner, easing into the unmoved centre recess
// and wheel-arch keeper. Preserve the lower undertray attachment plane.
inline double draw(double y){
    double a=std::abs(y);
    return 18.5*ease((a-393.)/177.)*ease((856.-a)/105.);
}

// Aft ramp on the lower return. Rake is a reconstruction. The published
// departure angle constrains the clearance under the toe, not the slope
// of the moulding itself. Keep the two shield pads at their original level.
inline constexpr double rake=.287, toeX=4561., toeZ=353.22;
inline double land(double x){return toeZ+rake*(x-toeX);}
inline double ramp(double x){return (land(x)-295.)*ease((x-4355.)/26.);}
// The swept sides terminate above the dark undertray. Raise the ends
// of both returns together, including the two fastener stacks.
inline constexpr double tip=32.;
inline double wing(double x,double y){
    return ease((std::abs(y)-420.)/219.)*
        (tip-8.*ease((x-4181.)/172.))*ease((4478.-x)/112.);
}
inline V along(){return normalize(V{1.,0.,rake});}
inline V up(){return normalize(V{-rake,0.,1.});}
inline V seat(){return {4457.,0.,land(4457.)};}
inline V locate(P q){return seat()+along()*(q.x-4457.)+V{0.,q.y,0.};}
inline Solid locate(const Solid& s){
    return s.Translate({-4457.,0.,-295.}).Transform({along(),{0.,1.,0.},up(),seat()});
}
inline const Poly clips{{4503.,-360.},{4503.,-205.},{4447.,-205.},
                        {4402.,89.},{4447.,330.},{4503.,330.}};
}
