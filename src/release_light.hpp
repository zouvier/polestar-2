#pragma once
#include "p2/surface.hpp"
#include <cmath>

namespace p2::opener {
// Right-hand rear card in installed millimetres, including the card bow.
Bands formedLightSections();
inline bool window(double y){return std::abs(y)<665.;}
} // namespace p2::opener
