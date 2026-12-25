#pragma once
#include "p2/closures.hpp"
#include "p2/openings.hpp"
#include "p2/profile.hpp"

namespace p2::scuttle {
// Individual modelled pressings behind the dash. No validated interfaces.
std::vector<BodyPanel> pressings();
void ports(const std::string&,std::vector<openings::Slot>&);
struct Module {
    std::string label;
    Mat mat;
    manifold::mat3x4 placement;
    profile::Recipe body;
};
inline constexpr P pushPin{47.,-32.};
std::vector<Module> modules();
void addModules(Model&);
void add(Model&);
} // namespace p2::scuttle
