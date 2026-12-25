#pragma once
#include "p2/contact.hpp"
#include "crop_region.hpp"

namespace p2::contact {
struct Crop {
    // Station, travel and signed outward depth, in vehicle millimetres.
    std::vector<std::vector<V>> polygons;
    double bottom,top;
    Json source;
};
Crop surface(const Selection&,const fs::path& scan,const std::string& view,const Region&);
}
