#pragma once
#include "p2/profile.hpp"
#include "p2/openings.hpp"

namespace p2::aftTrim {
// Registration in the reconstructed model only. No measured mount datums.
struct Detail {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<Detail> fittings();
void returns(const std::string& host,std::vector<openings::Slot>& add);
void slots(const std::string& host,std::vector<openings::Slot>& cut);
void holes(const std::string& host,std::vector<openings::Hole>& cut);
V pocket(V p,double row);
void install(Model&);
} // namespace p2::aftTrim
