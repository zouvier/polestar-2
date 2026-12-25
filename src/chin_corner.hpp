#pragma once
#include "p2/surface.hpp"

// Visible break ratios from the MY24 side views and the raised ends on
// the loose front moulding. These are shape estimates, not fixing data.
namespace p2::nose {
inline constexpr double flareFoot=342.;
inline double paintBreak(double x){
    return 305.+10.*ease((x-216.)/109.)+2.*ease((x-325.)/76.)+15.*ease((x-397.)/30.);
}
inline double chinRow(double z,double lift,double stop){
    // Compress the lowest stations into the narrower band. End with
    // the original slope, leaving the fog mouth and eye unchanged.
    double u=clamp((z-284.)/(stop-284.));
    return z+lift*(1.-u)*(1.-u*u);
}
}
