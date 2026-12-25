#pragma once
#include "p2/profile.hpp"
#include "p2/openings.hpp"

namespace p2::foredeck {
// Shared tool definitions for the tessellated and STEP undershields.
struct Fastener {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<Fastener> hardware();
void bosses(const std::string& part,std::vector<openings::Slot>& additions);
}
