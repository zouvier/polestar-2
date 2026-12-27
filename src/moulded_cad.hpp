#pragma once
#include "pack_cad.hpp"
#include <BRepBuilderAPI_GTransform.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>

namespace p2::mounts {
// Use the existing constant-radius exterior corner and rolled-edge tools.
// Ribs may be separate until attached to their common core. Require the
// final result to have exactly one connected solid and no stray topology.
struct NativeBody {
    TopoDS_Shape shape;

    NativeBody transformed(const gp_Trsf& t)const{
        return {BRepBuilderAPI_Transform(shape,t,true).Shape()};
    }
    NativeBody Translate(V p)const{
        gp_Trsf t;
        t.SetTranslation(gp_Vec(p.x,p.y,p.z));
        return transformed(t);
    }
    NativeBody Transform(const manifold::mat3x4& m)const{
        gp_Trsf t;
        t.SetValues(m[0].x,m[1].x,m[2].x,m[3].x,m[0].y,m[1].y,m[2].y,m[3].y,
                    m[0].z,m[1].z,m[2].z,m[3].z);
        return transformed(t);
    }
    NativeBody Rotate(double x,double y=0.,double z=0.)const{
        gp_Trsf a,b,c;
        a.SetRotation(gp::OX(),x*deg);
        b.SetRotation(gp::OY(),y*deg);
        c.SetRotation(gp::OZ(),z*deg);
        return transformed(c*b*a);
    }
    template<class Operation> static NativeBody combine(const std::vector<NativeBody>& parts){
        if(parts.size()<2)throw std::logic_error("Missing moulding features");
        TopTools_ListOfShape args,tools;
        // A tool can be the previous union of separate features, e.g.
        // the ten probe ribs. Give the kernel each solid individually.
        for(size_t i=0;i<parts.size();++i){
            TopExp_Explorer solids(parts[i].shape,TopAbs_SOLID);
            if(!solids.More())throw std::logic_error("Empty moulding tool");
            for(;solids.More();solids.Next())(i?tools:args).Append(solids.Current());
        }
        Operation op;
        op.SetArguments(args);
        op.SetTools(tools);
        op.SetNonDestructive(true);
        op.Build();
        if(!op.IsDone()||op.HasErrors())throw std::runtime_error("Moulding boolean failed");
        return {op.Shape()};
    }
    NativeBody operator-(const NativeBody& cutter)const{
        return combine<BRepAlgoAPI_Cut>({*this,cutter});
    }
    NativeBody operator+(const NativeBody& other)const{
        return combine<BRepAlgoAPI_Fuse>({*this,other});
    }
    TopoDS_Solid finish()const{
        auto result=pack_design::cad::single(shape);
        pack_design::cad::refineTrims(result);
        return result;
    }
};
struct NativeTools {
    using Body=NativeBody;
    using Tools=pack_design::cad::Native;
    static Body plate(double a,double b,double c,double d,double corner,int n,
                      double low,double high,double roll,int=3){
        return {Tools::roundedPlate(pack_design::rect(a,b,c,d,corner,n),low,high,roll).solid};
    }
    static Body turned(const Poly& section,int){return {Tools::rimHead({},section).solid};}
    static Body join(const std::vector<Body>& parts){return Body::combine<BRepAlgoAPI_Fuse>(parts);}
    static Body cylinder(double h,double r,int){return {BRepPrimAPI_MakeCylinder(r,h).Solid()};}
    static Body box(V c,V size){return {Tools::box(c,size).solid};}
    static Body slope(const Body& part,double gradient){
        if(gradient==0.)return part;
        // A shear preserves the pad's vertical thickness. gp_Trsf would
        // orthogonalize this frame and tilt both ends off the carrier.
        gp_GTrsf shear;
        shear.SetValue(3,1,gradient);
        return {BRepBuilderAPI_GTransform(part.shape,shear,true).Shape()};
    }
};
} // namespace p2::mounts
