#pragma once
#include "p2/openings.hpp"
#include "p2/profile.hpp"

namespace p2::impact {
// Exterior package for visual inspection only. Dimensions, locations,
// bar profiles and joints are unmeasured. No crash or towing model.
// Joint layout shared with front_axle.cpp. A forward view shows both
// foot diagonals rising to the viewer's right. These are model values.
inline constexpr double lowerFace=320., receiverPinX=722.;
// Conditional placement beneath the retained drive and ahead of the
// arm clevis. The broader L socket and the opening order are visual
// observations. Widths, elevations and the block step are estimates.
inline constexpr double mouthEdge=458.;
inline constexpr double mouthWidth(double side){return side>0.?64.:96.;}
inline constexpr double receiverZ(bool high){return high?277.8:242.8;}
inline P lowerSite(double hand,bool high){
    return {((hand>0.)==high)?374.:481.,high?267.5:244.};
}
struct Sweep {
    std::string name;
    Mat finish;
    double cx,halfAngle;
    Poly perimeter;
    std::vector<Poly> voids;
};
struct Part {
    std::string name;
    Mat finish;
    openings::Plane datum;
    profile::Recipe section;
};
std::vector<Sweep> bars();
std::vector<Part> fittings();
void drill(const std::string& host,std::vector<openings::Hole>& out);
void windows(const std::string& host,std::vector<openings::Slot>& out);
std::vector<Part> receivers();
void addReceivers(Model& m);
void add(Model& m);
} // namespace p2::impact
