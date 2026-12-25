#pragma once
#include "p2/openings.hpp"
#include "p2/panels.hpp"
#include "p2/profile.hpp"
namespace p2::sills {
// The side members shown below are not measured load-bearing parts.
BodyPanel outer();
BodyPanel inner();
profile::Recipe reinforcement();
void drain(const std::string& part,std::vector<openings::Hole>& out);
void add(Model&);
double chord(const std::string& name);
} // namespace p2::sills
