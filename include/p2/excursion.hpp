#pragma once
#include "p2/linkages.hpp"
#include <array>

namespace p2::links {
// Conservative displacement from the middle of a single-channel interval.
// driver is empty for stationary objects. Identical drivers leave relative
// placement unchanged, including fixed offsets along child tracks.
class Excursion {
    std::array<V,8> corners;
    double radius(V origin)const;
    double radius(V origin,V axis)const;
    double stay(V anchor,V end,V moved,double travel,bool sliding)const;
public:
    std::string driver;
    Excursion(const std::string& track,const std::string& sweep,
              const Settings& fixed,V low,V high);
    // Arguments are in the channel unit. Infinity asks for subdivision.
    double bound(double centre,double halfWidth)const;
};
} // namespace p2::links
