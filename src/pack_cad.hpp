#pragma once

#include "pack_design.hpp"

#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepFilletAPI_MakeFillet.hxx>
#include <BRepLib.hxx>
#include <BRepLib_CheckCurveOnSurface.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepPrimAPI_MakeRevol.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <BSplCLib.hxx>
#include <GC_MakeArcOfCircle.hxx>
#include <Geom2d_BSplineCurve.hxx>
#include <GeomAPI_Interpolate.hxx>
#include <Geom_BSplineCurve.hxx>
#include <Geom_BSplineSurface.hxx>
#include <Geom_TrimmedCurve.hxx>
#include <Precision.hxx>
#include <TColStd_Array1OfInteger.hxx>
#include <TColStd_Array1OfReal.hxx>
#include <TColStd_Array2OfReal.hxx>
#include <TColStd_HArray1OfReal.hxx>
#include <TColgp_Array1OfPnt2d.hxx>
#include <TColgp_Array2OfPnt.hxx>
#include <TColgp_HArray1OfPnt.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopTools_ListOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Edge.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shell.hxx>
#include <TopoDS_Solid.hxx>
#include <TopoDS_Wire.hxx>
#include <gp.hxx>
#include <gp_Circ.hxx>
#include <gp_Pln.hxx>
#include <gp_Pnt2d.hxx>
#include <gp_Trsf.hxx>
#include <gp_Vec2d.hxx>

// The same case design as addPack(). All geometry stays in installed mm.
// Bends are true arcs in normal section. Their portable counterparts sample
// those arcs and offset each polygon chord, so small differences are expected.
namespace p2::pack_design::cad {
using Shape=TopoDS_Shape;

inline TopoDS_Solid single(const Shape& shape){
    TopExp_Explorer solids(shape,TopAbs_SOLID);
    if(!solids.More())throw std::runtime_error("Case operation produced no solid");
    auto result=TopoDS::Solid(solids.Current());
    solids.Next();
    if(solids.More())throw std::runtime_error("Case operation split a part");
    for(auto kind:{TopAbs_SHELL,TopAbs_FACE,TopAbs_EDGE,TopAbs_VERTEX})
        if(TopExp_Explorer(shape,kind,TopAbs_SOLID).More())
            throw std::runtime_error("Unattached subshape in case operation");
    return result;
}

// Boolean intersections can have good 3D curves but marginal pcurves.
// Tighten only the UV representation. STEP readers may recompute edge
// tolerances from sparse samples, overlooking the actual local peak.
inline void refineTrims(const TopoDS_Solid& s){
    for(TopExp_Explorer it(s,TopAbs_FACE);it.More();it.Next()){
        auto f=TopoDS::Face(it.Current());
        BRepAdaptor_Surface surface(f);
        if(surface.GetType()==GeomAbs_Plane)continue;
        for(TopExp_Explorer e(f,TopAbs_EDGE);e.More();e.Next()){
            auto edge=TopoDS::Edge(e.Current());
            BRepAdaptor_Curve curve(edge);
            if(curve.GetType()!=GeomAbs_BSplineCurve||BRep_Tool::IsClosed(edge,f))continue;
            BRepLib_CheckCurveOnSurface test(edge,f);
            test.Perform();
            if(!test.IsDone()||test.MaxDistance()<.8*Precision::Confusion())continue;
            double a,b;
            auto uv=BRep_Tool::CurveOnSurface(edge,f,a,b);
            auto orig=Handle(Geom2d_BSplineCurve)::DownCast(uv);
            if(orig.IsNull()||orig->IsRational()||orig->IsPeriodic())continue;
            auto fit=Handle(Geom2d_BSplineCurve)::DownCast(orig->Copy());
            fit->Segment(a,b);
            // Split every existing span once. At the new Greville
            // parameters take a tangential correction in the local
            // surface metric. The original space curve stays untouched.
            for(int i=fit->NbKnots();i>1;--i)
                fit->InsertKnot(.5*(fit->Knot(i)+fit->Knot(i-1)),1,1.e-12);
            int n=fit->NbPoles();
            TColgp_Array1OfPnt2d pts(1,n);
            TColStd_Array1OfReal param(1,n);
            TColStd_Array1OfInteger order(1,n);
            order.Init(0);
            BSplCLib::BuildSchoenbergPoints(fit->Degree(),fit->KnotSequence(),param);
            for(int i=1;i<=n;++i){
                auto p=uv->Value(param(i));
                gp_Pnt base;
                gp_Vec u,v;
                surface.D1(p.X(),p.Y(),base,u,v);
                gp_Vec w(base,curve.Value(param(i)));
                double A=u.Dot(u),B=u.Dot(v),C=v.Dot(v),D=u.Dot(w),E=v.Dot(w);
                if(A*C-B*B<=1.e-14*A*C)throw std::runtime_error("Singular case trim");
                pts(i)=p.Translated(gp_Vec2d(C*D-B*E,A*E-B*D)/(A*C-B*B));
            }
            int fail=0;
            BSplCLib::Interpolate(fit->Degree(),fit->KnotSequence(),param,order,pts,fail);
            if(fail)throw std::runtime_error("Case pcurve interpolation failed");
            for(int i=1;i<=n;++i)fit->SetPole(i,pts(i));
            double tolerance=BRep_Tool::Tolerance(edge);
            BRep_Builder().UpdateEdge(edge,fit,f,tolerance);
            BRepLib_CheckCurveOnSurface after(edge,f);
            after.Perform();
            if(!after.IsDone()||after.MaxDistance()>=test.MaxDistance())
                BRep_Builder().UpdateEdge(edge,uv,f,tolerance);
        }
    }
}

struct Part {
    TopoDS_Solid solid;
    template<class Op> Part combine(const Part& other)const{
        Op op;
        op.SetNonDestructive(true);
        TopTools_ListOfShape a,b;
        a.Append(solid);
        b.Append(other.solid);
        op.SetArguments(a);
        op.SetTools(b);
        op.Build();
        if(!op.IsDone()||op.HasErrors())throw std::runtime_error("Case boolean failed");
        return {single(op.Shape())};
    }
    Part operator+(const Part& b)const{return combine<BRepAlgoAPI_Fuse>(b);}
    Part operator-(const Part& b)const{return combine<BRepAlgoAPI_Cut>(b);}
    Part operator^(const Part& b)const{return combine<BRepAlgoAPI_Common>(b);}
    Part transformed(const gp_Trsf& t)const{
        return {single(BRepBuilderAPI_Transform(solid,t,true).Shape())};
    }
};

struct Shell {
    BRepBuilderAPI_Sewing sew{1.e-6};
    void add(const Shape& face){sew.Add(face);}
    Part finish(){
        sew.Perform();
        const auto& shape=sew.SewedShape();
        if(shape.IsNull()||shape.ShapeType()!=TopAbs_SHELL||sew.NbFreeEdges()||
           sew.NbMultipleEdges()||sew.NbDeletedFaces())
            throw std::runtime_error("Case shell did not close");
        auto body=BRepBuilderAPI_MakeSolid(TopoDS::Shell(shape)).Solid();
        if(!BRepLib::OrientClosedSolid(body))throw std::runtime_error("Cannot orient case solid");
        return {body};
    }
};

// Analytic constant-distance parallels. Normals always point to the
// material side of the outer outline, including at a re-entrant bend.
struct Span {
    P a,b,normal,center;
    double turn;
};
inline P rotate2(P v,double a){
    return {v.x*std::cos(a)-v.y*std::sin(a),v.x*std::sin(a)+v.y*std::cos(a)};
}
using Path=std::vector<Span>;
inline Path path(const Outline& plan){
    Path arcs,result;
    corners(plan.corners,plan.radius,[&](P a,P c,P n,double angle){
        P p=a+n*plan.inset;
        if(std::abs(angle)<1.e-8||plan.radius<=std::copysign(1.,angle)*plan.inset)
            throw std::logic_error("Invalid parallel in case section");
        arcs.push_back({p,c+rotate2(p-c,angle),n,c,angle});
    });
    for(size_t i=0;i<arcs.size();++i){
        const auto& a=arcs[i];
        const auto& b=arcs[(i+1)%arcs.size()];
        result.push_back(a);
        result.push_back({a.b,b.a,b.normal,{},0.});
    }
    return result;
}

struct Frame {
    double z,shift=0;
    bool yz=false;
    gp_Pnt operator()(P p)const{
        return yz?gp_Pnt(z,p.x+shift,p.y):gp_Pnt(p.x,p.y,z);
    }
    gp_Dir axis()const{return yz?gp::DX():gp::DZ();}
};
inline TopoDS_Wire wire(const Outline& plan,Frame f){
    BRepBuilderAPI_MakeWire w;
    for(const auto& e:path(plan)){
        if(e.turn==0.){
            w.Add(BRepBuilderAPI_MakeEdge(f(e.a),f(e.b)).Edge());
        }else{
            gp_Ax2 axes(f(e.center),e.turn>0?f.axis():f.axis().Reversed(),
                        gp_Dir(gp_Vec(f(e.center),f(e.a))));
            gp_Circ circle(axes,length(e.a-e.center));
            w.Add(BRepBuilderAPI_MakeEdge(circle,0.,std::abs(e.turn)).Edge());
        }
    }
    return w.Wire();
}
inline TopoDS_Face land(const Outline& outer,double z,const Draws& holes){
    BRepBuilderAPI_MakeFace flat(gp_Pln(gp_Pnt(0,0,z),gp::DZ()),wire(outer,{z}));
    for(const auto& h:holes)flat.Add(TopoDS::Wire(wire(h.edge,{z}).Reversed()));
    return flat.Face();
}

// The generatrix lies in the plane of the local inward normal and +Z.
// Sweep by translation between tangencies and by revolution at each corner.
// This preserves the circular sections over very short changes of heading.
struct Profile {
    P a,b,mid{};
    bool curved=false;
    static Profile arc(P from,P through,P to){return {from,to,through,true};}
};
inline void sweep(Shell& shell,const Outline& plan,const std::vector<Profile>& section){
    for(const auto& span:path(plan)){
        auto point=[&](P v){
            P p=span.a+v.x*span.normal;
            return gp_Pnt(p.x,p.y,v.y);
        };
        for(const auto& curve:section){
            auto a=point(curve.a),b=point(curve.b);
            TopoDS_Edge e=curve.curved?
                BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(a,point(curve.mid),b).Value()).Edge():
                BRepBuilderAPI_MakeEdge(a,b).Edge();
            if(span.turn==0.){
                P v=span.b-span.a;
                shell.add(BRepPrimAPI_MakePrism(e,gp_Vec(v.x,v.y,0.)).Shape());
            }else{
                gp_Ax1 axis({span.center.x,span.center.y,0.},
                            span.turn>0?gp::DZ():gp::DZ().Reversed());
                shell.add(BRepPrimAPI_MakeRevol(e,axis,std::abs(span.turn)).Shape());
            }
        }
    }
}
inline void stamp(Shell& shell,const Outline& plate,double z,const Draws& forms,double back){
    shell.add(land(plate,z-back,forms));
    for(const auto& f:forms){
        auto bend=f.section(z,back);
        auto u=[&](double a){return bend.foot(a)-P{0.,back};};
        auto v=[&](double a){return bend.crest(a)-P{0.,back};};
        const double a=bend.a;
        sweep(shell,f.edge,{Profile::arc(u(0),u(a*.5),u(a)),{u(a),v(a)},
                            Profile::arc(v(a),v(a*.5),v(0))});
        stamp(shell,offset(f.edge,bend.w),bend.level,f.detail,back);
    }
}
inline Part form(const Outline& p,double lo,double hi,double r,const Draws& draws){
    Shell shell;
    Outline edge=offset(p,r);
    stamp(shell,edge,hi,draws,0.);
    stamp(shell,edge,hi,draws,hi-lo);
    double k=r*(1.-std::sqrt(.5));
    sweep(shell,p,{Profile::arc({r,lo},{k,lo+k},{0.,lo+r}),
                   {{0.,lo+r},{0.,hi-r}},
                   Profile::arc({0.,hi-r},{k,hi-k},{r,hi})});
    return shell.finish();
}
inline Part tube(const Tube& section,Slope slope){
    const auto& [profile,a,b]=section;
    Frame f{a,slope.at(a),true};
    auto face=BRepBuilderAPI_MakeFace(gp_Pln({a,0.,0.},f.axis()),wire(profile,f)).Face();
    return {single(BRepPrimAPI_MakePrism(face,gp_Vec(b-a,slope.at(b)-slope.at(a),0.)).Shape())};
}

// The aft arches and small crown pads follow the same XZ ordinates as
// the portable sheets. Each curved side has one interpolated rail and
// one inset rail with chord-length parameters. Paired poles give a
// ruled web and rational quadratic edge rolls without skinning triangles.
using Curve=Handle(Geom_BSplineCurve);
inline Curve rail(const Poly& p,const Poly& stations,size_t begin,size_t count){
    Handle(TColStd_HArray1OfReal) t=new TColStd_HArray1OfReal(1,int(count));
    Handle(TColgp_HArray1OfPnt) pts=new TColgp_HArray1OfPnt(1,int(count));
    for(size_t i=0;i<count;++i){
        P a=p[(begin+i)%p.size()];
        pts->SetValue(int(i)+1,gp_Pnt(a.x,a.y,0.));
        double d=i?t->Value(int(i))+length(stations[(begin+i)%p.size()]-stations[(begin+i-1)%p.size()]):0.;
        t->SetValue(int(i)+1,d);
    }
    double span=t->Value(int(count));
    for(int i=1;i<=int(count);++i)t->SetValue(i,t->Value(i)/span);
    GeomAPI_Interpolate interp(pts,t,false,1.e-8);
    interp.Perform();
    if(!interp.IsDone())throw std::runtime_error("Case arch interpolation failed");
    return interp.Curve();
}
struct Row {Curve rail;double z,weight=1.;};
inline TopoDS_Face band(std::initializer_list<Row> rows){
    const auto& curve=rows.begin()->rail;
    const int n=curve->NbPoles(),m=int(rows.size());
    TColgp_Array2OfPnt poles(1,n,1,m);
    TColStd_Array2OfReal weights(1,n,1,m);
    int j=0;
    for(const auto& row:rows){
        if(row.rail->NbPoles()!=n||row.rail->Degree()!=curve->Degree()||
           row.rail->NbKnots()!=curve->NbKnots())
            throw std::runtime_error("Inconsistent case arch parameterization");
        for(int k=1;k<=curve->NbKnots();++k){
            if(curve->Multiplicity(k)!=row.rail->Multiplicity(k)||
               std::abs(curve->Knot(k)-row.rail->Knot(k))>2.e-12)
                throw std::runtime_error("Mismatched case arch knots");
        }
        ++j;
        for(int i=1;i<=n;i++){
            auto p=row.rail->Pole(i);
            p.SetZ(row.z);
            poles.SetValue(i,j,p);
            weights.SetValue(i,j,row.weight);
        }
    }
    TColStd_Array1OfReal knots(1,2);
    TColStd_Array1OfInteger mults(1,2);
    knots(1)=0.;knots(2)=1.;
    mults(1)=mults(2)=m;
    Handle(Geom_BSplineSurface) s=new Geom_BSplineSurface(poles,weights,
        curve->Knots(),knots,curve->Multiplicities(),mults,curve->Degree(),m-1);
    return BRepBuilderAPI_MakeFace(s,1.e-7).Face();
}
inline Part arch(const Poly& p,bool paired,double lo,double hi,double r){
    if(hi-lo<=2.*r||p.size()<6)throw std::logic_error("Invalid case arch");
    Poly q=chordInset(p,r);
    BRepBuilderAPI_MakeWire bottom,topWire;
    Shell shell;
    auto span=[&](size_t start,size_t count){
        auto edge=rail(p,p,start,count),inset=rail(q,paired?q:p,start,count);
        // The inset may shorten a terminal interval considerably. Match
        // the two knot sequences without changing either curve.
        if(paired){
            edge->InsertKnots(inset->Knots(),inset->Multiplicities(),1.e-12);
            inset->InsertKnots(edge->Knots(),edge->Multiplicities(),1.e-12);
        }
        const double w=std::sqrt(.5);
        shell.add(band({{inset,lo},{edge,lo,w},{edge,lo+r}}));
        shell.add(band({{edge,lo+r},{edge,hi-r}}));
        shell.add(band({{edge,hi-r},{edge,hi,w},{inset,hi}}));
        auto trim=[&](double z){
            auto c=Handle(Geom_BSplineCurve)::DownCast(inset->Translated(gp_Vec(0.,0.,z)));
            return BRepBuilderAPI_MakeEdge(c).Edge();
        };
        bottom.Add(trim(lo));
        topWire.Add(trim(hi));
    };
    size_t n=p.size();
    if(paired){
        span(0,n/2);
        span(n/2-1,2);
        span(n/2,n/2);
    }else{
        // Leave the two short run-outs into the flange straight. The
        // inner cutter extends beyond it and must not bulge at the mouth.
        span(0,2);
        span(1,n-2);
        span(n-2,2);
    }
    span(n-1,2);
    shell.add(BRepBuilderAPI_MakeFace(gp_Pln({0.,0.,lo},gp::DZ()),bottom.Wire()).Face());
    shell.add(BRepBuilderAPI_MakeFace(gp_Pln({0.,0.,hi},gp::DZ()),topWire.Wire()).Face());
    return shell.finish();
}

struct Native {
    using Body=Part;
    static Part rimHead(V base,const Poly& section){
        BRepBuilderAPI_MakePolygon path;
        for(auto p:section)path.Add(gp_Pnt(base.x+p.x,base.y,base.z+p.y));
        path.Close();
        auto face=BRepBuilderAPI_MakeFace(path.Wire()).Face();
        gp_Ax1 axis({base.x,base.y,base.z},gp::DZ());
        return {single(BRepPrimAPI_MakeRevol(face,axis,2.*pi,true).Shape())};
    }
    static Part mirror(const Part& s){
        gp_Trsf t;
        t.SetMirror(gp_Ax2(gp::Origin(),gp::DY()));
        return s.transformed(t);
    }
    static Part turnX(const Part& s){
        gp_Trsf t;
        t.SetRotation(gp::OX(),pi*.5);
        return s.transformed(t);
    }
    static Part sectionPrism(const Outline& p,double lo,double hi){
        auto f=BRepBuilderAPI_MakeFace(gp_Pln({0,0,-hi},gp::DZ()),wire(p,{-hi})).Face();
        return turnX({single(BRepPrimAPI_MakePrism(f,gp_Vec(0,0,hi-lo)).Shape())});
    }
    static Part channel(const Outline& p,double lo,double hi){
        return tube({p,lo,hi},{});
    }
    static Part inclined(const Tube& outer,const std::vector<Tube>& cuts,Slope slope){
        auto s=tube(outer,slope);
        for(const auto& cut:cuts)s=s-tube(cut,slope);
        return s;
    }
    static Part box(V c,V size){
        V a=c-size*.5;
        return {BRepPrimAPI_MakeBox({a.x,a.y,a.z},size.x,size.y,size.z).Solid()};
    }
    static Part ovalBox(V c,V size,double r){
        auto s=box(c,size);
        TopTools_IndexedMapOfShape edges;
        TopExp::MapShapes(s.solid,TopAbs_EDGE,edges);
        BRepFilletAPI_MakeFillet op(s.solid);
        for(int i=1;i<=edges.Extent();++i)op.Add(r,TopoDS::Edge(edges(i)));
        op.Build();
        if(!op.IsDone())throw std::runtime_error("Case strip round failed");
        return {single(op.Shape())};
    }
    static Part die(const Outline& p,double z,double t,const Draw& draw,double base){
        Shell shell;
        stamp(shell,p,z,{draw},t);
        sweep(shell,p,{{{0.,base},{0.,z-t}}});
        shell.add(land(p,base,{}));
        return shell.finish();
    }
    static Part pressing(const Outline& p,double z,double t,const Draws& forms){
        return form(p,z-t,z,edgeRoll(t),forms);
    }
    static Part roundedPlate(const Outline& p,double lo,double hi,double r){
        return form(p,lo,hi,std::min(r,.49*(hi-lo)),{});
    }
    static Part curvedPlate(const Poly& p,bool paired,double lo,double hi,double r){
        return arch(p,paired,lo,hi,r);
    }
    static Part bead(const Outline& p,double z,double width,double h){
        Shell shell;
        double r=beadRadius(width,h);
        std::vector<Profile> walls;
        for(const auto& e:path(rect(0.,z,width,z+h,r))){
            if(e.turn!=0.)walls.push_back(Profile::arc(e.a,e.center+rotate2(e.a-e.center,e.turn*.5),e.b));
            else if(std::abs(e.a.y-e.b.y)>1.e-8)walls.push_back({e.a,e.b});
        }
        sweep(shell,p,walls);
        const Outline a=offset(p,r),b=offset(p,width-r);
        for(double level:{z,z+h}){
            BRepBuilderAPI_MakeFace flat(gp_Pln({0.,0.,level},gp::DZ()),wire(a,{level}));
            flat.Add(TopoDS::Wire(wire(b,{level}).Reversed()));
            shell.add(flat.Face());
        }
        return shell.finish();
    }
    static Part finishTray(const Part& s){return s;}
};
} // namespace p2::pack_design::cad

namespace p2::pack_design {
// The enclosing STEP writer owns product labels, colours and validation.
template<class Items> void appendNative(Items& items){
    Design<cad::Native>::build([&](const std::string& name,Mat mat,const cad::Part& part){
        cad::refineTrims(part.solid);
        items.push_back({name,part.solid,mat});
    });
}
} // namespace p2::pack_design
