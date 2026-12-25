#pragma once
#include "p2/openings.hpp"
#include "p2/closures.hpp"
namespace p2::rear {
// Local arrangement behind the cover. No bolt coordinate has been
// surveyed or inferred from the unrelated towbar A-I diagram.
struct Plate {
    std::string name;
    Mat color;
    openings::Plane datum;
    Poly perimeter;
    double start{},end{};
};
struct Axis {
    std::string name;
    Mat color;
    V seat;
    Poly profile;
};
std::vector<BodyPanel> wall();
std::vector<Plate> plates();
std::vector<Axis> turnedParts();
void drill(const std::string&,std::vector<openings::Hole>&);
void piercings(const std::string&,std::vector<openings::Slot>&);
void add(Model& m);
} // namespace p2::rear
