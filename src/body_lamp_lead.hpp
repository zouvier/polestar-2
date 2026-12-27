#pragma once
#include "lamp_retention.hpp"
#include <algorithm>
#include <stdexcept>

namespace p2::pod {
// Estimated section in the fixed outlet frame, radius and axial mm.
// The outer cuff follows the tapered rim. Its shoulders face the two
// annular ends of the gland. Keep a slim neck through the faceted
// preview bore. Twin bands mark the open stub toward the body.
inline void addBodyLeads(Model& m){
    auto jacket=revolved({
        {0.,-51.},{3.48,-51.},{3.78,-50.7},{3.78,-49.},
        {4.15,-48.65},{4.15,-47.85},{3.78,-47.5},{3.78,-46.25},
        {4.15,-45.9},{4.15,-45.1},{3.78,-44.75},{3.78,-42.},
        {3.86,-41.15},{5.15,-37.5},{5.4,-36.95},{5.4,-35.95},
        {7.4,-34.95},{7.65,-34.55},{7.65,-32.27},{8.38,-30.15},
        {8.38,-29.25},{8.15,-29.02},{7.54,-29.02},{7.4,-29.16},
        {7.4,-30.15},{6.52,-32.5},{2.84,-32.5},
        {2.84,-18.92},{5.55,-18.92},{5.83,-18.64},{5.83,-17.95},
        {5.45,-17.57},{3.78,-17.57},{3.78,-16.75},{3.52,-16.49},{0.,-16.49}
    },96);
    const auto seats=fittings();
    for(std::string side:{" L"," R"}){
        auto seat=std::find_if(seats.begin(),seats.end(),[&](const Piece& p){
            return p.label=="Lamp stay lead outlet"+side;
        });
        if(seat==seats.end())throw std::logic_error("Missing body lamp outlet"+side);
        m.add("Tail lamps","Lamp stay lead jacket"+side,Seal,jacket.Transform(seat->frame),Print::Skip,
              "Estimated fixed lamp lead. Both ends unassigned. Twin bands mark the body-side stub.");
    }
}
} // namespace p2::pod
