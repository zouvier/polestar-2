#pragma once
#include "p2/model.hpp"
#include <stdexcept>

namespace p2::divider {
// Working trim dimensions from individual pictures. Nothing here is
// suitable for specifying an anchor, a load rating or a replacement part.
inline constexpr double travel=86.;
inline const V pivot{3886.,0.,658.5};
inline const V floorEye{4240.,0.,635.},lidEye{4120.,0.,642.};
inline constexpr double bandStation=323.,bearingStation=224.;
inline double openSpan(){
    const double a=travel*deg;
    V p=lidEye-pivot;
    return length(pivot+V{p.x*std::cos(a)-p.z*std::sin(a),0.,p.x*std::sin(a)+p.z*std::cos(a)}-floorEye);
}
inline const double unrolled=openSpan()+.10,folded=length(lidEye-floorEye)-.25;
inline const double baseRun=(unrolled+folded)*.5,lidRun=(unrolled-folded)*.5;

// Show fabric as two constant-length runs with one crease on each side.
// The negative-Z branch folds between the base and the board. A slight
// slack at the travel limit and a folded offset avoid either toggle.
inline V crease(V end){
    V chord=end-floorEye;
    double gap=length(chord);
    if(gap<=baseRun-lidRun||gap>=baseRun+lidRun)
        throw std::logic_error("Divider strap outside articulated range");
    double x=(gap*gap+baseRun*baseRun-lidRun*lidRun)/ (2.*gap);
    V u=chord/gap;
    return floorEye+u*x+cross(u,V{0.,1.,0.})*std::sqrt(baseRun*baseRun-x*x);
}
void build(Model&);
}
