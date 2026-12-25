#pragma once
#include "p2/openings.hpp"
#include "p2/profile.hpp"

namespace p2::bonnet {
struct Piece {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<Piece> fittings();
void holes(const std::string&,std::vector<openings::Hole>&);
void slots(const std::string&,std::vector<openings::Slot>&);
void install(Model&);
} // namespace p2::bonnet
