#pragma once
#include "p2/surface.hpp"

namespace p2 {
// Same parallel-transport frame and sample stations as the mesh tube.
// The auxiliary section sequence is private to the two geometry writers.
Bands tubeRings(const Loop& path,double radius,int sides,bool closed);
} // namespace p2
