#include "p2/profile.hpp"
#include <stdexcept>

namespace p2::profile {
Poly axis(double radius,double start,double end){
    return {{0,start},{radius,start},{radius,end},{0,end}};
}
static Solid meshOf(const Feature& f){
    if(f.kind==Feature::Extrusion)return sectionPrism(f.outline,f.in,f.out);
    return revolved(f.outline,f.samples).Translate({f.center.x,0.,f.center.y});
}
Solid collect(const std::vector<Feature>& things){
    std::vector<Solid> shapes;
    shapes.reserve(things.size());
    for(auto& f:things)shapes.push_back(meshOf(f));
    return unite(shapes);
}
void Recipe::turn(Poly p,int n){add.push_back({Feature::Turning,std::move(p),{},0,0,n});}
void Recipe::bore(Poly p,P c,int n){cut.push_back({Feature::Turning,std::move(p),c,0,0,n});}
void Recipe::pin(double r,double a,double b,P c,int n){
    add.push_back({Feature::Turning,axis(r,a,b),c,0,0,n});
}
void Recipe::extrude(Poly p,double a,double b){
    add.push_back({Feature::Extrusion,std::move(p),{},a,b});
}
Solid mesh(const Recipe& spec){
    auto solid=collect(spec.add);
    if(!spec.cut.empty())solid=solid-collect(spec.cut);
    if(solid.Decompose().size()!=1)throw std::runtime_error("Disconnected profile component");
    return checked(solid,"Profile component");
}
Solid fromAxes(const Recipe& x,const Recipe& y,const Recipe& z,const std::string& label){
    std::vector<Solid> parts,cuts;
    for(auto r:{&x,&y,&z}){
        auto local=[&](const std::vector<Feature>& group){
            auto b=collect(group);
            return r==&x?b.Rotate(0.,0.,-90.):r==&z?b.Rotate(90.):b;
        };
        if(!r->add.empty())parts.push_back(local(r->add));
        if(!r->cut.empty())cuts.push_back(local(r->cut));
    }
    auto s=unite(parts);
    if(!cuts.empty())s=s-unite(cuts);
    return checked(s,label);
}
} // namespace p2::profile
