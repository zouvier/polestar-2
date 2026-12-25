#pragma once
#include "p2/profile.hpp"

#ifdef P2_HAS_STEP
class TopoDS_Shape;
#endif

namespace p2::bonnetCatch {
struct Piece {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
    bool zFirst=false;
};
std::vector<Piece> fittings();
void install(Model&);
// Reference on the lower bar and outward unit vector of the lock deck.
// These points describe a trial motion only.
V barMidpoint(bool left);
V deckNormal();
// Shared estimated clamp plane for the moving striker and its inner sheet.
manifold::mat3x4 strikerFrame(double x=0.,double y=0.);
inline constexpr std::array<std::array<double,2>,2> strikerFixings={{{-63.,-36.},{16.,36.}}};
#ifdef P2_HAS_STEP
TopoDS_Shape loopStep();
#endif
} // namespace p2::bonnetCatch
