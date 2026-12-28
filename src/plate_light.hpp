#pragma once
#include "p2/model.hpp"

namespace p2::plateLight {
void addPlate(Model&);

// All dimensions in the existing reversing frame. A transverse relief
// exposes each shank from behind, without changing the valance window.
inline Solid seat(Solid& bar,double u){
    bar=bar-prism(rect(u-6.4,-11.,u+6.4,11.),-19.,16.4);
    auto bridge=prism(rect(u-5.8,-15.6,u+5.8,15.6),-8.5,2.9);
    // Short planes fitted to both skins of the reconstructed valance.
    // Intercepts at |v|=14, derivatives along |u| and signed v.
    bool end=u>100.;
    for(double s:{-1.,1.}){
        bool high=s>0.;
        double outer=high?(end?.218:.400):(end?-3.029:-2.938);
        double inner=high?(end?-.959:-.758):(end?-4.513:-4.413);
        auto pad=[&](double z,bool front){
            double du=high?(end?-.004:-.0022):(end?-.0019:-.0011);
            double dv=high?(front?(end?.149:.156):(end?.144:.148)):(end&&front?.054:.059);
            // On the low side return into the cassette web below the
            // lip. A full-depth rib prolongs the stock slider crossing.
            double h=front?(high?4.25:1.5):(high?6.:3.);
            double edge=front&&!high?-9.1:s*14.85+.75;
            return prism(rect(-5.8,s*14.85-.75,5.8,edge),front?0.:-h,h)
                .Transform({{1.,0.,u<0.?-du:du},{0.,1.,dv},{0.,0.,1.},{u,0.,z-s*14.*dv}});
        };
        bar=bar+pad(outer+.30,true);
        bridge=bridge+pad(inner-.035,false);
    }
    auto boss=Solid::Cylinder(7.8,5.5,5.5,{40}).Translate({u,0.,-11.});
    auto bore=revolved({{0.,-12.},{3.2,-12.},{3.2,-3.6},{3.55,-3.2},
                        {3.55,-3.},{0.,-3.}},40).Rotate(90.).Translate({u,0.,0.});
    return (bridge+boss)-bore;
}
} // namespace p2::plateLight
