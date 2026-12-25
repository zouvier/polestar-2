#pragma once
#include "p2/surface.hpp"

namespace p2::aperture {
// One end-to-end set of sections defines both triangle and native exports.
// A closed run is periodic along the opening. Sheet ends join across gauge.
struct Form {
    std::string name;
    Mat material;
    Bands rows;
    bool closed;
    std::string basis;
};
std::vector<Form> rightSide();
void add(Model&);
Json witnesses();
}
