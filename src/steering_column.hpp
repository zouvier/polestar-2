#pragma once
#include "p2/openings.hpp"
#include "p2/surface.hpp"
#include "p2/profile.hpp"

namespace p2::column {
// Private, static LHD packaging study. Model references only, in mm.
inline constexpr V wheelCentre{1783.,-375.,832.};
inline constexpr double rakeDegrees=19.;
struct Piece {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
std::vector<Piece> fittings();
std::vector<Patch> bellows();
std::vector<Patch> gasket();
inline constexpr auto gasketName="Column bulkhead grommet";
Bands wire();
inline constexpr auto wireName="Column hanger spring";
inline constexpr auto sealName="Column diaphragm";
openings::Hole passage();
Solid ledgeHoles();
Solid leverSlot();
Solid hubSocket();
void add(Model&);
} // namespace p2::column
