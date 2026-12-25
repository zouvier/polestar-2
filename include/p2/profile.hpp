#pragma once
#include "p2/model.hpp"

namespace p2::profile {
// Machine a part from aligned extrusions and turned sections in a common
// frame. The same recipe feeds both the native and polygonal backends.
// Extrusions use XZ and travel along Y. Turned sections use radius and Y.
struct Feature {
    enum Kind {Turning,Extrusion} kind;
    Poly outline;
    P center{};
    double in=0.,out=0.;
    int samples=128;
};
struct Recipe {
    std::vector<Feature> add,cut;
    void turn(Poly outline,int n=192);
    void bore(Poly outline,P center,int n=40);
    void pin(double radius,double start,double end,P center,int n=36);
    void extrude(Poly outline,double start,double end);
};
Poly axis(double radius,double start,double end);
Solid collect(const std::vector<Feature>&);
Solid mesh(const Recipe&);
// Recipes are sketched in XZ and extruded in Y. A quarter turn gives
// a common system for machining along all three local axes.
Solid fromAxes(const Recipe& x,const Recipe& y,const Recipe& z,const std::string& label);
} // namespace p2::profile
