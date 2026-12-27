#pragma once
#include "p2/surface.hpp"

namespace p2::mounts {
// Polygonal operations for the same local sections used by the STEP writer.
// Retain the mesh's original chord counts and boolean grouping.
struct MeshTools {
    using Body=Solid;
    static Body plate(double a,double b,double c,double d,double corner,int n,
                      double low,double high,double roll,int steps=3){
        return roundedPlate(rect(a,b,c,d,corner,n),low,high,roll,steps);
    }
    static Body turned(const Poly& section,int n){
        return revolved(section,n).Rotate(90.);
    }
    static Body join(const std::vector<Body>& parts){return unite(parts);}
    static Body cylinder(double h,double r,int n){return Solid::Cylinder(h,r,r,{n});}
    static Body box(V c,V size){return p2::box(c,size);}
    static Body slope(const Body& part,double gradient){
        return part.Transform({{1.,0.,gradient},{0.,1.,0.},{0.,0.,1.},{}});
    }
};
} // namespace p2::mounts
