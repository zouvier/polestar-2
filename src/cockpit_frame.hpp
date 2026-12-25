#pragma once
#include "p2/model.hpp"

namespace p2::instrument {
// Local dash patterns include the display, the pair of shelf flanges
// and the steering pillar. Move the attachment geometry together.
// Estimated from the cabin images, with the lens as the shared origin.
inline constexpr V pattern{1621.,0.,829.};
inline constexpr V anchor{1714.6,0.,930.05};
inline constexpr double lean=4.;
inline V direction(V v){
    double c=std::cos(lean*deg),s=std::sin(lean*deg);
    return {c*v.x-s*v.z,v.y,s*v.x+c*v.z};
}
inline V point(V v){return anchor+direction(v-pattern);}
inline Solid fitted(const Solid& s){
    return s.Rotate(0.,-lean,0.).Translate(anchor-direction(pattern));
}
} // namespace p2::instrument
