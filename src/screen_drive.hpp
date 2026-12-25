#pragma once
#include "p2/closures.hpp"
#include "p2/profile.hpp"
#include "p2/surface.hpp"

namespace p2::wipe {
// Assembly poses inferred from LH-drive photographs. No vehicle drilling datums.
struct Fitting {
    std::string label;
    Mat finish;
    manifold::mat3x4 frame;
    profile::Recipe x,y,z;
};
struct PinBore { V centre,axis; double radius; };
struct Strip {
    std::string label;
    Mat finish;
    Bands rows;
    std::vector<PinBore> holes{};
};
std::vector<Patch> carrier();
std::vector<Strip> formed(const Patch& glass,bool lh);
struct Port { V center; double radius; };
std::vector<Port> ports(const std::string& panel);
std::vector<Fitting> hardware(const Patch& glass);
void install(Model&,const Patch& glass);
void seals(Model&,const Solid& cowl);
} // namespace p2::wipe
