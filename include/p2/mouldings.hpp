#pragma once
#include "p2/panels.hpp"

namespace p2 {
// Drawn base wall with permanent ribs or flanges. Drill after fusing the
// integral features. Hardware and adjacent mouldings stay independent.
struct Moulding {
    BodyPanel wall;
    std::vector<BodyPanel> ribs;
};
Moulding opposite(Moulding right);
Solid moulded(const Moulding& piece);
double deflectorSeat(bool front,double y);
std::vector<Moulding> airGuides();
void addAirGuides(Model&);
} // namespace p2
