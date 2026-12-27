#pragma once
#include "p2/surface.hpp"
#include <cmath>

namespace p2::roofplan {
// Model estimates in mm. Plan each reveal on the same clamped
// longitudinal stations as the panoramic sheet. Keep the screen,
// antenna saddle and hatch landing independent of the side taper.
// Nominal substrate for the perimeter of the painted roof fin.
const Patch& antennaSeat();

inline const Poly draws{{2099.,0.},{2143.,0.},{2224.,20.},{2407.,46.},
        {2617.,52.},{2801.,52.},{3012.,52.},{3139.,50.},{3240.,47.},{3309.,46.}};
inline double tail(double x) {
    return draws.back().y*ease((3440.-x)/(3440.-draws.back().x));
}
inline double shift(double y,double draw) {
    return y-std::copysign(draw*ease((std::abs(y)-180.)/310.),y);
}
}
