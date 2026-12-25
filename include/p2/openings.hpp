#pragma once
#include "p2/model.hpp"

namespace p2::openings {
// Model coordinates only. No measured vehicle interface locations.
struct Plane {
    V origin,u,v,normal;
    Plane(V centre,V outward);
    V at(P point,double depth)const{return origin+u*point.x+v*point.y+normal*depth;}
    manifold::mat3x4 matrix()const{return {u,v,normal,origin};}
};
// Carrier reference frame and the overhanging plate-light bar.
inline Plane plate(){return {{4538.4,0.,532.},{1.,0.,.053}};}
inline Plane reversing(){return {{4566.,0.,623.},{.441,0.,-.8975}};}
struct Rib {Poly loop;double lo,hi;};
struct Access {
    std::string title;
    Plane frame;
    Poly outline,aperture;
    std::vector<Rib> returns;
};
// Common cutting tools for CAD, mesh and the interlocking shields.
struct Hole {V origin,axis; double radius; double halfLength=18.; int segments=48;};
struct Slot {Plane frame; Poly loop; double start=-10.,end=10.;};
std::vector<Hole> holes(const std::string& part);
std::vector<Slot> slots(const std::string& part);
Solid pierce(const Solid& host,const std::string& name);
struct Sensor {
    std::string name;
    Plane frame;
};
std::vector<Access> lids(const std::string& part);
std::vector<Sensor> locations(const std::string& part);
constexpr double sensorRadius=10.95;
Solid finish(Model&,const std::string& part,const Solid& sheet);
} // namespace p2::openings
