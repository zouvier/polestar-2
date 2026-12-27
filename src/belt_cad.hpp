#pragma once
#include "belt_bridge.hpp"
#include "belt_post.hpp"
#include "moulded_cad.hpp"
#include <Geom_BezierSurface.hxx>

namespace p2::belt {
struct CadTools : mounts::NativeTools {
    static Body mirrorX(const Body& part){
        gp_Trsf t;
        t.SetMirror(gp_Ax2(gp::Origin(),gp::DX()));
        return part.transformed(t);
    }
    static Body shear(const Body& part,double dx,double dy,V origin){
        // Preserve horizontal sections. A rigid rotation would change
        // the bridge thickness and move the runner off its two pins.
        gp_GTrsf t;
        t.SetValue(1,3,dx);
        t.SetValue(2,3,dy);
        Body r{BRepBuilderAPI_GTransform(part.shape,t,true).Shape()};
        return r.Translate(origin);
    }
    static TopoDS_Face face(const Poly& outline,double z){
        BRepBuilderAPI_MakePolygon wire;
        for(P p:outline)wire.Add({p.x,p.y,z});
        wire.Close();
        return BRepBuilderAPI_MakeFace(wire.Wire()).Face();
    }
    static Body prism(const Poly& outline,double z,double h){
        return {BRepPrimAPI_MakePrism(face(outline,z),gp_Vec(0.,0.,h)).Shape()};
    }
    static Body sectionPrism(const Poly& outline,double lo,double hi){
        return prism(outline,-hi,hi-lo).Rotate(90.);
    }
    static Body cylinder(double h,double r,int n){
        // Six is the actual hexagonal head, including its clocking.
        if(n==6)return prism(ellipse({},{r,r},6),0.,h);
        return NativeTools::cylinder(h,r,n);
    }
    static Body post(P center,double r,double bottom,double top){
        return cylinder(top-bottom,r,44).Translate({center.x,center.y,bottom});
    }
    static Body ovalBox(V center,V size,double r){
        return {Tools::ovalBox(center,size,r).solid};
    }
    static Body sleeve(double lo,double hi,double r,double bore,double begin,double end){
        // A single tilted cylinder cannot seat on both faces. Trim the
        // concentric tube to y = lo + begin*z and y = hi + end*z.
        double a=r+.25;
        if(hi-lo<=a*std::abs(begin-end))throw std::logic_error("Crossing belt seat planes");
        double pad=a*(1.+std::max(std::abs(begin),std::abs(end)));
        auto tube=cylinder(hi-lo+2.*pad,r,52)-cylinder(hi-lo+4.*pad,bore,48).Translate({0.,0.,-pad});
        tube=tube.Rotate(-90.).Translate({0.,lo-pad,0.});
        auto seat=prism({{a,lo-a*begin},{a,hi-a*end},{-a,hi+a*end},{-a,lo+a*begin}},-a,2.*a);
        return Body::combine<BRepAlgoAPI_Common>({tube,seat.Rotate(0.,90.)});
    }
    static Body rolled(Poly outline,double lo,double hi,double r){
        // Keep the authored chord outline. A weighted quadratic sweeps
        // each quarter roll from the inset to the upright tangent,
        // using the same corner bisectors as the portable stamping.
        double area=0.;
        size_t n=outline.size();
        for(size_t i=0;i<n;++i)area+=cross(outline[i],outline[(i+1)%n]);
        if(area<0.)std::reverse(outline.begin(),outline.end());
        r=std::min(r,.49*(hi-lo));
        auto inset=pack_design::chordInset(outline,r);
        pack_design::cad::Shell shell;
        shell.add(face(inset,lo));
        shell.add(face(inset,hi));
        for(size_t i=0;i<n;++i){
            size_t j=(i+1)%n;
            auto a=outline[i],b=outline[j];
            auto edge=BRepBuilderAPI_MakeEdge(gp_Pnt(a.x,a.y,lo+r),gp_Pnt(b.x,b.y,lo+r)).Edge();
            shell.add(BRepPrimAPI_MakePrism(edge,gp_Vec(0.,0.,hi-lo-2.*r)).Shape());
            for(double z:{lo,hi}){
                TColgp_Array2OfPnt poles(1,2,1,3);
                TColStd_Array2OfReal weights(1,2,1,3);
                for(int row:{1,2}){
                    size_t k=row==1?i:j;
                    P p=inset[k],q=outline[k];
                    poles(row,1)={p.x,p.y,z};
                    poles(row,2)={q.x,q.y,z};
                    poles(row,3)={q.x,q.y,z==lo?lo+r:hi-r};
                    weights(row,1)=weights(row,3)=1.;
                    weights(row,2)=std::sqrt(.5);
                }
                shell.add(BRepBuilderAPI_MakeFace(new Geom_BezierSurface(poles,weights),1.e-7).Face());
            }
        }
        return {shell.finish().solid};
    }
};
} // namespace p2::belt
