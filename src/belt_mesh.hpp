#pragma once
#include "moulded.hpp"

namespace p2::belt {
struct MeshTools : mounts::MeshTools {
    static Body mirrorX(const Body& part){return part.Mirror({1,0,0});}
    static Body shear(const Body& part,double dx,double dy,V origin){
        return part.Transform({{1.,0.,0.},{0.,1.,0.},{dx,dy,1.},origin});
    }
    static Body prism(const Poly& p,double z,double h){return p2::prism(p,z,h);}
    static Body sectionPrism(const Poly& p,double lo,double hi){return p2::sectionPrism(p,lo,hi);}
    static Body rolled(const Poly& p,double lo,double hi,double r){return roundedPlate(p,lo,hi,r,4);}
    static Body ovalBox(V c,V size,double r){return p2::ovalBox(c,size,r);}
    static Body sleeve(double lo,double hi,double r,double bore,double begin,double end){
        auto shell=cylinderY(r,lo,hi,0.,0.,52)-cylinderY(bore,lo-1.,hi+1.,0.,0.,48);
        return shell.Warp([&](V& v){v.y+=v.z*mix(begin,end,(v.y-lo)/(hi-lo));});
    }
    static Body post(P center,double r,double bottom,double top){
        return prism(ellipse(center,{r,r},44),bottom,top-bottom);
    }
};
} // namespace p2::belt
