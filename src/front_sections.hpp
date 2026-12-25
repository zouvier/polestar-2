#pragma once
#include "p2/surface.hpp"

namespace p2::nose {
// Assembly planes in the local forebody layout. These three heights are
// inferred from head-on views. The rear termination of the air duct and
// the reinforcement above it have independent fixed sections.
inline constexpr double barRise=25.;
inline constexpr double lipRise=21.;
// A distinct lower return bends under the inset. Its fixing shelf
// follows the angle comparison at the centre and the side profiles
// out to the arch. The opening above and the tray seats stay fixed.
inline double returnDrop(double x){
    return (15.9-.2*ease((x-85.)/79.))*ease((359.-x)/139.);
}
inline double centerLift(double z){return lipRise+(barRise-lipRise)*ease((z-301.)/51.);}
inline double heel(double x){return ease((401.-x)/96.);}
inline double pocketLift(double z){
    return lipRise+12.*ease((z-283.)/63.)+4.*ease((z-350.)/76.)-5.*ease((z-496.)/81.);
}
inline double beamHeight(double z){
    // Leave the brow and the top row in place. Most of the draw is
    // concentrated around the lower lens edge.
    return z+33.*ease((753.-z)/129.);
}
} // namespace p2::nose
