#pragma once
#include "p2/openings.hpp"
#include "p2/profile.hpp"
#include "p2/surface.hpp"

namespace p2::lift {
struct Equipment {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
struct Form {
    std::string label;
    Mat finish;
    Bands sections;
};
std::vector<Form> tracks();
profile::Recipe ribbing(bool front);
std::vector<Equipment> fittings();
void install(Model&);
Json report();
// Reconstructed loose-pane views. The bore centres only locate our trial lift.
void apertures(const std::string&,std::vector<openings::Hole>&);
} // namespace p2::lift
