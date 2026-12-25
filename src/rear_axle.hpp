#pragma once
#include "p2/openings.hpp"
#include "p2/panels.hpp"

namespace p2 {
// The four smooth reference solids use the same tools in mesh and CAD.
std::vector<BodyPanel> rearCarrier();
void addRearAxle(Model&);
namespace aft {
Solid mesh(const BodyPanel&);
void holes(const std::string& name,std::vector<openings::Hole>& out);
void slots(const std::string& name,std::vector<openings::Slot>& out);
}
} // namespace p2
