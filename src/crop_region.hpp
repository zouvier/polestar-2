#pragma once
#include "p2/model.hpp"
#include <cmath>
#include <stdexcept>

namespace p2::contact {
// Shared XYZ box. Local coordinates are the two increasing planar
// coordinates followed by the remaining vehicle coordinate.
struct Region {
    int u=0,v=1,w=2,nu=0,nv=0;
    V lo,hi;
    double du,dv,tolerance;
    V local(V p)const{return {p[u],p[v],p[w]};}
    V world(V p)const{V q{};q[u]=p.x;q[v]=p.y;q[w]=p.z;return q;}
    explicit Region(const Json& spec){
        if(!spec.is_object()||spec.size()!=6||spec.at("units")!="mm")
            throw std::invalid_argument("Expected an mm region with six fields");
        auto plane=spec.at("plane").get<std::string>();
        if(plane=="xz"){v=2;w=1;}
        else if(plane=="yz"){u=1;v=2;w=0;}
        else if(plane!="xy")throw std::invalid_argument("Plane must be xy, yz or xz");
        auto corner=[&](const char* name){
            auto& a=spec.at(name);
            if(!a.is_array()||a.size()!=3)throw std::invalid_argument("Expected an XYZ corner");
            V p{};
            for(int i=0;i<3;i++){
                if(!a[i].is_number()||!(std::abs(a[i].get<double>())<=8000))
                    throw std::invalid_argument("Invalid region coordinate");
                p[i]=a[i].get<double>();
            }
            return local(p);
        };
        lo=corner("minimum_mm");hi=corner("maximum_mm");
        if(!spec.at("spacing_mm").is_number()||!spec.at("max_error_mm").is_number())
            throw std::invalid_argument("Provide a numeric spacing and error limit");
        double pitch=spec.at("spacing_mm").get<double>();
        tolerance=spec.at("max_error_mm").get<double>();
        if(!(pitch>=.01&&pitch<=1000&&tolerance>0&&std::isfinite(tolerance)&&
             hi.x-lo.x>=.01&&hi.y-lo.y>=.01&&hi.z>lo.z))
            throw std::invalid_argument("Check increasing region bounds, pitch in 0.01 to 1000 and positive limit");
        nu=int(std::ceil((hi.x-lo.x)/pitch));nv=int(std::ceil((hi.y-lo.y)/pitch));
        if(nu>199||nv>199)throw std::invalid_argument("Use a smaller window or larger pitch. Maximum 200 samples per axis");
        du=(hi.x-lo.x)/nu;dv=(hi.y-lo.y)/nv;
    }
};
} // namespace p2::contact
