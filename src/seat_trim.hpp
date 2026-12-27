#pragma once
#include "p2/seat_tracks.hpp"

namespace p2::seat {
// Local Y is positive towards the right door. Fittings use vehicle X and Z,
// local Y, and a track-origin translation. Reflect for the left side.
std::vector<tracks::Member> trimFittings();
void trim(Model&);
// Estimated front head cushion in vehicle Z. The Zinc chart includes
// a smooth margin above the crown and below the collar reliefs.
inline constexpr double headTop=1300.;
inline constexpr double headChartTop=headTop+10.,headChartHeight=headChartTop-1040.;
// Local usable half width in front elevation, inside the twin stitching.
double perforationLimit(bool headrest,double z);
// Manual travel is illustrative. The two guides stay on the moving seat.
inline constexpr double extensionStroke=48.;
inline bool onExtension(std::string_view name){return name.starts_with("Thigh ");}
} // namespace p2::seat
