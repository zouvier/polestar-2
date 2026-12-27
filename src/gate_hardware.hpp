#pragma once
#include "p2/profile.hpp"
#include "p2/openings.hpp"

namespace p2::gate {
struct Piece {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
    bool zFirst=false;
};
std::vector<Piece> fittings();
void returns(const std::string&,std::vector<openings::Slot>&);
void holes(const std::string&,std::vector<openings::Hole>&);
void install(Model&);
} // namespace p2::gate
