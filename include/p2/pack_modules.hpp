#pragma once
#include "p2/profile.hpp"

namespace p2 {
// Packaging hypotheses for the 78 kWh study. The case is defined separately.
void addPackModules(Model&);

namespace pack_interior {
struct Piece {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
    bool thermal=false;
    // Unite the common base before forming the two separated side cheeks.
    bool zFirst=false;
};
std::vector<Piece> fittings();
std::vector<Piece> disconnect();
} // namespace pack_interior
} // namespace p2
