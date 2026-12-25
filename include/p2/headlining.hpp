#pragma once
#include "p2/closures.hpp"
#include "p2/openings.hpp"

namespace p2::overhead {
// The same installed frame drives the moulding, the elbow spindle and
// both hinge lines. Passenger side here. Mirror the line at the car plane
// before taking a turn on the driver's side.
namespace visor {
inline constexpr double front=50., drop=101., side=91., lid=97.;
inline constexpr V origin{2060.,310.,1322.6};
inline const V fore{std::cos(-6.25*deg),0.,-std::sin(-6.25*deg)};
inline const V across{std::sin(-6.25*deg)*std::sin(-4.15*deg),std::cos(-4.15*deg),
                       std::cos(-6.25*deg)*std::sin(-4.15*deg)};
inline const V normal=cross(fore,across);
inline V at(V local){return origin+fore*local.x+across*local.y+normal*local.z;}
inline const V roller=at({-61.,136.,0.}), pivot=at({-61.,136.,24.});
inline constexpr double pinX=-45.,pinZ=8.6;
inline const V vanity=at({pinX,0.,pinZ});
}
std::vector<BodyPanel> postTrim();
BodyPanel liner();
void slots(const std::string& label,std::vector<openings::Slot>& list);
void add(Model& model);
} // namespace p2::overhead
