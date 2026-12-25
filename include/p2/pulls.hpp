#pragma once
#include "p2/openings.hpp"
#include "p2/surface.hpp"

namespace p2::pulls {
// The draw, bracket, bridge, holes and gasket share a single local
// mounting plane. A reference layout only, not a drill pattern.
openings::Plane seat(bool front,bool right=true);
V draw(V point,bool front);
void slots(const std::string& part,std::vector<openings::Slot>& list);
void holes(const std::string& part,std::vector<openings::Hole>& list);
Bands bridge(bool front);
struct Layer {
    std::string name;
    Mat finish;
    double back,face;
    Poly outline;
    std::vector<Poly> holes;
};
std::vector<Layer> carrier(bool front);
void add(Model& car);
} // namespace p2::pulls
