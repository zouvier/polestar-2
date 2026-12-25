#pragma once
#include "p2/panels.hpp"
#include "p2/openings.hpp"
#include "p2/profile.hpp"

namespace p2::sash {
struct Hardware {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<BodyPanel> feet(bool front);
std::vector<Hardware> hardware();
void slots(const std::string& name,std::vector<openings::Slot>& out);
std::vector<openings::Slot> tabs(const std::string& name);
Solid sheet(const Solid& host,const std::string& name);
void install(Model& m);
} // namespace p2::sash
