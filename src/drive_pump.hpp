#pragma once
#include "p2/model.hpp"

namespace p2::drivePump {
// The front case in drives.cpp uses X relative to the front axle.
Solid seat(const Solid& casework);
void add(Model&);
}
