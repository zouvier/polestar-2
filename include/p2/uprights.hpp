#pragma once
#include "p2/openings.hpp"
#include "p2/panels.hpp"

namespace p2::posts {
// Inferred geometry for study only. The fixed pad, bolt pack and
// piercing share a frame. This is not a table of OEM mounting points.
struct Section {double x,y,z,width,depth,rake;};
using Rail=std::vector<Section>;
const Rail& frontPost();
struct Mount {
    V pin,u,v,n;
    double heel,base,pitch;
    manifold::mat3x4 frame() const{return {u,v,n,pin};}
    V centre(double d=0.) const{return pin+u*(heel+d)+v*base;}
};
Mount mount(bool rear,bool upper);
std::vector<BodyPanel> pressings();
std::vector<BodyPanel> headers();
std::vector<BodyPanel> joints();
double chord(const std::string&);
void holes(const std::string&,std::vector<openings::Hole>&);
void slots(const std::string&,std::vector<openings::Slot>&);
} // namespace p2::posts
