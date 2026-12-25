#pragma once
#include "p2/profile.hpp"

namespace p2::mats {
// Model-space centres estimated from the textile set. No measured pin
// spacing, snap interference, extraction force or pedal travel is known.
inline constexpr double x=1712.,height=331.;
inline constexpr double centres[]={216.,552.};
struct Piece{
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<Piece> hardware();
} // namespace p2::mats
