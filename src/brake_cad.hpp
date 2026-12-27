#pragma once
// Included inside cad.cpp's private namespace. Each product is in the
// installed frame. Keep the hub, disc and retainer with their old owners.
namespace brakeCAD {
using Body=mounts::NativeBody;

// Swept return courses can be concave. Keep every station, including the
// closing span around the bore. Split the sweep to avoid a coincident seam.
Shape annulus(const Bands& rows){
    BRepBuilderAPI_Sewing sew(1.e-6);
    for(size_t i=0;i<rows.front().size();++i){
        for(size_t k=0;k<4;++k){
            Bands patch;
            for(size_t j=rows.size()*k/4;j<=rows.size()*(k+1)/4;++j){
                const auto& ring=rows[j%rows.size()];
                patch.push_back({ring[i],ring[(i+1)%ring.size()]});
            }
            sew.Add(ruledPatch(patch));
        }
    }
    return closeSolid(sew);
}

struct Native {
    using Body=mounts::NativeBody;
    using Output=Items;
    static Body revolve(const Poly& profile,int sectors){
        if(sectors>=40)return {p2::revolve(0.,0.,0.,profile)};
        // A circular replacement for low-sided stock overstates its
        // cross-section. Loft the authored polygonal stations directly.
        Bands rings;
        for(auto p:profile)if(p.x>0.){
            auto& ring=rings.emplace_back();
            for(auto q:ellipse({},{p.x,p.x},sectors))ring.push_back({q.x,p.y,-q.y});
        }
        return {profile.front().x==0.?ruledLoft(rings):annulus(rings)};
    }
    static Body prism(const Poly& profile,double base,double depth){
        return Body{prismXZ(profile,-base-depth,-base)}.Rotate(-90.);
    }
    static Body sectionPrism(const Poly& profile,double a,double b){
        return {prismXZ(profile,a,b)};
    }
    static Body cylinder(double h,double r,int n){
        if(n<=32)return prism(ellipse({},{r,r},n),0.,h);
        return {BRepPrimAPI_MakeCylinder(r,h).Solid()};
    }
    static Body drill(P p,double radius,double start,double end,int sides){
        return cylinder(end-start,radius,sides).Rotate(-90.).Translate({p.x,start,p.y});
    }
    static Body box(V p,V dimensions){
        return {BRepPrimAPI_MakeBox(pt(p-dimensions*.5),pt(p+dimensions*.5)).Solid()};
    }
    static Body reflect(const Body& s,V n){
        gp_Trsf t;
        t.SetMirror(gp_Ax2(gp::Origin(),gp_Dir(n.x,n.y,n.z)));
        return s.transformed(t);
    }
    static Body sizeBlank(const Body& part,V pivot,V factors){
        gp_GTrsf t;
        for(int i=0;i<3;++i){
            t.SetValue(i+1,i+1,factors[i]);
            t.SetValue(i+1,4,pivot[i]*(1.-factors[i]));
        }
        return {BRepBuilderAPI_GTransform(part.shape,t,true).Shape()};
    }
    static Body ellipsoid(V center,V radius,int n){
        // The flat rubber tips use the source meridian about local Z.
        if(radius.x!=radius.y||n%4)throw std::logic_error("Invalid cap section");
        Poly path{{0.,-radius.z}};
        for(int i=1-n/4;i<n/4;++i){
            auto p=polar(1.,2.*pi*i/n);
            path.emplace_back(radius.x*p.x,radius.z*p.y);
        }
        path.push_back({0.,radius.z});
        return Body{p2::revolve(0.,0.,0.,path)}.Rotate(90.).Translate(center);
    }
    static Body tube(const Loop& path,double r,int sides){
        return {ruledLoft(tubeRings(path,r,sides,false))};
    }
    static Body loftRings(const Bands& courses,bool caps){
        return {caps?ruledLoft(courses):annulus(courses)};
    }
    // Construct the rolled edge in the original XZ section. Use the
    // four angular stations per quadrant of the display plate, preserving
    // its inset at the flat faces even at re-entrant corners.
    static Bands plateBands(const Poly& outline,double lo,double hi,double radius){
        int n=int(outline.size());
        double area=0.;
        for(int i=0;i<n;++i)area+=cross(outline[i],outline[(i+1)%n]);
        radius=std::min(radius,.49*(hi-lo));
        Poly offset;
        for(int i=0;i<n;++i){
            P u=normalize(outline[i]-outline[(i+n-1)%n]);
            P v=normalize(outline[(i+1)%n]-outline[i]);
            P t=normalize(u+v);
            offset.push_back(P{-t.y,t.x}*(std::copysign(radius,area)/std::max(.45,dot(t,u))));
        }
        Bands bands;
        for(int side:{0,1})for(int step=0;step<=4;++step){
            auto& section=bands.emplace_back();
            double angle=(side?step:step-4)*pi/8.;
            double y=(side?hi-radius:lo+radius)+radius*std::sin(angle);
            for(int i=0;i<n;++i){
                auto p=outline[i]+offset[i]*(1.-std::cos(angle));
                section.push_back({p.x,y,p.y});
            }
        }
        return bands;
    }
    static Body plate(const Poly& outline,double lo,double hi,double radius){
        return {ruledLoft(plateBands(outline,lo,hi,radius))};
    }
    static void emit(Items& items,const std::string& name,Mat mat,const Body& part,const char*){
        auto shape=part.finish();
        valid(shape,name);
        matched(items,name,shape,mat);
    }
};

using Details=brakeDetail::Details<Native>;
void mountsFor(Items& items,const Axle& a){
    const bool front=a.isFront;
    for(bool high:{false,true}){
        auto centre=brakeMount::axis(front,high);
        auto origin=rolling::origin(a)+V{centre.x,brakeMount::seat(front),centre.y};
        std::string name=front?"Front ":"Rear ";
        name+="caliper inboard "+std::string(high?"upper":"lower")+" mount sleeve";
        for(bool lhs:{false,true}){
            auto sleeve=annulus(brakeMount::followerRows(front,true,lhs));
            auto body=Body{sleeve}.Translate(origin);
            items.push_back({name+(lhs?" L":" R"),lhs?left(body.shape):body.shape,Brake});
        }
    }
    if(!front)return;
    auto head=Details::shieldHead();
    for(bool lhs:{false,true}){
        auto stem=ruledLoft(brakeMount::shieldRows(false,lhs));
        auto screw=(head+Body{stem}).finish();
        for(const auto& site:brakeMount::sites){
            auto point=rolling::origin(a)+V{site.hole.x,0.,site.hole.y};
            auto shape=Body{screw}.Translate(point).shape;
            auto name=std::string("Front splash ")+site.name+" screw";
            items.push_back({name+(lhs?" L":" R"),lhs?left(shape):shape,Brake});
        }
    }
}
void frontDetail(const Details& d){
    using namespace brakeDetail;
    for(double sign:{-1.,1.})for(auto q:crossPins(sign))d.crossPin(q,sign);
    for(bool inner:{false,true})for(double sign:{-1.,1.})
        d.frontFitting(inner?"caliper inboard ":"caliper ",frontPort(inner,sign),frontNormal(sign),sign);
    d.balanceTube();
    d.frontFeed(feedCentre());
    d.frontLine();
    d.frontPads();
}
void rearDetail(const Details& d){
    using namespace brakeDetail;
    for(double sign:{-1.,1.})d.rearGuide(guideCentre(sign),sign);
    d.rearPads();
    d.rearSpring();
    d.rearCup();
    d.parkingLead();
    for(double sign:{-1.,1.})d.parkingScrew(motorEar(sign),sign);
    d.rearBleeder(rearPort(),rearNormal());
    d.rearHose(rearTakeoff(),rearLine());
}
#include "brake_housing_cad.hpp"

template<class AddSet> void modules(const Setup& s,const AddSet& addSet){
    for(auto axle:{s.front,s.rear}){
        Items all;
        mountsFor(all,axle);
        Details details{all,axle};
        if(axle.isFront)frontDetail(details);
        else rearDetail(details);
        for(std::string hand:{"R","L"}){
            Items items;
            for(const auto& part:all)if(part.name.ends_with(" "+hand))items.push_back(part);
            std::string end=axle.isFront?"front":"rear";
            addSet("brakes-"+end+(hand=="R"?"-r.step":"-l.step"),
                   "P2 | estimated "+end+" brake details "+hand,items);
        }
    }
    housingModules(s,addSet);
}
} // namespace brakeCAD
