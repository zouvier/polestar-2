#pragma once
#include "p2/openings.hpp"
#include "p2/profile.hpp"

namespace p2::rockers {
// Reconstructed removable rocker hardware. The inner sill and moving
// steel pressing use the very same hypothetical features as the trim.
struct Piece {
    std::string name;
    Mat finish;
    profile::Recipe shape;
};
double split(double x);
std::vector<Piece> pieces();
std::vector<openings::Slot> returns(const std::string& part);
Solid mould(const Solid&,const std::string& part);
void holes(const std::string& part,std::vector<openings::Hole>& list);
void add(Model&);
} // namespace p2::rockers
