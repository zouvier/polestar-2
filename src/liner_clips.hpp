#pragma once
#include "p2/profile.hpp"
#include "p2/openings.hpp"

namespace p2::linerTrim {
// Right-hand hardware, mirrored by the same two consumers as the wet side.
// Model registration only. Do not use the stations as body hardpoints.
struct Part {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<Part> clips();
std::vector<Part> fixtures();
void cut(const std::string&,std::vector<openings::Hole>&);
void install(Model&);
void screw(profile::Recipe&,double seat);
} // namespace p2::linerTrim
