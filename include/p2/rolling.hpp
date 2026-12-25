#pragma once
#include "p2/profile.hpp"

// Wheel-local frame X rear, Y outboard, Z up, origin on the wheel
// mounting plane. The two exporters consume these same profiles.
namespace p2::rolling {
inline constexpr double hatThickness=7., flangeOffset=47.2;
inline constexpr double pilotWheel=63.2, pilotRotor=63.5;
inline constexpr double pilotReach=11., flangeDiameter=136., registerDiameter=95.;
inline constexpr double flangePlane=-hatThickness-flangeOffset;
using profile::Recipe;
using profile::Feature;
using profile::mesh;
inline P lug(int i){return polar(Car::pcd/2.,pi/2+2*pi*i/5.);}
inline V origin(const Axle& a){return {a.x(),a.face(),Car::centerZ};}
Recipe disc(const Axle&);
Recipe flange();
Recipe joint(const Axle&);
Recipe axleWasher();
Recipe axleBolt();
Recipe retainer();
// Centre estimates from two Aleto hubs and the 31681852 inboard view.
// Both hands use the same local XZ convention. Never a drilling template.
inline P registerPoint(int i){
    return {(i&1)?-22.5:39.,((i&1)?55.:45.)*(i<2?1.:-1.)};
}
inline constexpr double bearingSeat=6.65;
inline constexpr double bearingScrewFace=flangePlane-30.7;
std::string registerName(int i);
Recipe bearingScrew(int i);
Recipe bearing();
// Common reference cone for the five rim seats and their loose rings.
// The 60 degree included angle, two-piece construction and 33.5 mm
// nominal shank are catalogue references. The small positive radial
// and axial gaps separate the representations in both export formats.
struct LugSeat {
    static constexpr double start=9.5, end=16.1, bore=8.1, socket=13.1;
    static constexpr double tanHalf=0.57735026918962576451;
    static constexpr double relief=.10, axialGap=.16;
    static constexpr double underHead=17.84, shank=33.5;
    static constexpr int sectors=80;
    static constexpr double radius(double along){return bore+(along-start)*tanHalf;}
};
Recipe rimHoles();
Recipe collar(int index);
Recipe cap(double scale);
Recipe bolt(int index);
Poly studPattern(bool pillar);
Solid drill(const Solid& wheel,double et);
} // namespace p2::rolling
