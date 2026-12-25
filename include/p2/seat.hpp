#pragma once
#include "p2/surface.hpp"

namespace p2::seat {
using Stations=std::vector<std::array<double,5>>;
Solid pad(const Stations&,bool bottom=false,double exponent=.55);
Solid web(const Loop&,V across,double width=44.,double thickness=3.);
Solid dateStamp(bool left);
void benchTrim(Model& model);
void backrests(Model& model);
// Reconstruction in backrest axes, in millimetres. Local X is normal
// to the luggage face and local Z runs towards the head restraints.
// Estimated 108 degree stop places the leading load-face edge at X2614.
constexpr double rake=19.,fold=108.,armDrop=109.,passDrop=71.;
inline const V axis{3086.5,0.,652.};
// Model the visible fold in the carpet with a separate flexible lip
// represented as one short rigid strip per side. No inferred hardware.
inline const V carpetLine{3225.,0.,680.};
constexpr double carpetStart=78.,carpetEnd=24.;
inline const V up{std::sin(rake*deg),0.,std::cos(rake*deg)};
inline const V normal{up.z,0.,-up.x};
inline V at(double d,double y,double h){return axis+normal*d+V{0.,y,0.}+up*h;}
// The removed middle restraint has curved stays. Use one circular arc
// for each guide, post and head movement. Radius and travel are estimates.
constexpr double postRadius=850.,postHeight=302.,postDepth=50.,headTravel=71.;
inline const V headAxis=at(postDepth-postRadius,0.,postHeight);
inline const V armAxis=at(-30.,0.,64.),passAxis=at(89.,0.,80.);
} // namespace p2::seat
