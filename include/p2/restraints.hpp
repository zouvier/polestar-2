#pragma once
#include "p2/openings.hpp"

namespace p2::restraints {
// Stationary front webbing and visible passive fittings only.
// All hidden locations and openings are model assumptions.
void install(Model&);
void slots(const std::string&,std::vector<openings::Slot>&);
void holes(const std::string&,std::vector<openings::Hole>&);
} // namespace p2::restraints
