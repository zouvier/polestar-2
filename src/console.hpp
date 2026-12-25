#pragma once
#include "p2/profile.hpp"
#include <string_view>

namespace p2::tunnel {
// Installed model in mm. Rotate X, then Y, then Z before translation.
// Most turning axes stand upright. Fingers use the transverse profile.
struct Piece {
    std::string name;
    Mat material;
    V origin;
    double tilt;
    profile::Recipe shape;
    double roll=90.,yaw=0.;
};
std::vector<Piece> profiles();
// In tray coordinates U runs forward and down, V is vehicle left.
// The charging surface, selector panel and cup rim are three planes.
// The included angle is constrained more closely than the car-frame pitch.
// Rounded trial from the dial, display and sill registration. The basic
// stamp drawing below uses its own coordinate grid. panelScale maps that
// drawing into mm for the fascia and case, including the native seats.
// Lever and dial dimensions have separate image constraints.
inline constexpr double trayYaw=180.,slope=38.5,deckRise=8.,panelScale=.88;
// The case sketches and the cup cassette share a common installation.
inline constexpr V caseOffset{-3.,0.,-16.};
inline constexpr V panelDatum{1867.,0.,808.},dialSketch{1782.5,0.,619.7};
inline constexpr V dialCentre=panelDatum+caseOffset;
inline constexpr V cupMount{65.,0.,95.},cupShift=cupMount+caseOffset;
inline V alongDeck(V delta){
    const double s=std::sin(deckRise*deg),c=std::cos(deckRise*deg);
    return dialCentre+V{c*delta.x+s*delta.z,delta.y,-s*delta.x+c*delta.z};
}
inline V deckPoint(V sketch){
    return alongDeck((sketch-V{dialSketch.x,0.,603.})*panelScale+V{0.,0.,603.-dialSketch.z});
}
// From the grid at U=20.25, V=33, W=-.41, the high contrast circular
// lip of the dial is 65.28 aft and 8.695 below the U,V origin plane.
inline const V tray=[]{
    double c=std::cos(slope*deg),s=std::sin(slope*deg);
    return dialCentre+V{-45.03*c-8.695*s,0.,-45.03*s+8.695*c};
}();
double selectorWidth(double x);
Poly panelEdge(double offset=0.);
void selectorDetails(std::vector<Piece>& parts);
void selectorFrame(Model& controls);
inline constexpr double usbU=45.,usbH=-.85,usbTravel=104.;
inline V usbPivot(bool inner){
    const double c=std::cos(slope*deg),s=std::sin(slope*deg);
    return tray+V{-usbU*c-usbH*s,inner?34.:60.,-usbU*s+usbH*c};
}
inline constexpr V lidSketch{2393.,0.,647.};
inline const V pivot=lidSketch+cupShift;
inline constexpr double liftDegrees=99.;
inline constexpr double insertTravel=160.;
// A trial extension across the forward cup. No physical limit known.
inline constexpr double forward=68.;
bool onSlide(std::string_view component);
bool onLid(std::string_view component);
bool onInsert(std::string_view component);
// Study block only. All inputs in millimetres, no implied device model.
struct PhoneBlock {
    double length=148.,width=72.,thickness=9.6,radius=9.;
};
Json writePhone(const fs::path& directory,const PhoneBlock& block={});
void add(Model& model);
} // namespace p2::tunnel
