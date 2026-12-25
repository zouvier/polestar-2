#include "p2/closures.hpp"
#include "pack_design.hpp"

#include <manifold/polygon.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2 {
namespace {
using namespace pack_design;

// Bound chordal error on the original plan-view arcs independently
// of the number of segments specified for a small fastening detail.
// This is only a local tessellation target, never a stamping tolerance.
int subdivisions(double radius,double span){
    constexpr double sag=.044;
    double maxAngle=2.*std::acos(1.-sag/std::max(sag,radius));
    return int(std::ceil(std::abs(span)/maxAngle));
}
Poly filletSamples(Poly p,double r){
    Poly out;
    corners(std::move(p),r,[&](P a,P center,P,double angle){
        double start=std::atan2(a.y-center.y,a.x-center.x);
        int count=std::max({2,int(std::ceil(std::abs(angle)*6)),subdivisions(r,angle)});
        for(int j=0;j<=count;++j)out.push_back(center+polar(r,start+angle*j/count));
    });
    return out;
}

Poly sample(const Outline& edge){
    auto& p=edge.corners;
    Poly q=edge.subdivisions?p2::rect(p[0].x,p[0].y,p[2].x,p[2].y,edge.radius,std::max(edge.subdivisions,subdivisions(edge.radius,pi/2.)))
                            :filletSamples(p,edge.radius);
    return edge.inset?chordInset(q,edge.inset):q;
}

Loop ring(const Poly& p,double z){
    Loop q;
    for(auto a:p)q.emplace_back(a.x,a.y,z);
    return q;
}
void join(Net& net,const Loop& a,const Loop& b,bool flip=false){
    for(size_t i=0,n=a.size();i<n;++i){
        size_t j=(i+1)%n;
        net.quad(a[i],a[j],b[j],b[i],flip);
    }
}

void stamp(Net& net,const Poly& plate,double z,const Draws& forms,double back){
    manifold::Polygons faces{plate};
    for(auto& f:forms){
        // Outer and inner profiles share the same circle centres in a
        // normal section. Back shifts the bend radii, never just the Z.
        auto bend=f.section(z,back);
        auto edge=sample(f.edge);
        faces.emplace_back(edge.rbegin(),edge.rend());
        Loop prev=ring(edge,z-back);
        auto step=[&](P dh){
            Loop next=ring(chordInset(edge,dh.x),dh.y-back);
            join(net,prev,next,back>0);
            prev=std::move(next);
        };
        // Finer near tangency to keep the adjacent large flats optically flat.
        int n=std::max({4,int(std::ceil(6.*bend.a)),subdivisions(std::max(bend.r,bend.s),1.72*bend.a)});
        auto angle=[=](int i){double t=double(i)/n;return bend.a*t*(.28+.72*t);};
        for(int i=1;i<=n;i++)step(bend.foot(angle(i)));
        for(int i=n;i>=0;i--)step(bend.crest(angle(i)));
        stamp(net,chordInset(edge,bend.w),bend.level,f.detail,back);
    }
    Loop v;
    for(auto& p:faces)for(auto a:p)v.emplace_back(a.x,a.y,z-back);
    for(auto t:manifold::Triangulate(faces,-1.,false)){
        V a=v[t.x],b=v[t.y],c=v[t.z];
        if(back>0)std::swap(b,c);
        net.quad(a,b,c,a);
    }
}

struct Portable {
    using Body=Solid;
    // Filled underside of one offset face. Used in pairs to keep an
    // intersecting draw hollow across its full saddle.
    static Solid die(const Outline& boundary,double z,double t,const Draw& draw,double base){
        auto edge=sample(boundary);
        Net net;
        stamp(net,edge,z,{draw},t);
        join(net,ring(edge,base),ring(edge,z-t),t>0.);
        auto low=ring(edge,base);
        for(auto tri:manifold::Triangulate({edge},-1.,false)){
            V a=low[tri.x],b=low[tri.y],c=low[tri.z];
            net.quad(a,b,c,a,t==0.);
        }
        return net.solid("Case forming tool");
    }
    static Solid pressing(const Outline& boundary,double z,double t,const Draws& draws){
        auto outline=sample(boundary);
        Net net;
        double radius=edgeRoll(t);
        Poly land=chordInset(outline,radius);
        stamp(net,land,z,draws,0.);
        stamp(net,land,z,draws,t);
        Loop prev=ring(land,z-t);
        for(int side:{0,1})for(int i=side?0:1;i<=3;i++){
            double a=(side?i:i-3)*pi/6.;
            auto next=ring(chordInset(outline,radius*(1.-std::cos(a))),
                           (side?z-radius:z-t+radius)+radius*std::sin(a));
            join(net,prev,next);
            prev=std::move(next);
        }
        return net.solid("Formed case panel");
    }

    // Thin closed perimeter with a through opening. The seam is separable.
    static Solid bead(const Outline& boundary,double z,double width,double h){
        auto p=sample(boundary);
        Bands sections;
        double r=beadRadius(width,h);
        for(auto c:p2::rect(0.,0.,width,h,r,4))
            sections.push_back(ring(chordInset(p,c.x),z+c.y));
        return loftRings(sections,false);
    }
    static Solid rimHead(V base,const Poly& section){
        return p2::revolved(section,48).Rotate(90.).Translate(base);
    }
    static Solid mirror(const Solid& s){return p2::mirror(s);}
    static Solid turnX(const Solid& s){return s.Rotate(90);}
    static Solid sectionPrism(const Outline& p,double lo,double hi){return p2::sectionPrism(sample(p),lo,hi);}
    static Solid channel(const Outline& p,double x0,double x1){
        return sectionPrism(p,-x1,-x0).Rotate(0,0,90);
    }
    static Solid inclined(const Tube& outer,const std::vector<Tube>& cuts,Slope slope){
        auto s=channel(outer.section,outer.x0,outer.x1);
        for(auto& a:cuts)s=s-channel(a.section,a.x0,a.x1);
        return s.Warp([=](V& v){v.y+=slope.at(v.x);});
    }
    static Solid box(V c,V size){return p2::box(c,size);}
    static Solid ovalBox(V c,V size,double r){return p2::ovalBox(c,size,r);}
    static Solid roundedPlate(const Outline& p,double lo,double hi,double r){
        return p2::roundedPlate(sample(p),lo,hi,r,std::max(4,subdivisions(r,pi/2.)));
    }
    static Solid curvedPlate(const Poly& p,bool,double lo,double hi,double r){
        return p2::roundedPlate(p,lo,hi,r,std::max(4,subdivisions(r,pi/2.)));
    }
    static Solid finishTray(const Solid& s){
        return s.WithPrecision(2.e-7).RemoveDegenerates();
    }
};
} // namespace

void addPack(Model& m) {
    constexpr auto note="78 kWh exterior study from donor photographs. Placement, wall gauges and interfaces inferred. No verified mounts or internal detail";
    pack_design::Design<Portable>::build([&](std::string name,Mat mat,Solid s){
        constexpr auto detail="Forward lid head visible in 78 kWh donor images. Approximate visual cap only. No hole or vehicle mount inferred";
        m.add("Battery",name,mat,s,Print::Skip,name.starts_with("Forward rim head ")?detail:note);
    });
}
} // namespace p2
