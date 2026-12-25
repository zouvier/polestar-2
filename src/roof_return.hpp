#pragma once
#include "p2/panels.hpp"
#include "p2/profile.hpp"
#include "p2/openings.hpp"

namespace p2::roofside {
// No production drawing. The inserts and the doubler are a packaging study.
struct Piece {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<BodyPanel> doublers();
std::vector<Piece> nuts();
void holes(const std::string&,std::vector<openings::Hole>&);
void install(Model&);
bool isWall(const std::string&);
Json evidence();
} // namespace p2::roofside
