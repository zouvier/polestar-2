#pragma once
#include "p2/closures.hpp"
#include "p2/openings.hpp"

namespace p2::foredeck {
std::vector<BodyPanel> frontShields();
void addFrontShields(Model&);
void addHoles(const std::string&,std::vector<openings::Hole>&);
void addSlots(const std::string&,std::vector<openings::Slot>&);
} // namespace p2::foredeck
