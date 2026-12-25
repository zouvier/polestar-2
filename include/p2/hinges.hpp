#pragma once
#include "p2/profile.hpp"
#include "p2/uprights.hpp"

namespace p2::posts {
// Moving leaf only. Approximate pitch inferred from gridded donor
// photographs. Aperture shapes, fasteners and installed centres remain
// provisional until the subject vehicle is measured.
inline constexpr double leafHalfPitch=35.;
// Each cut or addition is drawn on a plane perpendicular to its
// operation. Along-X sketches use (-Y,Z). Along-Z sketches use (X,-Y).
struct Fitting {
    std::string label;
    bool moving;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
    double loopReach=0.;
};
manifold::mat3x4 catchFrame(bool rear);
std::vector<Fitting> hardware();
void strikerReturn(const std::string&,std::vector<openings::Slot>&);
constexpr double bend=7.5, reach=15., flat=3.5, wire=3.65, foot=5.65;
} // namespace p2::posts
