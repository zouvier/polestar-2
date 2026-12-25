#pragma once
#include "p2/openings.hpp"
#include "p2/profile.hpp"

#ifdef P2_HAS_STEP
class TopoDS_Shape;
#endif

namespace p2::tailCatch {
// Reference geometry only. The exposed throat is shown in the
// release-ready condition throughout the existing rigid liftback track.
struct Piece {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
    bool zFirst=false;
};
std::vector<Piece> fittings();
void install(Model&);
void returns(const std::string&,std::vector<openings::Slot>&);
void slots(const std::string&,std::vector<openings::Slot>&);
void holes(const std::string&,std::vector<openings::Hole>&);
#ifdef P2_HAS_STEP
TopoDS_Shape stapleStep();
#endif
} // namespace p2::tailCatch
