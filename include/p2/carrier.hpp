#pragma once
#include "p2/openings.hpp"
#include "p2/profile.hpp"
#include "p2/closures.hpp"

namespace p2::carrier {
std::vector<BodyPanel> pressings();
void slots(const std::string& host,std::vector<openings::Slot>& out);
struct Detail {
    std::string name;
    Mat finish;
    profile::Recipe shape;
    bool upright=false;
};
std::vector<Detail> fittings();
void add(Model&);
} // namespace p2::carrier
