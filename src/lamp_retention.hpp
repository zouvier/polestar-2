#pragma once
#include "p2/openings.hpp"
#include "p2/profile.hpp"

namespace p2::pod {
// Model coordinates only. Neither a parts list nor measured vehicle datums.
struct Piece {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<Piece> fittings();
void returns(const std::string&,std::vector<openings::Slot>&);
void slots(const std::string&,std::vector<openings::Slot>&);
void install(Model&);
} // namespace p2::pod
