#pragma once
#include "p2/model.hpp"

namespace p2 {
// Call once per axle. The existing chassis retains the rolling elements.
void addKnuckles(Model&,bool front);
}
