#pragma once
#include "p2/model.hpp"

namespace p2 {
// Each row follows a closed perimeter. The rows form a clamped cubic
// cross-section, for example the rounded rim of a window opening. Adjacent
// perimeter spans are C2 even at the four edges used for CAD interchange.
using Loop = std::vector<V>;
using Bands = std::vector<Loop>;
std::vector<Patch> rolledBand(std::string name, const std::vector<Bands>& sections);
Solid sampleCapped(const Bands& net,int lengthSteps=4,int ringSteps=5);
Solid sampleBand(const std::vector<Patch>& faces, int along=6, int across=3);
// Use common adaptive knot divisions on each side of a joined edge.
// target is a chord sampling choice in mm, not a bound on the vehicle.
Solid adaptiveBand(const std::vector<Patch>& faces,double target=.04,Loop* hems=nullptr);
Loop clampedInterval(const Loop& ring,int first,int last);
Loop closedSpline(const Loop& poles,int steps);
Poly closedSpline(const Poly& poles,int steps);
Loop openSpline(const Loop& poles,int steps);
Poly openSpline(const Poly& poles,int steps);
// Join two matching tensor patches along all four edges without
// triangulating the CAD representation.
std::vector<Patch> closeSheet(Patch outer,Patch inner);
std::vector<Patch> closeSheet(Patch outer,V thicknessVector);
double greville(int index,int count);
// Local XY footprint with eased front and rear edges. Z follows the thickness.
Solid roundedPlate(Poly outline,double zMin,double zMax,double radius);
Solid roundedPlate(Poly outline,double zMin,double zMax,double radius,int steps);
Poly roundedPath(const Poly& points,double maxStep);
} // namespace p2
