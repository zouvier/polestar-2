#pragma once
#include "p2/model.hpp"

namespace p2 {
void addDoorMarkings(Model& car);
// Nominal reconstructed centres in the car XZ plane, from sill to glass.
// These layouts are for reference and display, never production tooling.
std::array<Poly,3> panelDoorCuts(); // front leading edge, B post, rear trailing edge
Poly panelRocker();
// Approximate registration of the left access port against the rear axle.
inline constexpr double flapDX=7.,flapDZ=28.;
double liftbackRelief(double y,double z);
// Shared plan stations across the half-span, t=0 on the centreline.
double panoRearX(double t);
double panoHalfSpan(double x);
double roofRailY(double x);
Poly panelWindowSurround();        // starts at the foot of the A pillar
// Nominal centre paths on the envelope, for the miniature or seals.
// In R/L pairs, 0-5 door edges as above, 6-7 hood shoulders, 8-9 front
// and 10-11 rear bumper joints. Across R to L, 12 hood to nose header,
// 13 leading edge over lamps, 14 hood to cowl. 15-16 liftback R/L from
// lower centre through lip to hinge centre. 17 charge flap L, closed.
enum class SeamTarget { Assembly, PrintBlank };
std::vector<std::vector<V>> panelSeams(const Skin&,SeamTarget target=SeamTarget::Assembly);

// All loops omit the repeated closing point. Shield and intake start
// at the bottom centre and run right. Lamps start at their inboard end
// and follow the bottom outboard. Diffuser is open, from L to R.
// Pass an optional output for the corresponding inner ends of the hems.
struct FasciaOpenings {
    std::vector<V> shield,headlampR,tailLampR,intake,diffuser;
};
FasciaOpenings fasciaOpenings(const Skin&,FasciaOpenings* inside=nullptr);

struct BodyPanel {
    std::string name;
    std::vector<Patch> faces;
};
std::vector<BodyPanel> bodyPanelPatches(const Skin&);
// Original hem fitting field for the inners. Does not emit exterior products.
std::vector<BodyPanel> doorPressingDatums(const Skin&);
std::vector<BodyPanel> pillarAppliques(const Skin&);
std::vector<BodyPanel> closureBackingPatches(const Skin&);
void addBodyPanels(Model&, const Skin&);
} // namespace p2
