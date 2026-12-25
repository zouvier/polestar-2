#pragma once
#include "p2/rockers.hpp"

namespace p2::blades {
void holes(const std::string&,std::vector<openings::Hole>&);
void slots(const std::string&,std::vector<openings::Slot>&);
std::vector<openings::Slot> returns(const std::string&);
std::vector<rockers::Piece> retainers();
} // namespace p2::blades
