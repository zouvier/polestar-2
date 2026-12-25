#pragma once
#include "p2/surface.hpp"
namespace p2 {
// Common sketches for the sewn B-rep and the indexed mesh. Radii and
// offsets are in mm, and directions are measured in the wheel XZ plane.
struct Feature {
    Poly path;
    double corner;
    double height;
    Poly perimeter(double step)const;
};
struct Forging {
    Wheel wheel;
    double scale;
    int count;
    double phi;
    std::vector<Feature> holes,lands;
    static constexpr double gauge=18.;
    double period() const{return 2.*pi/count;}
    double root() const{return 76.*scale;}
    double edge() const{return 249.*scale;}
    double flat() const{return 254.*.85*scale;}
    double rise(double radius)const;
    Poly hub()const;
    Poly barrel()const;
    Forging(const Wheel& w,const std::string& design);
};
Poly capMark();
Solid wheelMesh(const Forging& profile);
void addCaliper(Model& model,const Axle& axle);
} // namespace p2
