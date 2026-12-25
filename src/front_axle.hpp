#pragma once
#include "p2/openings.hpp"
#include "p2/panels.hpp"
#include "p2/profile.hpp"

namespace p2 {
std::vector<BodyPanel> frontCarrier();
void addFrontAxle(Model&);
namespace foreAxle {
// Shared projected piercings for the four main pressings.
void holes(const std::string&,std::vector<openings::Hole>&);
void slots(const std::string&,std::vector<openings::Slot>&);
struct AxlePart {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<AxlePart> clamps();
std::vector<AxlePart> webs();
Solid mesh(const BodyPanel&);
inline constexpr auto datum="Form study from a MY24 32395141 donor. Unmeasured stampings and bores";
}
} // namespace p2
