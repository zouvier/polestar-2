#pragma once
#include "p2/openings.hpp"
#include "p2/profile.hpp"

namespace p2::archTrim {
// A right-hand fixture is mirrored as a completed unit. The three frame
// columns map the profile's local X/Y/Z into full car coordinates.
struct Piece {
    std::string name;
    Mat finish;
    profile::Recipe shape;
    V u,v,w,origin;
};
void holes(const std::string&,std::vector<openings::Hole>&);
void slots(const std::string&,std::vector<openings::Slot>&);
std::vector<openings::Slot> returns(const std::string&);
std::vector<Piece> pieces();
void add(Model&);
} // namespace p2::archTrim
