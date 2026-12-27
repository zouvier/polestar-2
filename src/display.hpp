#pragma once
#include "p2/profile.hpp"

namespace p2::display {
// x in each sketch is rightward in the REAR service view (-vehicle Y).
// Positive sketch depth goes from the face towards the dash. The common
// recipe uses Y = -depth. Place it by yawing -90 and THEN pitching -13.5
inline constexpr double pitch=-13.5;
inline const V origin{1621.+2.6*std::cos(pitch*deg),0.,829.-2.6*std::sin(pitch*deg)};
struct Piece {
    std::string name;
    Mat finish;
    profile::Recipe shape;
    // Fused and bored after hollowing the receiver tray.
    profile::Recipe posts{};
};
std::vector<Piece> profiles();
enum class Host { Facing, Channel, Stack, Hem };
Solid pierce(const Solid&,Host);
void install(Model& model);
}
