// Sample the lower ramps on the formed door meshes. The distances
// here guard the reconstructed shape, not a vehicle or printer tolerance.
#include "p2/panels.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
using namespace p2;

double normalWall(const Solid& skin,double side,double x,double z){
    auto cuts=skin.RayCast({x,side*950.,z},{x,side*840.,z});
    if(cuts.size()!=2||cuts[0].crossing!=1||cuts[1].crossing!=-1||cuts[0].normal.y*side<=0.)
        throw std::runtime_error("Expected one outward skin and one backing");
    V p=cuts[0].position,n=normalize(cuts[0].normal);
    auto ray=skin.RayCast(p+.05*n,p-3.*n);
    if(ray.size()!=2||ray[0].crossing!=1||ray[1].crossing!=-1||length(ray[0].position-p)>1.e-6)
        throw std::runtime_error("Lost normal crossing");
    return dot(p-ray[1].position,n);
}
}

int main()try{
    using namespace p2;
    std::set<std::string> expected={"Front door L","Front door R","Rear door L","Rear door R"};
    bool good=true;
    for(const auto& panel:bodyPanelPatches(buildSkin())){
        if(!expected.erase(panel.name))continue;
        const bool front=panel.name.starts_with("Front");
        const double side=panel.name.back()=='R'?1.:-1.;
        auto skin=adaptiveBand(panel.faces,.039);
        double lo=3.,hi=0.;
        auto sample=[&](int x0,int x1,int dx,double bottom,int steps){
            for(int x=x0;x<=x1;x+=dx)for(int row=0;row<=steps;++row){
                double t=normalWall(skin,side,x,bottom+.5*row);
                lo=std::min(lo,t);
                hi=std::max(hi,t);
            }
        };
        if(front){
            sample(1410,1470,2,423.,32);
            // Include both blends and the rising trough across the leaf.
            sample(1726,2286,8,420.,96);
        }else sample(2800,2900,2,423.,32);
        std::cout<<panel.name<<" normal wall range in mm "<<lo<<" to "<<hi<<'\n';
        good&=lo>1.00&&hi<1.35;
    }
    if(!good||!expected.empty())throw std::runtime_error("Lower door ramp wall changed");
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
