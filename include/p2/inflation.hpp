#pragma once
#include "p2/profile.hpp"

namespace p2::inflation {
// Coordinates are relative to the wheel centre. The second coordinate
// is distance along the valve, positive towards the screw cap. The two
// spot faces and the bore share one frame with every part of the valve.
struct Port {
    V origin,u,v,w;
    Port(const Wheel& wheel,const std::string& design);
    V point(V p)const{return origin+u*p.x+v*p.y+w*p.z;}
    Solid locate(const Solid& part)const;
};
struct Item {
    std::string name;
    Mat material;
    profile::Recipe recipe;
};
profile::Recipe counterbore();
std::vector<Item> parts();
// Section from the inboard bead to the outboard bead, via the inside
// crown. Both the CAD reference and mesh use this path.
Poly innerLiner(const Wheel&,bool stock);
manifold::Polygons legend(const Wheel&,bool stock);
Solid casing(const Wheel&,bool stock);
Poly acousticStrip(const Wheel&);
Solid foam(const Wheel&);
} // namespace p2::inflation
