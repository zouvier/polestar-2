#include "liner_clips.hpp"
#include "chin.hpp"
#include "fascia_retention.hpp"
#include "roof_return.hpp"
#include "screen_drive.hpp"
#include "console.hpp"
#include "console_loom.hpp"
#include "tube_rings.hpp"
#include "display.hpp"
#include "cockpit_frame.hpp"
#include "steering_column.hpp"
#include "rear_retention.hpp"
#include "tail_catch.hpp"
#include "lamp_retention.hpp"
#include "seat_trim.hpp"
#include "belt_cad.hpp"
#include "seat_returns.hpp"
#include "sash_hardware.hpp"
#include "window_lift.hpp"
#include "p2/hinges.hpp"
#include <BRepOffsetAPI_MakePipe.hxx>
#include <GC_MakeArcOfCircle.hxx>
#include "p2/scuttle.hpp"
#include "p2/smartzone.hpp"
#include "optic_details_cad.hpp"
#include "p2/floor.hpp"
#include "p2/rear_wall.hpp"
#include "p2/wheelhouses.hpp"
#include "p2/entry.hpp"
#include "p2/arch_trim.hpp"
#include "p2/inflation.hpp"
#include "aperture.hpp"
#include "p2/rockers.hpp"
#include "p2/sills.hpp"
#include "p2/headlining.hpp"
#include "p2/mirrors.hpp"
#include "p2/pulls.hpp"
#include "p2/model.hpp"
#include "p2/openings.hpp"
#include "parking.hpp"
#include "p2/front_floor.hpp"
#include "shield_fittings.hpp"
#include "front_axle.hpp"
#include "p2/mouldings.hpp"
#include "p2/cooling.hpp"
#include "brake_housing.hpp"
#include "mount_fasteners.hpp"
#include "pickup_leads.hpp"
#include "release_light.hpp"
#include "moulded_cad.hpp"
#include "p2/shocks.hpp"
#include "p2/impact.hpp"
#include "p2/carrier.hpp"
#include "p2/closures.hpp"
#include "p2/wheel.hpp"
#include "p2/rolling.hpp"
#include "p2/seat_tracks.hpp"
#include <TopTools_ListOfShape.hxx>
#include "p2/surface.hpp"
#include "pack_cad.hpp"
#include "gate_hardware.hpp"
#include "hood_hardware.hpp"
#include "bonnet_catch.hpp"
#include "footwell.hpp"
#include "p2/pack_modules.hpp"
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepClass_FaceClassifier.hxx>
#include <BRepClass3d_SolidClassifier.hxx>
#include <BRepGProp.hxx>
#include <BRepLib.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepPrimAPI_MakeRevol.hxx>
#include <BRep_Tool.hxx>
#include <BRep_TEdge.hxx>
#include <BRep_TFace.hxx>
#include <BRep_TVertex.hxx>
#include <Bnd_Box.hxx>
#include <GC_MakeArcOfCircle.hxx>
#include <GProp_GProps.hxx>
#include <Geom2dAPI_Interpolate.hxx>
#include <Geom2d_BSplineCurve.hxx>
#include <Geom2d_BezierCurve.hxx>
#include <Geom2d_Circle.hxx>
#include <Geom2d_Ellipse.hxx>
#include <Geom2d_Line.hxx>
#include <Geom2d_TrimmedCurve.hxx>
#include <GeomAPI_PointsToBSplineSurface.hxx>
#include <Geom_BSplineCurve.hxx>
#include <Geom_BSplineSurface.hxx>
#include <Geom_BezierCurve.hxx>
#include <Geom_BezierSurface.hxx>
#include <Geom_Circle.hxx>
#include <Geom_ConicalSurface.hxx>
#include <Geom_CylindricalSurface.hxx>
#include <Geom_Ellipse.hxx>
#include <Geom_Line.hxx>
#include <Geom_Plane.hxx>
#include <Geom_RectangularTrimmedSurface.hxx>
#include <Geom_SphericalSurface.hxx>
#include <Geom_SurfaceOfRevolution.hxx>
#include <Geom_ToroidalSurface.hxx>
#include <Geom_TrimmedCurve.hxx>
#include <Interface_Static.hxx>
#include <Quantity_Color.hxx>
#include <STEPCAFControl_Writer.hxx>
#include <STEPControl_Reader.hxx>
#include <StepBasic_Product.hxx>
#include <StepData_StepModel.hxx>
#include <TCollection_HAsciiString.hxx>
#include <TColStd_HArray1OfReal.hxx>
#include <TColgp_HArray1OfPnt2d.hxx>
#include <TDataStd_Name.hxx>
#include <TDocStd_Document.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Shell.hxx>
#include <TopoDS_Solid.hxx>
#include <TopoDS_Wire.hxx>
#include <XCAFApp_Application.hxx>
#include <XCAFDoc_ColorTool.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>
#include <OSD_ThreadPool.hxx>
#include <TopoDS_Iterator.hxx>
#include <algorithm>
#include <exception>
#include <iterator>
#include <limits>
#include <typeinfo>
#include <unordered_map>
#include <functional>
#include <set>
#include <gp_Circ.hxx>
#include <gp_Trsf.hxx>
#include <iostream>
#include <stdexcept>

namespace p2 {
namespace {
using Shape=TopoDS_Shape;
using Point=gp_Pnt;
Point pt(V v){return {v.x,v.y,v.z};}
void valid(const Shape& s,const std::string& label) {
    if(s.IsNull()||!BRepCheck_Analyzer(s).IsValid())throw std::runtime_error("Invalid CAD shape: "+label);
}
// Bound the work within one STEP operation, including the calling thread.
// Each job writes only its own slot. Consume results and errors in source
// order. Keep XCAF, STEP transfer, assembly traversal and summation serial.
template<class Work> void cadParts(size_t count,const Work& work){
    if(count<2||count>size_t(std::numeric_limits<int>::max())){
        for(size_t i=0;i<count;++i)work(i);
        return;
    }
    std::vector<std::exception_ptr> failures(count);
    auto& pool=*OSD_ThreadPool::DefaultPool();
    OSD_ThreadPool::Launcher jobs(pool,std::min({4,int(count),pool.NbDefaultThreadsToLaunch()}));
    jobs.Perform(0,int(count),[&](int,int i){
        try{work(size_t(i));}
        catch(...){failures[i]=std::current_exception();}
    });
    for(const auto& failure:failures)if(failure)std::rethrow_exception(failure);
}
// Claims last for one batch only. A transform can hide a shared basis curve
// behind a distinct trim. Check the stored handles, including both seam paths.
// Unknown or opaque geometry runs alone via cadShapes' existing fallback.
struct ShapeOwners {
    std::unordered_map<const void*,size_t> owners;
    static constexpr size_t maxHandles=262144;
    bool own(const Standard_Transient* p,size_t job){
        return p&&owners.size()<maxHandles&&owners.try_emplace(p,job).first->second==job;
    }
    bool location(const TopLoc_Location& loc,size_t job){
        auto part=&loc;
        for(int depth=0;!part->IsIdentity();++depth,part=&part->NextLocation())
            if(depth>=32||!own(part->FirstDatum().get(),job))return false;
        return true;
    }
    bool geometry(const Standard_Transient* g,size_t job,int depth=0){
        if(!g||depth>=8||owners.size()>=maxHandles)return false;
        auto [it,inserted]=owners.try_emplace(g,job);
        if(!inserted)return it->second==job;
        const auto& type=typeid(*g);
        if(type==typeid(Geom2d_TrimmedCurve))
            return geometry(static_cast<const Geom2d_TrimmedCurve*>(g)->BasisCurve().get(),job,depth+1);
        if(type==typeid(Geom_TrimmedCurve))
            return geometry(static_cast<const Geom_TrimmedCurve*>(g)->BasisCurve().get(),job,depth+1);
        if(type==typeid(Geom_RectangularTrimmedSurface))
            return geometry(static_cast<const Geom_RectangularTrimmedSurface*>(g)->BasisSurface().get(),job,depth+1);
        // Exact types only. Offsets and sweeps can hold private evaluators.
        return type==typeid(Geom2d_Line)||type==typeid(Geom_Line)||type==typeid(Geom_Plane)||
               type==typeid(Geom2d_Circle)||type==typeid(Geom_Circle)||type==typeid(Geom_CylindricalSurface)||
               type==typeid(Geom2d_BSplineCurve)||type==typeid(Geom_BSplineCurve)||type==typeid(Geom_BSplineSurface)||
               type==typeid(Geom2d_BezierCurve)||type==typeid(Geom_BezierCurve)||type==typeid(Geom_BezierSurface)||
               type==typeid(Geom2d_Ellipse)||type==typeid(Geom_Ellipse)||type==typeid(Geom_ConicalSurface)||
               type==typeid(Geom_SphericalSurface)||type==typeid(Geom_ToroidalSurface);
    }
    bool claim(const Shape& shape,size_t job,int depth=0){
        if(shape.IsNull()||depth>=32||owners.size()>=maxHandles||!location(shape.Location(),job))return false;
        auto [it,inserted]=owners.try_emplace(shape.TShape().get(),job);
        if(!inserted)return it->second==job;
        if(shape.ShapeType()==TopAbs_FACE){
            auto face=Handle(BRep_TFace)::DownCast(shape.TShape());
            if(face.IsNull()||face->NbTriangulations()||!location(face->Location(),job)||
               !geometry(face->Surface().get(),job))return false;
        }else if(shape.ShapeType()==TopAbs_EDGE){
            auto edge=Handle(BRep_TEdge)::DownCast(shape.TShape());
            if(edge.IsNull())return false;
            for(const auto& rep:edge->Curves()){
                if(!own(rep.get(),job)||!location(rep->Location(),job))return false;
                if(rep->IsCurve3D()){
                    if(!geometry(rep->Curve3D().get(),job))return false;
                }else if(rep->IsCurveOnSurface()){
                    if(!geometry(rep->Surface().get(),job)||!geometry(rep->PCurve().get(),job))return false;
                    if(rep->IsCurveOnClosedSurface()&&!geometry(rep->PCurve2().get(),job))return false;
                }else if(!rep->IsRegularity())return false;
                if(rep->IsRegularity()&&(!geometry(rep->Surface().get(),job)||
                   !geometry(rep->Surface2().get(),job)||!location(rep->Location2(),job)))return false;
            }
        }else if(shape.ShapeType()==TopAbs_VERTEX){
            auto vertex=Handle(BRep_TVertex)::DownCast(shape.TShape());
            if(vertex.IsNull()||!vertex->Points().IsEmpty())return false;
        }
        for(TopoDS_Iterator child(shape,false,false);child.More();child.Next())
            if(!claim(child.Value(),job,depth+1))return false;
        return true;
    }
};
template<class ShapeAt,class Work> void cadShapes(size_t count,const ShapeAt& shapeAt,const Work& work){
    for(size_t first=0;first<count;){
        ShapeOwners batch;
        size_t end=first;
        // Bound scratch space independently of the total product count.
        while(end<count&&end-first<128&&batch.claim(shapeAt(end),end))++end;
        if(end==first){work(first++);continue;}
        cadParts(end-first,[&](size_t i){work(first+i);});
        first=end;
    }
}
using FaceFinish=std::function<Mat(const TopoDS_Face&)>;
struct Item {
    std::string name;
    Shape shape;
    Mat mat;
    FaceFinish faceFinish{};
};
using Items=std::vector<Item>;
// Inputs are numerical recipes. Each job constructs its own topology,
// including any companion parts. Preserve the original product order.
template<class Build> void buildParts(Items& items,size_t count,const Build& build){
    std::vector<Items> groups(count);
    cadParts(count,[&](size_t i){build(i,groups[i]);});
    for(auto& group:groups)
        items.insert(items.end(),std::make_move_iterator(group.begin()),std::make_move_iterator(group.end()));
}
void writeAssembly(const fs::path& file,const std::string& name,const Items& parts) {
    cadShapes(parts.size(),[&](size_t i){return parts[i].shape;},
              [&](size_t i){valid(parts[i].shape,parts[i].name);});
    Handle(TDocStd_Document) doc;
    auto app=XCAFApp_Application::GetApplication();
    app->NewDocument("MDTV-XCAF",doc);
    auto st=XCAFDoc_DocumentTool::ShapeTool(doc->Main());
    auto ct=XCAFDoc_DocumentTool::ColorTool(doc->Main());
    auto assembly=st->NewShape();
    TDataStd_Name::Set(assembly,name.c_str());
    for(auto& i:parts){
        auto label=st->AddShape(i.shape,false);
        TDataStd_Name::Set(label,i.name.c_str());
        Quantity_Color col;
        Quantity_Color::ColorFromHex(finish(i.mat).hex.c_str(),col);
        ct->SetColor(label,col,XCAFDoc_ColorGen);
        if(i.faceFinish)for(TopExp_Explorer it(i.shape,TopAbs_FACE);it.More();it.Next()){
            const auto& face=TopoDS::Face(it.Current());
            auto mat=i.faceFinish(face);
            if(mat==i.mat)continue;
            auto sub=st->AddSubShape(label,face);
            if(sub.IsNull())throw std::runtime_error("Cannot colour face on "+i.name);
            Quantity_Color accent;
            Quantity_Color::ColorFromHex(finish(mat).hex.c_str(),accent);
            ct->SetColor(sub,accent,XCAFDoc_ColorSurf);
        }
        auto instance=st->AddComponent(assembly,label,TopLoc_Location());
        TDataStd_Name::Set(instance,i.name.c_str());
    }
    st->UpdateAssemblies();
    STEPCAFControl_Writer writer;
    Interface_Static::SetCVal("write.step.schema","AP214IS");
    Interface_Static::SetCVal("write.step.unit","MM");
    Interface_Static::SetIVal("write.surfacecurve.mode",1);
    writer.SetNameMode(true);writer.SetColorMode(true);
    if(!writer.Transfer(doc,STEPControl_AsIs)||writer.Write(file.string().c_str())!=IFSelect_RetDone)
        throw std::runtime_error("STEP export failed for "+file.string());
    app->Close(doc);
}
Shape surface(const Patch& p) {
    int m=p.spansU()+3,n=p.spansV()+3;
    TColgp_Array2OfPnt poles(1,m,1,n);
    for(int i=0;i<m;++i)for(int j=0;j<n;++j)poles.SetValue(i+1,j+1,pt(p.poles[i][j]));
    TColStd_Array1OfReal u(1,m-2),v(1,n-2);
    TColStd_Array1OfInteger mu(1,m-2),mv(1,n-2);
    for(int i=1;i<=m-2;++i){u.SetValue(i,i-1);mu.SetValue(i,i==1||i==m-2?4:1);}
    for(int j=1;j<=n-2;++j){v.SetValue(j,j-1);mv.SetValue(j,j==1||j==n-2?4:1);}
    Handle(Geom_BSplineSurface) bs=new Geom_BSplineSurface(poles,u,v,mu,mv,3,3);
    auto face=BRepBuilderAPI_MakeFace(bs,1.e-7).Face();
    if(p.flip)face.Reverse();
    return face;
}
Shape closeSolid(BRepBuilderAPI_Sewing& sew) {
    sew.Perform();
    auto shape=sew.SewedShape();
    if(shape.ShapeType()!=TopAbs_SHELL||sew.NbFreeEdges()!=0||sew.NbMultipleEdges()!=0)
        throw std::runtime_error("Unclosed patch network");
    TopoDS_Solid body=BRepBuilderAPI_MakeSolid(TopoDS::Shell(shape)).Solid();
    if(!BRepLib::OrientClosedSolid(body))throw std::runtime_error("Could not orient CAD solid");
    valid(body,"sewn patches");
    return body;
}
Shape stitch(const std::vector<Patch>& patches) {
    BRepBuilderAPI_Sewing sew(1.e-6);
    for(auto& patch:patches)sew.Add(surface(patch));
    return closeSolid(sew);
}
Shape mouldedShape(const Moulding& panel){
    auto wall=stitch(panel.wall.faces);
    if(panel.ribs.empty())return wall;
    TopTools_ListOfShape args,tools;
    args.Append(wall);
    for(const auto& rib:panel.ribs)tools.Append(stitch(rib.faces));
    BRepAlgoAPI_Fuse op;
    op.SetArguments(args);op.SetTools(tools);
    op.SetNonDestructive(true);
    op.Build();
    if(!op.IsDone()||op.HasErrors())throw std::runtime_error("CAD rib join failed on "+panel.wall.name);
    TopExp_Explorer solids(op.Shape(),TopAbs_SOLID);
    if(!solids.More())throw std::runtime_error("Missing wall on "+panel.wall.name);
    auto result=solids.Current();
    solids.Next();
    if(solids.More())throw std::runtime_error("Separated rib on "+panel.wall.name);
    valid(result,panel.wall.name);
    return result;
}
Shape cut(const Shape& s,const Shape& tool){
    BRepAlgoAPI_Cut op(s,tool);
    if(!op.IsDone()||op.HasErrors())throw std::runtime_error("CAD difference failed");
    return op.Shape();
}

Shape project(const openings::Plane& f,const Poly& loop,double a=-25.,double b=25.){
    BRepBuilderAPI_MakePolygon border;
    for(auto p:loop)border.Add(pt(f.at(p,a)));
    border.Close();
    auto step=f.normal*(b-a);
    return BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(border.Wire()).Face(),
                                gp_Vec(step.x,step.y,step.z)).Shape();
}
// Use the design planes for both exchange formats. Retain the actual
// compound-curved outer and inner faces of the host in each small cover.
void detailHost(Item host,Items& items){
    if(host.name=="Sensor cover"){
        auto points=smart::cameraRelief();
        BRepBuilderAPI_Sewing join(1.e-7);
        auto facet=[&](std::initializer_list<int> vertices){
            BRepBuilderAPI_MakePolygon path;
            for(auto k:vertices)path.Add(pt(points.at(k)));
            path.Close();
            join.Add(BRepBuilderAPI_MakeFace(path.Wire()).Face());
        };
        facet({0,3,2,1});facet({0,1,5,4});facet({1,2,5});
        facet({2,3,4,5});facet({3,0,4});
        host.shape=cut(host.shape,closeSolid(join));
    }
    auto returns=rockers::returns(host.name);
    aftTrim::returns(host.name,returns);
    pod::returns(host.name,returns);
    nose::chinProfile(host.name,returns,false);
    fascia::returns(host.name,returns);
    foredeck::bosses(host.name,returns);
    posts::strikerReturn(host.name,returns);
    gate::returns(host.name,returns);
    for(auto& t:sash::tabs(host.name))returns.push_back(std::move(t));
    for(auto& tab:smart::hooks(host.name))returns.push_back(std::move(tab));
    if(!returns.empty()){
        TopTools_ListOfShape args,tools;
        args.Append(host.shape);
        for(const auto& r:returns)tools.Append(project(r.frame,r.loop,r.start,r.end));
        BRepAlgoAPI_Fuse op;
        op.SetArguments(args);op.SetTools(tools);
        op.SetNonDestructive(true);op.Build();
        if(!op.IsDone()||op.HasErrors())throw std::runtime_error("Invalid moulding returns on "+host.name);
        host.shape=op.Shape();
        valid(host.shape,host.name);
    }
    for(auto& c:openings::lids(host.name)){
        BRepAlgoAPI_Common recover(host.shape,project(c.frame,c.outline));
        if(!recover.IsDone()||recover.HasErrors())throw std::runtime_error("Cannot trim "+c.title);
        Shape panel=recover.Shape();
        if(!c.returns.empty()){
            TopTools_ListOfShape args,tools;
            args.Append(panel);
            for(auto& r:c.returns)tools.Append(project(c.frame,r.loop,r.lo,r.hi));
            BRepAlgoAPI_Fuse ribs;
            ribs.SetArguments(args);ribs.SetTools(tools);
            ribs.SetNonDestructive(true);ribs.Build();
            if(!ribs.IsDone()||ribs.HasErrors())throw std::runtime_error("Cannot construct "+c.title);
            panel=ribs.Shape();
        }
        valid(panel,c.title);
        items.push_back({c.title,panel,host.mat});
        host.shape=cut(host.shape,project(c.frame,c.aperture));
    }
    for(auto& sensor:openings::locations(host.name)){
        auto n=sensor.frame.normal;
        gp_Ax2 axis(pt(sensor.frame.origin-n*32.),gp_Dir(n.x,n.y,n.z));
        host.shape=cut(host.shape,BRepPrimAPI_MakeCylinder(axis,openings::sensorRadius,64.).Shape());
    }
    TopTools_ListOfShape cutters;
    for(auto& h:openings::holes(host.name)){
        gp_Ax2 axis(pt(h.origin-h.axis*h.halfLength),gp_Dir(h.axis.x,h.axis.y,h.axis.z));
        cutters.Append(BRepPrimAPI_MakeCylinder(axis,h.radius,2.*h.halfLength).Shape());
    }
    for(auto& s:openings::slots(host.name))
        cutters.Append(project(s.frame,s.loop,s.start,s.end));
    if(!cutters.IsEmpty()){
        BRepAlgoAPI_Cut press;
        TopTools_ListOfShape args;
        args.Append(host.shape);
        press.SetArguments(args);press.SetTools(cutters);
        press.SetNonDestructive(true);press.Build();
        if(!press.IsDone()||press.HasErrors())throw std::runtime_error("CAD piercing failed on "+host.name);
        host.shape=press.Shape();
        valid(host.shape,host.name);
    }
    items.push_back(std::move(host));
}

Shape left(const Shape& sh){
    gp_Trsf mirror;mirror.SetMirror(gp_Ax2(Point(0,0,0),gp_Dir(0,1,0)));
    return BRepBuilderAPI_Transform(sh,mirror,true).Shape();
}
// Linear B-spline spans follow the actual folded transitions, including
// both sides of the pinchweld and both walls of the split rubber bulb.
// STEP can carry a long strip with all its sections on the same surface.
// Keep sharp bends at knot lines. The GLB cuts each ruled cell diagonally.
Shape ruledPatch(const Bands& rows){
    int m=int(rows.size()),n=int(rows.front().size());
    TColgp_Array2OfPnt poles(1,m,1,n);
    for(int i=0;i<m;++i)for(int j=0;j<n;++j)poles.SetValue(i+1,j+1,pt(rows[i][j]));
    TColStd_Array1OfReal u(1,m),v(1,n);
    TColStd_Array1OfInteger mu(1,m),mv(1,n);
    for(int i=1;i<=m;++i){u.SetValue(i,i-1);mu.SetValue(i,i==1||i==m?2:1);}
    for(int j=1;j<=n;++j){v.SetValue(j,j-1);mv.SetValue(j,j==1||j==n?2:1);}
    Handle(Geom_BSplineSurface) bs=new Geom_BSplineSurface(poles,u,v,mu,mv,1,1);
    return BRepBuilderAPI_MakeFace(bs,1.e-7).Face();
}
Shape ruledLoft(const Bands& rows){
    // One ruled face per profile edge. End caps preserve the two actual
    // planar sections, including concave returns.
    BRepBuilderAPI_Sewing sew(1.e-6);
    size_t count=rows.front().size();
    for(size_t j=0;j<count;++j){
        Bands span;
        for(auto& row:rows)span.push_back({row[j],row[(j+1)%count]});
        sew.Add(ruledPatch(span));
    }
    for(auto edge:{&rows.front(),&rows.back()}){
        BRepBuilderAPI_MakePolygon wire;
        for(auto p:*edge)wire.Add(pt(p));
        wire.Close();
        sew.Add(BRepBuilderAPI_MakeFace(wire.Wire()).Face());
    }
    return closeSolid(sew);
}
Shape wiperStrip(const wipe::Strip& strip){
    auto body=ruledLoft(strip.rows);
    for(auto [p,d,r]:strip.holes){
        gp_Ax2 axis(pt(p-d*12.),gp_Dir(d.x,d.y,d.z));
        body=cut(body,BRepPrimAPI_MakeCylinder(axis,r,24.).Shape());
    }
    return body;
}
Shape apertureBody(const aperture::Form& p){
    BRepBuilderAPI_Sewing sew(1.e-6);
    const int count=int(p.rows.size()),width=int(p.rows.front().size());
    int length=count-(p.closed?0:1),pieces=p.closed?4:1;
    for(int k=0;k<pieces;++k)for(int j=0;j<width;++j){
        Bands patch;
        for(int i=k*length/pieces;i<=(k+1)*length/pieces;++i){
            const auto& row=p.rows[i%count];
            patch.push_back({row[j],row[(j+1)%width]});
        }
        sew.Add(ruledPatch(patch));
    }
    if(!p.closed)for(int i:{0,count-1}){
        auto& e=p.rows[i];
        for(int j=0;j+1<width/2;++j)
            sew.Add(ruledPatch({{e[j],e[j+1]},{e[width-1-j],e[width-2-j]}}));
    }
    return closeSolid(sew);
}
Items apertureSet(){
    Items pieces;
    for(auto& p:aperture::rightSide()){
        try{
            auto sh=apertureBody(p);
            pieces.push_back({p.name+" R",sh,p.material});
            pieces.push_back({p.name+" L",left(sh),p.material});
        }catch(const std::exception& e){throw std::runtime_error(p.name+" | "+e.what());}
    }
    return pieces;
}
Shape arch(double x,double radius){
    double z=Car::centerZ;
    Point a(x-radius,570,-100),b(x-radius,570,z),c(x+radius,570,z),d(x+radius,570,-100);
    auto arc=GC_MakeArcOfCircle(b,Point(x,570,z+radius),c).Value();
    BRepBuilderAPI_MakeWire path;
    path.Add(BRepBuilderAPI_MakeEdge(a,b));
    path.Add(BRepBuilderAPI_MakeEdge(arc));
    path.Add(BRepBuilderAPI_MakeEdge(c,d));
    path.Add(BRepBuilderAPI_MakeEdge(d,a));
    return BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(path.Wire()).Face(),gp_Vec(0,680,0));
}
Shape cadBody(const Skin& skin){
    auto body=stitch(skin.patches);
    for(double x:{Car::front,Car::rear}){
        auto pocket=arch(x,Car::opening(x));
        body=cut(body,pocket);body=cut(body,left(pocket));
    }
    valid(body,"body after cutting");
    return body;
}
Shape revolve(double x,double y,double z,const Poly& rz){
    BRepBuilderAPI_MakePolygon path;
    for(auto p:rz)path.Add(Point(x+p.x,y+p.y,z));
    path.Close();
    auto face=BRepBuilderAPI_MakeFace(path.Wire()).Face();
    return BRepPrimAPI_MakeRevol(face,gp_Ax1(Point(x,y,z),gp_Dir(0,1,0)),2*pi,true).Shape();
}
void airExtractors(Items& items){
    for(const auto& q:housing::vents()){
        auto part=project(q.frame,q.border,q.start,q.end);
        if(!q.slots.empty()){
            TopTools_ListOfShape args,tools;
            args.Append(part);
            for(const auto& opening:q.slots)tools.Append(project(q.frame,opening,q.start-1.,q.end+1.));
            BRepAlgoAPI_Cut pierce;
            pierce.SetArguments(args);pierce.SetTools(tools);
            pierce.SetNonDestructive(true);pierce.Build();
            if(pierce.HasErrors()||!pierce.IsDone())throw std::runtime_error("Pressure vent "+q.name);
            part=pierce.Shape();
        }
        valid(part,q.name);
        items.push_back({q.name,part,q.color});
    }
}
void closingPanel(Items& items){
    for(auto& panel:rear::wall())detailHost({panel.name,stitch(panel.faces),Paint},items);
    for(const auto& p:rear::plates())
        detailHost({p.name,project(p.datum,p.perimeter,p.start,p.end),p.color},items);
    for(const auto& a:rear::turnedParts()){
        auto part=revolve(0.,0.,0.,a.profile);
        gp_Trsf t;
        t.SetValues(0,1,0,a.seat.x,-1,0,0,a.seat.y,0,0,1,a.seat.z);
        items.push_back({a.name,BRepBuilderAPI_Transform(part,t,true).Shape(),a.color});
    }
}
void sensorHardware(Items& optics){
    for(const auto& h:smart::hardware()){
        auto part=revolve(0.,0.,0.,h.profile);
        auto& f=h.axis;
        gp_Trsf placement;
        placement.SetValues(f.u.x,f.normal.x,-f.v.x,f.origin.x,
                            f.u.y,f.normal.y,-f.v.y,f.origin.y,
                            f.u.z,f.normal.z,-f.v.z,f.origin.z);
        part=BRepBuilderAPI_Transform(part,placement,true).Shape();
        if(h.drive)part=cut(part,project(f,smart::bit(),h.drive,h.drive+4.));
        valid(part,h.name);
        optics.push_back({h.name,part,h.finish});
    }
}
Shape prismXZ(const Poly& outline,double y0,double y1) {
    BRepBuilderAPI_MakePolygon path;
    for(auto p:outline)path.Add(Point(p.x,y0,p.y));
    path.Close();
    return BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(path.Wire()).Face(),gp_Vec(0,y1-y0,0));
}
// Evaluate each batch in a single BOP. Cutting the vent/disc sketches one
// primitive at a time causes sewing errors and a much slower export.
Shape profileShape(V origin,const profile::Recipe& spec,Shape base={}){
    auto feature=[&](const profile::Feature& f){
        if(f.kind==profile::Feature::Turning)
            return revolve(origin.x+f.center.x,origin.y,origin.z+f.center.y,f.outline);
        Poly outline;
        for(auto p:f.outline)outline.push_back(p+P{origin.x,origin.z});
        return prismXZ(outline,origin.y+f.in,origin.y+f.out);
    };
    auto batch=[&](auto& op,const std::vector<profile::Feature>& features){
        TopTools_ListOfShape args,tools;
        for(auto& f:features){
            if(base.IsNull())base=feature(f);
            else tools.Append(feature(f));
        }
        if(tools.IsEmpty())return;
        args.Append(base);
        op.SetArguments(args);op.SetTools(tools);
        op.SetNonDestructive(true);
        op.Build();
        if(!op.IsDone()||op.HasErrors())throw std::runtime_error("Profile boolean failed");
        base=op.Shape();
    };
    BRepAlgoAPI_Fuse fuse;
    BRepAlgoAPI_Cut carve;
    batch(fuse,spec.add);
    batch(carve,spec.cut);
    TopExp_Explorer solids(base,TopAbs_SOLID);
    if(!solids.More())throw std::runtime_error("Missing profile solid");
    auto result=solids.Current();
    solids.Next();
    if(solids.More())throw std::runtime_error("Disconnected profile solid");
    valid(result,"profile part");
    return result;
}
// Independent removable hardware. Build each right-hand solid locally,
// then apply its installed frame and mirror the result across vehicle Y.
Shape installed(const Shape& body,V x,V y,V z,V p){
    gp_Trsf frame;
    frame.SetValues(x.x,y.x,z.x,p.x,x.y,y.y,z.y,p.y,x.z,y.z,z.z,p.z);
    return BRepBuilderAPI_Transform(body,frame,true).Shape();
}
void matched(Items& out,const std::string& name,const Shape& right,Mat material){
    out.push_back({name+" R",right,material});
    out.push_back({name+" L",left(right),material});
}
Shape recessed(const mounts::Turning& part){
    // profileShape uses XZ across a Y axis. Return to the XY sketch and
    // axial Z before applying the feature's frame, including its clocking.
    profile::Recipe r;
    r.turn(part.section);
    r.cut.push_back({profile::Feature::Extrusion,part.drive,{},part.start,part.start+part.depth});
    return installed(profileShape({},r),{1.,0.,0.},{0.,0.,1.},{0.,1.,0.},{});
}
Items fanFasteners(){
    using namespace cooling;
    auto screw=recessed({tabSection(),ellipse({},{driveRadius,driveRadius},driveSides),
                         driveStart,driveEnd-driveStart});
    Items result;
    for(auto tab:tabs)
        matched(result,tab.name(),installed(screw,{0.,0.,-1.},{0.,1.,0.},{1.,0.,0.},tab.seat()),Graphite);
    return result;
}
Items pullFasteners(){
    Items result;
    auto pilot=recessed(pulls::pilotProfile());
    for(bool front:{true,false}){
        auto f=pulls::seat(front);
        for(auto p:pulls::ears)
            matched(result,pulls::earName(front,p),
                    installed(pilot,f.u,f.v,f.normal,f.at(p,pulls::earDepth)),Graphite);
    }
    // Preserve the bend tangencies, bead and rounded corners at all 21
    // stations. Reflect in local V before mirroring the installed door.
    for(bool pivot:{true,false}){
        auto clip=ruledLoft(pulls::retainerSections(pivot));
        for(bool front:{true,false}){
            auto f=pulls::seat(front);
            for(bool top:{true,false})
                matched(result,pulls::retainerName(front,top,pivot),
                        installed(clip,f.u,top?f.v:-f.v,f.normal,f.origin),Graphite);
        }
    }
    return result;
}
struct PlugTools : mounts::NativeTools {
    static Body tongue(const Poly& side){
        return {Tools::roundedPlate(pack_design::fillet(side,.18),-2.18,2.18,.12).solid};
    }
};
Items pickupHardware(const Setup& setup){
    Items result;
    Items plugs;
    auto screw=recessed(pickup::screwProfile());
    for(auto axle:{setup.front,setup.rear}){
        pickup::Seat seat{axle};
        double c=std::cos(seat.angle()*deg),s=std::sin(seat.angle()*deg);
        V x{c,0.,-s},y{0.,1.,0.},z{s,0.,c};
        auto place=[&](const Shape& shape,V local){
            V p=seat.offset()+local;
            return installed(shape,x,y,z,seat.origin()+x*p.x+y*p.y+z*p.z);
        };
        auto probe=pickup::sensorBody<mounts::NativeTools>(seat).finish();
        // A valid one-solid result can still have lost the ten separate
        // ribs during a multi-tool fuse. Test alternating land and relief
        // just outside the plain shoulder before placing either hand.
        BRepClass3d_SolidClassifier check(probe);
        for(int i=0;i<20;++i){
            P p=polar(4.6,pi*i/10.);
            check.Perform({p.x,p.y,7.},1.e-6);
            if(check.State()!=(i%2?TopAbs_OUT:TopAbs_IN))
                throw std::runtime_error("Incorrect pickup shoulder section");
        }
        // The relieved lower entries must clear the head while the roots
        // and upper bridge remain. A solid without the cuts also validates.
        auto expect=[&](double x,double y,double z,TopAbs_State state){
            check.Perform({x,y,z},1.e-6);
            if(check.State()!=state)throw std::runtime_error("Incorrect pickup guide section");
        };
        for(double sign:{-1.,1.}){
            expect(sign*3.4,-8.30,16.,TopAbs_OUT);
            expect(sign*3.4,-6.42,16.,TopAbs_IN);
            expect(sign*3.4,-8.30,22.,TopAbs_IN);
        }
        expect(0.,-8.56,22.,TopAbs_IN);
        matched(result,seat.prefix()+"sensor",place(probe,{}),Sensor);
        matched(result,seat.prefix()+"sensor screw",place(screw,pickup::screwSeat()),Chrome);

        // The same installed frame, keeper and jacket stations as the mesh.
        auto housing=pickup::lead::Plug<PlugTools>::housing(axle.isFront);
        auto rings=pickup::lead::jacket({axle.isFront});
        // Keep the straight neck prismatic where it intersects the shell.
        // The remaining ruled spans share the second ring as their cap.
        BRepBuilderAPI_MakePolygon neck;
        for(auto p:rings.front())neck.Add(pt(p));
        neck.Close();
        gp_Vec axis(pt(rings[0][0]),pt(rings[1][0]));
        auto cap=BRepBuilderAPI_MakeFace(neck.Wire()).Face();
        mounts::NativeBody root{BRepPrimAPI_MakePrism(cap,axis).Shape()};
        rings.erase(rings.begin());
        mounts::NativeBody boot{ruledLoft(rings)};
        auto plug=(housing+root+boot).finish();
        // Reject a lost hook, sealed recess or missing cut end even when
        // the remainder is a valid solid.
        BRepClass3d_SolidClassifier mate(plug);
        auto section=[&](V p,TopAbs_State state){
            mate.Perform(pt(p),1.e-6);
            if(mate.State()!=state)throw std::runtime_error("Incorrect wheel speed plug section");
        };
        section({0.,-8.21,20.09},TopAbs_IN);
        section({0.,-8.21,20.38},TopAbs_OUT);
        for(double x:{-2.64,2.64})section({x,0.,20.},TopAbs_OUT);
        const auto& last=rings.back();
        section(.5*(last.front()+last[last.size()/2]),TopAbs_ON);
        matched(plugs,seat.prefix()+pickup::lead::label,place(plug,{}),Black);
    }
    result.insert(result.end(),plugs.begin(),plugs.end());
    return result;
}
#include "brake_cad.hpp"

struct LoomTools : mounts::NativeTools {
    static Body cable(const Loop& path,double r,int sides){
        return {ruledLoft(tubeRings(path,r,sides,false))};
    }
    static Body endCap(const Poly& profile,int){return {revolve(0.,0.,0.,profile)};}
};
Items consoleLoom(){
    Items result;
    auto add=[&](std::string name,Mat material,const mounts::NativeBody& body,const char*){
        result.push_back({"Loom "+name,body.finish(),material});
    };
    tunnel::loom::Harness<LoomTools>::build(add);
    return result;
}
// Focused modules keep their own product lists. Append only after the
// legacy body modules so their relative order is unchanged.
template<class AddSet> void mountModules(const Setup& s,const AddSet& addSet){
    addSet("fan-tab-screws.step","P2 | estimated fan tab screws",fanFasteners());
    addSet("pull-fasteners.step","P2 | estimated grip carrier hardware",pullFasteners());
    addSet("wheel-speed.step","P2 | estimated wheel speed hardware",pickupHardware(s));
    addSet("console-loom.step","P2 | estimated console loom components",consoleLoom());
}
Items rearReleaseLights(){
    const auto rows=opener::formedLightSections();
    const auto n=rows.at(0).size();
    if(rows.size()<3||n<4||n%4)throw std::runtime_error("Invalid rear lamp sections");
    for(size_t i=0;i<rows.size();++i){
        if(rows[i].size()!=n)throw std::runtime_error("Rear lamp section width");
        for(auto p:rows[i])if(opener::window(p.y)!=(i<2))
            throw std::runtime_error("Rear lamp reveal moved");
    }
    // Preserve the lip as a separate face band for the unlit diffuser.
    // Each remaining side spans the whole neck and return at its knots.
    BRepBuilderAPI_Sewing sew(1.e-6);
    for(size_t j=0;j<n;++j){
        Bands side;
        for(const auto& row:rows)side.push_back({row[j],row[(j+1)%n]});
        sew.Add(ruledPatch({side[0],side[1]}));
        side.erase(side.begin());
        sew.Add(ruledPatch(side));
    }
    // The front rim bows with the card. Span the two opposing runs of
    // each rounded rectangle so both cap boundaries follow every station.
    for(auto end:{&rows.front(),&rows.back()}){
        Bands cap;
        for(size_t i=0;i<n/2;++i)cap.push_back({(*end)[i],(*end)[n-1-i]});
        sew.Add(ruledPatch(cap));
    }
    auto right=closeSolid(sew);
    auto tint=[](const TopoDS_Face& face){
        for(TopExp_Explorer it(face,TopAbs_VERTEX);it.More();it.Next())
            if(!opener::window(BRep_Tool::Pnt(TopoDS::Vertex(it.Current())).Y()))return Sill;
        return NeutralPlastic;
    };
    return {{"Rear door release light R",right,NeutralPlastic,tint},
            {"Rear door release light L",left(right),NeutralPlastic,tint}};
}
template<class AddSet> void beltModules(const AddSet& addSet){
    Items posts,bridges;
    auto add=[&](const std::string& name,Mat mat,const mounts::NativeBody& shape){
        matched(posts,"Post belt "+name,shape.finish(),mat);
    };
    belt::Post<belt::CadTools,decltype(add)> post(add);
    post.cage();post.guide();post.eye();post.anchor();post.supports();
    belt::bridges<belt::CadTools>([&](const char* name,Mat mat,const mounts::NativeBody& shape){
        matched(bridges,name,shape.Translate({0.,tracks::mid,0.}).finish(),mat);
    });
    addSet("post-belt.step","P2 | parked front belt hardware study",posts);
    addSet("belt-bridges.step","P2 | estimated head restraint bridges",bridges);
}
Items displayParts(){
    gp_Trsf turn,tilt;
    const Point zero(0.,0.,0.);
    turn.SetRotation(gp_Ax1(zero,gp_Dir(0.,0.,1.)),-90.*deg);
    tilt.SetRotation(gp_Ax1(zero,gp_Dir(0.,1.,0.)),(display::pitch-instrument::lean)*deg);
    auto frame=tilt*turn;
    auto o=instrument::point(display::origin);
    frame.SetTranslationPart(gp_Vec(o.x,o.y,o.z));
    Items items;
    for(const auto& p:display::profiles()){
        try{
            auto body=profileShape(V(0.),p.shape);
            if(!p.posts.add.empty())body=profileShape(V(0.),p.posts,body);
            auto solid=BRepBuilderAPI_Transform(body,frame,true).Shape();
            valid(solid,p.name);
            items.push_back({p.name,solid,p.finish});
        }catch(const std::exception& e){
            throw std::runtime_error(p.name+" | "+e.what());
        }
    }
    return items;
}

// Same axes and profiles as the installed centre-console components.
Items consoleDetails(){
    Items items;
    for(const auto& p:tunnel::profiles()){
        gp_Trsf roll,tilt,yaw;
        const Point o(0.,0.,0.);
        roll.SetRotation(gp_Ax1(o,gp_Dir(1.,0.,0.)),p.roll*deg);
        tilt.SetRotation(gp_Ax1(o,gp_Dir(0.,1.,0.)),p.tilt*deg);
        yaw.SetRotation(gp_Ax1(o,gp_Dir(0.,0.,1.)),p.yaw*deg);
        gp_Trsf frame=yaw*tilt*roll;
        frame.SetTranslationPart(gp_Vec(p.origin.x,p.origin.y,p.origin.z));
        auto shape=profileShape({0.,0.,0.},p.shape);
        auto solid=BRepBuilderAPI_Transform(shape,frame,true).Shape();
        valid(solid,p.name);
        items.push_back({p.name,solid,p.material});
    }
    return items;
}

void carrierParts(Items& items){
    gp_Trsf turn;
    turn.SetValues(1.,0.,0.,0.,0.,0.,-1.,0.,0.,1.,0.,0.);
    for(const auto& p:carrier::fittings()){
        Shape shape=profileShape(V(0.),p.shape);
        if(p.upright)shape=BRepBuilderAPI_Transform(shape,turn,true).Shape();
        detailHost({p.name,shape,p.finish},items);
    }
}
Shape catchLoop(double reach){
    // Two tangent, quarter-circle returns on a round wire. Build a
    // closed disk normal to the first tangent and carry it around the U.
    using namespace posts;
    double span=flat+bend,q=bend/std::sqrt(2.);
    Point a(-foot,-span,0.),b(-reach,-span,0.),c(-reach-bend,-flat,0.);
    Point d(-reach-bend,flat,0.),e(-reach,span,0.),f(-foot,span,0.);
    BRepBuilderAPI_MakeWire rail;
    rail.Add(BRepBuilderAPI_MakeEdge(a,b).Edge());
    rail.Add(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(b,Point(-reach-q,-flat-q,0.),c).Value()).Edge());
    rail.Add(BRepBuilderAPI_MakeEdge(c,d).Edge());
    rail.Add(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(d,Point(-reach-q,flat+q,0.),e).Value()).Edge());
    rail.Add(BRepBuilderAPI_MakeEdge(e,f).Edge());
    gp_Circ rim(gp_Ax2(a,gp_Dir(-1.,0.,0.)),posts::wire);
    auto section=BRepBuilderAPI_MakeWire(BRepBuilderAPI_MakeEdge(rim).Edge()).Wire();
    return BRepOffsetAPI_MakePipe(rail.Wire(),BRepBuilderAPI_MakeFace(section).Face()).Shape();
}
template<class Collection>
void machineParts(Items& items,const Collection& components,bool paired=true){
    gp_Trsf tx,tz;
    tx.SetValues(0.,1.,0.,0.,-1.,0.,0.,0.,0.,0.,1.,0.);
    tz.SetValues(1.,0.,0.,0.,0.,0.,-1.,0.,0.,1.,0.,0.);
    buildParts(items,components.size(),[&](size_t i,Items& result){
        const auto& item=components[i];
        try{
            auto& f=item.frame;
            gp_Trsf position;
            position.SetValues(f[0].x,f[1].x,f[2].x,f[3].x,
                               f[0].y,f[1].y,f[2].y,f[3].y,
                               f[0].z,f[1].z,f[2].z,f[3].z);
            Shape body;
            auto apply=[&](const profile::Recipe& r,const gp_Trsf& t,bool add){
                if((add?r.add:r.cut).empty())return;
                Shape base;
                if(!body.IsNull())base=BRepBuilderAPI_Transform(body,t.Inverted(),true).Shape();
                profile::Recipe tracing;
                if(add)tracing.add=r.add;
                else tracing.cut=r.cut;
                auto form=profileShape(V(0.),tracing,base);
                body=BRepBuilderAPI_Transform(form,t,true).Shape();
            };
            if constexpr(requires{item.loopReach;})if(item.loopReach>0.)body=catchLoop(item.loopReach);
            if(body.IsNull())for(bool add:{true,false}){
                // The two cheeks of a fork need the transverse base
                // before they can form a connected intermediate solid.
                bool startZ=false;
                if constexpr(requires{item.zFirst;})startZ=add&&item.zFirst;
                if(startZ)apply(item.z,tz,true);
                apply(item.y,gp_Trsf(),add);
                apply(item.x,tx,add);
                if(!startZ)apply(item.z,tz,add);
            }
            body=BRepBuilderAPI_Transform(body,position,true).Shape();
            valid(body,item.label);
            result.push_back({item.label+(paired?" R":""),body,item.finish});
            if(paired)result.push_back({item.label+" L",left(body),item.finish});
        }catch(const std::exception& e){throw std::runtime_error(item.label+" | "+e.what());}
    });
}
Items screenDrive(const Patch& glass){
    Items kit;
    machineParts(kit,wipe::hardware(glass),false);
    kit.push_back({"Wiper carrier tube",stitch(wipe::carrier()),Alloy});
    for(bool leftSide:{true,false})
        for(const auto& part:wipe::formed(glass,leftSide))
            kit.push_back({part.label,wiperStrip(part),part.finish});
    return kit;
}
void joinery(Items& items){machineParts(items,posts::hardware());}
void scuttleParts(Items& items){
    for(auto& unit:scuttle::modules()){
        auto& m=unit.placement;
        gp_Trsf t;
        t.SetValues(m[0].x,m[1].x,m[2].x,m[3].x,
                    m[0].y,m[1].y,m[2].y,m[3].y,
                    m[0].z,m[1].z,m[2].z,m[3].z);
        try{
            auto local=profileShape(V(0.),unit.body);
            items.push_back({unit.label,BRepBuilderAPI_Transform(local,t,true).Shape(),unit.mat});
        }catch(const std::exception& e){throw std::runtime_error(unit.label+" | "+e.what());}
    }
}
void impactParts(Items& items){
    for(auto& bar:impact::bars()){
        auto spin=[&](const Poly& p,double extra=0.){
            double h=bar.halfAngle+extra;
            BRepBuilderAPI_MakePolygon section;
            for(auto q:p)section.Add(Point(bar.cx-q.x*std::cos(h),q.x*std::sin(h),q.y));
            section.Close();
            auto face=BRepBuilderAPI_MakeFace(section.Wire()).Face();
            gp_Ax1 spinAxis(Point(bar.cx,0.,0.),gp_Dir(0.,0.,1.));
            return BRepPrimAPI_MakeRevol(face,spinAxis,2.*h,true).Shape();
        };
        auto outer=spin(bar.perimeter);
        for(auto& loop:bar.voids)outer=cut(outer,spin(loop,.0032));
        detailHost({bar.name,outer,bar.finish},items);
    }
    auto joints=impact::fittings();
    for(auto& p:impact::receivers())joints.push_back(std::move(p));
    for(auto& unit:joints){
        try{
            Shape part=profileShape({0.,0.,0.},unit.section);
            auto& f=unit.datum;
            gp_Trsf t;
            t.SetValues(f.u.x,f.normal.x,-f.v.x,f.origin.x,
                        f.u.y,f.normal.y,-f.v.y,f.origin.y,
                        f.u.z,f.normal.z,-f.v.z,f.origin.z);
            detailHost({unit.name,BRepBuilderAPI_Transform(part,t,true).Shape(),unit.finish},items);
        }catch(const std::exception& e){
            throw std::runtime_error(unit.name+" | "+e.what());
        }
    }
}
void damperUnits(Items& items,bool front){
    auto t=shock::frame(front);
    gp_Trsf placement;
    placement.SetValues(t[0].x,t[1].x,t[2].x,t[3].x,t[0].y,t[1].y,t[2].y,t[3].y,
                        t[0].z,t[1].z,t[2].z,t[3].z);
    gp_Trsf up;
    up.SetValues(1.,0.,0.,0.,0.,0.,-1.,0.,0.,1.,0.,0.);
    for(const auto& p:front?shock::front():shock::rear()){
        Shape body;
        if(!p.axial.add.empty()){
            body=profileShape({0.,0.,0.},p.axial);
            body=BRepBuilderAPI_Transform(body,up,true).Shape();
        }
        if(!p.transverse.add.empty()||!p.transverse.cut.empty())
            body=profileShape({0.,0.,0.},p.transverse,body);
        body=BRepBuilderAPI_Transform(body,placement,true).Shape();
        valid(body,p.label);
        std::string name=(front?"Front ":"Rear ")+p.label;
        items.push_back({name+" R",body,p.finish});
        items.push_back({name+" L",left(body),p.finish});
    }
}
void damperParts(Items& items){
    damperUnits(items,true);
    damperUnits(items,false);
}
void linerParts(Items& items){
    for(auto& p:wheelLiners())
        detailHost({p.name,stitch(p.faces),WheelWell},items);
    for(auto& t:shock::clips()){
        auto part=profileShape({t.hole.x,0.,t.hole.y},t.form);
        items.push_back({t.name+" R",part,t.finish});
        items.push_back({t.name+" L",left(part),t.finish});
    }
}
Shape rollingShape(const Axle& a,const rolling::Recipe& spec,Shape base={}){
    return profileShape(rolling::origin(a),spec,base);
}
Shape disc(const Axle& a){return rollingShape(a,rolling::disc(a));}
enum class TyrePose { Installed, Free };
Shape tireCAD(const Axle& a,bool stock,TyrePose pose=TyrePose::Installed){
    double side=a.wheel.casingWidth(stock)*.5;
    double r=a.wheel.rimRadius(),w=a.wheel.half(),R=a.wheel.radius(),b=a.wheel.section/2;
    Poly profile=inflation::innerLiner(a.wheel,stock);
    profile.insert(profile.end(),{{r+14,w+3.9},
        {mix(r,R,.4),side},{mix(r,R,.63),side},{R-13,b-6},{R-2,b-22},{R,b-43},{R,-b+43},
        {R-2,-b+22},{R-13,-b+6},{mix(r,R,.63),-side},{mix(r,R,.4),-side},{r+14,-w-3.9}});
    Shape tyre=revolve(a.x(),a.center(),Car::centerZ,profile);
    if(pose==TyrePose::Free)return tyre;
    auto plane=BRepPrimAPI_MakeBox(Point(-500,-1250,-500),5500,2500,500-a.nominalDelta()).Shape();
    return cut(tyre,plane);
}
Shape moveBy(const Shape& s,V v){
    gp_Trsf t;t.SetTranslation(gp_Vec(v.x,v.y,v.z));return BRepBuilderAPI_Transform(s,t,true).Shape();
}
// A swept control polygon gives four continuous spline sides. The two
// planar end loops come from their exact isocurves, so no faceted caps
// or coincident trim solids are needed for the handles or mirrors.
Shape capped(const std::string& name,const Bands& sections){
    auto faces=rolledBand(name,{sections});
    BRepBuilderAPI_Sewing sew(1.e-6);
    BRepBuilderAPI_MakeWire start,finish;
    for(const auto& p:faces){
        auto face=surface(p);
        sew.Add(face);
        auto b=BRepAdaptor_Surface(TopoDS::Face(face)).BSpline();
        start.Add(BRepBuilderAPI_MakeEdge(b->VIso(0.)).Edge());
        finish.Add(BRepBuilderAPI_MakeEdge(b->VIso(p.spansV())).Edge());
    }
    for(auto wire:{start.Wire(),finish.Wire()}){
        BRepBuilderAPI_MakeFace cap(wire,true);
        if(!cap.IsDone())throw std::runtime_error("Non-planar cap on "+name);
        sew.Add(cap.Face());
    }
    return closeSolid(sew);
}
Items windowLifts(){
    Items parts;
    for(const auto& p:lift::tracks()){
        auto body=capped(p.label,p.sections);
        if(p.label.ends_with("service cover"))body=profileShape({},lift::ribbing(p.label.starts_with("Front")),body);
        valid(body,p.label);
        detailHost({p.label+" R",body,p.finish},parts);
        detailHost({p.label+" L",left(body),p.finish},parts);
    }
    machineParts(parts,lift::fittings());
    return parts;
}
Shape mirrorTool(const std::string& name,const mirrors::Form& form){
    if(auto p=std::get_if<mirrors::Pin>(&form)){
        auto n=p->axis;
        gp_Ax2 axis(pt(p->base),gp_Dir(n.x,n.y,n.z));
        return BRepPrimAPI_MakeCylinder(axis,p->radius,p->length).Shape();
    }
    if(auto p=std::get_if<mirrors::Slot>(&form))return project(p->frame,p->loop,p->start,p->end);
    if(auto p=std::get_if<mirrors::Machined>(&form)){
        const auto& f=p->frame;
        gp_Trsf t;
        t.SetValues(f.u.x,f.normal.x,f.v.x,f.origin.x,
                    f.u.y,f.normal.y,f.v.y,f.origin.y,
                    f.u.z,f.normal.z,f.v.z,f.origin.z);
        return BRepBuilderAPI_Transform(profileShape(V(0.),p->shape),t,true).Shape();
    }
    return capped(name,std::get<Bands>(form));
}
void archCAD(Items& parts){
    for(const auto& p:archTrim::pieces()){
        gp_Trsf pose;
        pose.SetValues(p.u.x,p.v.x,p.w.x,p.origin.x,
                       p.u.y,p.v.y,p.w.y,p.origin.y,
                       p.u.z,p.v.z,p.w.z,p.origin.z);
        auto shape=BRepBuilderAPI_Transform(profileShape(V(0.),p.shape),pose,true).Shape();
        parts.push_back({p.name+" R",shape,p.finish});
        parts.push_back({p.name+" L",left(shape),p.finish});
    }
}
void sillMembers(Items& parts){
    gp_Trsf r;
    r.SetValues(0.,1.,0.,0.,-1.,0.,0.,0.,0.,0.,1.,0.);
    auto solid=profileShape(V(0.),sills::reinforcement());
    auto right=BRepBuilderAPI_Transform(solid,r,true).Shape();
    detailHost({"Sill six cell extrusion R",right,Alloy},parts);
    detailHost({"Sill six cell extrusion L",left(right),Alloy},parts);
}
void rockerCAD(Items& parts){
    for(const auto& p:rockers::pieces()){
        auto shape=profileShape(V(0.),p.shape);
        parts.push_back({p.name+" R",shape,p.finish});
        parts.push_back({p.name+" L",left(shape),p.finish});
    }
}
void mirrorCAD(Items& parts){
    for(auto& part:mirrors::pieces()){
        auto shape=mirrorTool(part.name,part.solid);
        for(auto& f:part.join){
            BRepAlgoAPI_Fuse op(shape,mirrorTool(part.name,f));
            if(!op.IsDone()||op.HasErrors())throw std::runtime_error("Mirror join failed for "+part.name);
            shape=op.Shape();
        }
        for(auto& f:part.subtract)shape=cut(shape,mirrorTool(part.name,f));
        for(auto& f:part.intersect){
            BRepAlgoAPI_Common op(shape,mirrorTool(part.name,f));
            if(!op.IsDone()||op.HasErrors())throw std::runtime_error("Mirror trim failed for "+part.name);
            shape=op.Shape();
        }
        valid(shape,part.name);
        parts.push_back({part.name+" R",shape,part.finish});
        parts.push_back({part.name+" L",left(shape),part.finish});
    }
}
// Keep the hidden drop-glass extensions in the native model too.
Shape doorGlass(bool front){
    std::string name=front?"Front door glass":"Rear door glass";
    auto contour=sideGlassOutline(front);
    P lo=contour.front(),hi=lo;
    for(auto p:contour)for(int i=0;i<2;++i){
        lo[i]=std::min(lo[i],p[i]);hi[i]=std::max(hi[i],p[i]);
    }
    constexpr int m=65,n=7;
    TColgp_Array2OfPnt grid(1,m,1,n);
    for(int i=1;i<=m;++i)for(int j=1;j<=n;++j){
        P p{mix(lo.x,hi.x,(i-1.)/(m-1)),mix(lo.y,hi.y,(j-1.)/(n-1))};
        grid.SetValue(i,j,pt(sideGlassPoint(p)));
    }
    // Isoparametric interpolation keeps X and Z linear in U and V.
    GeomAPI_PointsToBSplineSurface fit;
    fit.Interpolate(grid,Approx_IsoParametric);
    if(!fit.IsDone())throw std::runtime_error("Could not interpolate "+name);
    const auto& surface=fit.Surface();
    size_t count=contour.size();
    Handle(TColgp_HArray1OfPnt2d) boundary=new TColgp_HArray1OfPnt2d(1,int(count));
    for(size_t i=0;i<count;++i){
        P p=contour[i];
        P uv=(p-lo)/(hi-lo);
        if(surface->Value(uv.x,uv.y).Distance(pt(sideGlassPoint(p)))>.005)
            throw std::runtime_error("Side glass coordinate drift in "+name);
        boundary->SetValue(int(i+1),gp_Pnt2d(uv.x,uv.y));
    }
    Geom2dAPI_Interpolate trim(boundary,true,1.e-9);
    trim.Perform();
    if(!trim.IsDone())throw std::runtime_error("Could not trim "+name);
    // Short arcs keep edge fitting and area integration local near the corners.
    BRepBuilderAPI_MakeWire path;
    auto& curve=trim.Curve();
    for(int i=1;i<curve->NbKnots();i+=8){
        double a=curve->Knot(i), b=curve->Knot(std::min(i+8,curve->NbKnots()));
        path.Add(BRepBuilderAPI_MakeEdge(curve,surface,a,b).Edge());
    }
    auto wire=path.Wire();
    auto face=BRepBuilderAPI_MakeFace(surface,wire,true).Face();
    if(!BRepLib::BuildCurves3d(face,1.e-6))throw std::runtime_error("Missing pane boundary");
    return BRepPrimAPI_MakePrism(face,gp_Vec(0,-4.8,0)).Shape();
}
void pullCAD(Items& parts,bool front){
    auto f=pulls::seat(front);
    std::string tag=front?"Front door ":"Rear door ";
    for(auto& piece:pulls::carrier(front)){
        auto form=project(f,piece.outline,piece.back,piece.face);
        for(auto& h:piece.holes)form=cut(form,project(f,h,piece.back-1.,piece.face+1.));
        valid(form,tag+piece.name);
        parts.push_back({tag+piece.name+" R",form,piece.finish});
        parts.push_back({tag+piece.name+" L",left(form),piece.finish});
    }
}
void trimCAD(Items& parts) {
    mirrorCAD(parts);
    for(bool front:{true,false}){
        std::string title=front?"Front door pull":"Rear door pull";
        auto handle=capped(title,pulls::bridge(front));
        detailHost({title+" R",handle,Paint},parts);
        detailHost({title+" L",left(handle),Paint},parts);
        pullCAD(parts,front);
    }
}

// The native and portable rims share turning and feature definitions.
// Each sector has through windows and raised milled lands. The stock
// model uses four sectors. Study designs have their own repetition.
Shape forgedRim(const Axle& a,const Forging& rim){
    Wheel w=a.wheel;
    double lip=w.half(),et=w.et,radius=w.rimRadius();
    double phi=rim.phi,root=rim.root(),edge=rim.edge(),flat=rim.flat(),gauge=rim.gauge;
    gp_Ax1 axis(Point(a.x(),a.center(),Car::centerZ),gp_Dir(0,1,0));
    auto point=[&](P p){return Point(a.x()+p.x*std::cos(phi),a.center()+p.y,Car::centerZ+p.x*std::sin(phi));};
    double h=rim.rise(root),z=rim.rise(edge);
    double t=(root/radius-.17)/.68;
    double slope=(lip+9.-et-31.)*6.*t*(1.-t)/(.68*radius);
    TColgp_Array1OfPnt poles(1,6);
    double step=(flat-root)/3.;
    poles.SetValue(1,point({root,h}));
    poles.SetValue(2,point({root+step,h+step*slope}));
    poles.SetValue(3,point({flat-step,z}));
    poles.SetValue(4,point({flat+(edge-flat)/3.,z}));
    poles.SetValue(5,point({edge-(edge-flat)/3.,z}));
    poles.SetValue(6,point({edge,z}));
    TColStd_Array1OfReal knots(1,3);
    TColStd_Array1OfInteger mults(1,3);
    knots.SetValue(1,root);knots.SetValue(2,flat);knots.SetValue(3,edge);
    mults.SetValue(1,4);mults.SetValue(2,2);mults.SetValue(3,4);
    Handle(Geom_BSplineCurve) profile=new Geom_BSplineCurve(poles,knots,mults,3);
    Handle(Geom_SurfaceOfRevolution) skin=new Geom_SurfaceOfRevolution(profile,axis);
    BRepBuilderAPI_MakeFace face(skin,0.,rim.period(),root,edge,1.e-7);
    std::vector<Shape> pieces;
    // Cut periodic curves in angle/radius coordinates. A through opening
    // gets a return to the rear skin, a raised land gets its own front face.
    double sector=rim.period();
    auto mark=[&](const Feature& feature){
        auto loop=feature.perimeter(8.);
        double depth=feature.height;
        int n=int(loop.size());
        Handle(TColgp_HArray1OfPnt2d) p=new TColgp_HArray1OfPnt2d(1,n);
        Handle(TColStd_HArray1OfReal) s=new TColStd_HArray1OfReal(1,n+1);
        double dist=0.,area=0.;
        auto uv=[phi](P q){return P{phi+std::atan2(q.y,q.x),length(q)};};
        for(int i=0;i<n;i++){
            P q=uv(loop[i]),next=loop[(i+1)%n];
            if(q.x<=0.||q.x>=sector||q.y<=root||q.y>=edge)throw std::runtime_error("wheel contour outside sector");
            area+=cross(q,uv(next));
            p->SetValue(i+1,gp_Pnt2d(q.x,q.y));
            s->SetValue(i+1,dist);
            dist+=length(next-loop[i]);
        }
        s->SetValue(n+1,dist);
        Geom2dAPI_Interpolate spline(p,s,true,1.e-9);
        spline.Perform();
        if(!spline.IsDone())throw std::runtime_error("Wheel contour failed");
        auto c=spline.Curve();
        BRepBuilderAPI_MakeWire rim;
        for(int i=1;i<=n;i+=18){
            int j=std::min(n+1,i+18);
            rim.Add(BRepBuilderAPI_MakeEdge(c,skin,s->Value(i),s->Value(j)).Edge());
        }
        auto wire=rim.Wire();
        if(!BRepLib::BuildCurves3d(wire,1.e-6,GeomAbs_C1,14,500))throw std::runtime_error("Wheel edge failed");
        if(area>0)wire.Reverse();
        face.Add(wire);
        pieces.push_back(BRepPrimAPI_MakePrism(wire,gp_Vec(0,depth,0)).Shape());
        if(depth>0){
            wire.Reverse();
            auto outer=BRepBuilderAPI_MakeFace(skin,wire,true).Face();
            pieces.push_back(moveBy(outer,{0,depth,0}));
        }
    };
    for(auto& feature:rim.holes)mark(feature);
    if(!face.IsDone())throw std::runtime_error("Wheel web failed");
    // Copy the back before cutting the stepped finish on the front.
    valid(face.Face(),"back face");
    pieces.push_back(moveBy(face.Face(),{0,-gauge,0}));
    for(auto& feature:rim.lands)mark(feature);
    valid(face.Face(),"top face");
    pieces.push_back(face.Face());
    auto turn=[&](Poly section){
        for(size_t i=1;i<section.size();i++){
            auto e=BRepBuilderAPI_MakeEdge(point(section[i-1]),point(section[i])).Edge();
            pieces.push_back(BRepPrimAPI_MakeRevol(e,axis,rim.period()).Shape());
        }
    };
    turn(rim.hub());turn(rim.barrel());
    BRepBuilderAPI_Sewing sew(1.e-5);
    for(int i=0;i<rim.count;i++){
        gp_Trsf t;t.SetRotation(axis,i*rim.period());
        for(auto& shape:pieces)sew.Add(BRepBuilderAPI_Transform(shape,t,true).Shape());
    }
    return closeSolid(sew);
}
Shape centreCap(const Axle& a){
    return rollingShape(a,rolling::cap(a.wheel.rimRadius()/254.));
}
Mat rimFinish(const TopoDS_Face& face,const Axle& a,const Forging& rim){
    BRepAdaptor_Surface s(face);
    auto p=s.Value(.5*(s.FirstUParameter()+s.LastUParameter()),
                   .5*(s.FirstVParameter()+s.LastVParameter()));
    double y=std::abs(p.Y())-a.center();
    double r=std::hypot(p.X()-a.x(),p.Z()-Car::centerZ);
    if(r>=a.wheel.rimRadius()+6.&&y>=a.wheel.half()+12.)return Alloy;
    if(r<25.&&y>a.wheel.et+35.5)return Alloy;
    double d=y-rim.rise(r);
    if(r>rim.root()&&r<rim.edge()){
        if(std::abs(d-1.9)<1.e-5)return Alloy;
        if(std::abs(d-2.2)<1.e-5)return Graphite;
    }
    return Black;
}

void wheelCAD(Items& parts,const Axle& a,const Setup& setup) {
    std::string name=a.isFront?"Front ":"Rear ";
    auto both=[&](std::string label,const Shape& shape,Mat mat,FaceFinish faceFinish={}){
        parts.push_back({name+label+" R",shape,mat,faceFinish});
        parts.push_back({name+label+" L",left(shape),mat,faceFinish});
    };
    Forging rim(a.wheel,setup.design);
    auto coating=[a,rim](const TopoDS_Face& f){return rimFinish(f,a,rim);};
    both("tyre section proxy",tireCAD(a,setup.isStock()),Tyre);
    if(setup.isStock())
        both("acoustic strip section proxy",revolve(a.x(),a.center(),Car::centerZ,
             inflation::acousticStrip(a.wheel)),Fabric);
    inflation::Port port(a.wheel,setup.design);
    V p=port.origin+V{a.x(),a.center(),Car::centerZ};
    gp_Trsf place;
    place.SetValues(port.u.x,port.v.x,port.w.x,p.x,
                    port.u.y,port.v.y,port.w.y,p.y,
                    port.u.z,port.v.z,port.w.z,p.z);
    auto atValve=[&](const profile::Recipe& item){
        auto local=profileShape({0.,0.,0.},item);
        return BRepBuilderAPI_Transform(local,place,true).Shape();
    };
    auto forging=rollingShape(a,rolling::rimHoles(),forgedRim(a,rim));
    both(setup.isStock()?"Performance rim":"study rim",cut(forging,atValve(inflation::counterbore())),Black,coating);
    for(auto& item:inflation::parts())both(item.name,atValve(item.recipe),item.material);
    both("centre cap",centreCap(a),Black,coating);
    for(int k=0;k<5;k++){
        both("lug bolt "+std::to_string(k+1),rollingShape(a,rolling::bolt(k)),Graphite);
        both("lug collar "+std::to_string(k+1),rollingShape(a,rolling::collar(k)),Alloy);
    }
}

Shape datumWire(V p,V q){return BRepBuilderAPI_MakeEdge(pt(p),pt(q)).Edge();}
Items datums(const Setup& s) {
    Items out;
    auto line=[&](std::string name,V a,V b,Mat color=Datum){out.push_back({name,datumWire(a,b),color});};
    line("Length 4606",{0,0,0},{4606,0,0});
    line("Width 1859 at reference plane",{2400,-929.5,0},{2400,929.5,0});
    line("Mirror span 1985 at reference plane",{1708,-992.5,0},{1708,992.5,0});
    line("Height incl antenna 1473 at reference plane",{2690,0,0},{2690,0,1473});
    line("Wheelbase 2735",{860,0,Car::centerZ},{3595,0,Car::centerZ});
    for(auto a:{s.front,s.rear}){
        std::string axle=a.isFront?"Front ":"Rear ";
        line(axle+"nominal track",{a.x(),-a.center(),Car::centerZ},{a.x(),a.center(),Car::centerZ});
        double cl=a.isFront?146:161;
        line(axle+"clearance dimension only",{a.x(),0,0},{a.x(),0,cl});
        for(int side:{-1,1}){
            auto tag=axle+(side<0?"left ":"right ");
            for(auto [name,y,r]:std::vector<std::tuple<std::string,double,double>>{
                    {"tyre nominal free OD",a.center(),a.wheel.radius()},
                    {"bead inboard",a.center()-a.wheel.half(),a.wheel.rimRadius()},
                    {"bead outboard",a.center()+a.wheel.half(),a.wheel.rimRadius()},
                    {"mount plane PCD inferred",a.face(),Car::pcd/2.}}){
                gp_Circ circ(gp_Ax2(Point(a.x(),side*y,Car::centerZ),gp_Dir(0,1,0)),r);
                out.push_back({tag+name,BRepBuilderAPI_MakeEdge(circ).Edge(),Alloy});
            }
        }
    }
    return out;
}
// Test circles on the reopened geometry in the assembly frame. The split
// surfaces of a rim contribute four arcs, a tyre contributes a full turn.
// The two crown edges retain only the arc above the installed contact plane.
void checkWheelDatums(const Shape& assembly,const Setup& setup,TyrePose pose) {
    struct Arc {gp_Circ circle;double angle;};
    std::vector<Arc> arcs;
    TopTools_IndexedMapOfShape edges;
    TopExp::MapShapes(assembly,TopAbs_EDGE,edges);
    for(int i=1;i<=edges.Extent();++i){
        const auto& edge=TopoDS::Edge(edges(i));
        if(BRep_Tool::Degenerated(edge))continue;
        BRepAdaptor_Curve curve(edge);
        if(curve.GetType()!=GeomAbs_Circle)continue;
        auto circle=curve.Circle();
        if(circle.Axis().Direction().IsParallel(gp_Dir(0,1,0),1.e-7))
            arcs.push_back({circle,curve.LastParameter()-curve.FirstParameter()});
    }
    for(auto a:{setup.front,setup.rear})for(double side:{-1.,1.}){
        auto verify=[&](double y,double radius,double angle,const char* what){
            Point centre(a.x(),side*y,Car::centerZ);
            double sum=0;
            for(const auto& arc:arcs)
                if(arc.circle.Location().Distance(centre)<1.e-6&&std::abs(arc.circle.Radius()-radius)<1.e-6)
                    sum+=arc.angle;
            if(std::abs(sum-angle)>1.e-6)
                throw std::runtime_error(std::string("Wheel STEP datum mismatch at ")+what+
                    (a.isFront?" front":" rear")+(side<0?" L":" R"));
        };
        auto w=a.wheel;
        bool installed=pose==TyrePose::Installed;
        if(installed)verify(a.face(),Car::hubDiameter/2.,2*pi,"hub pilot");
        double crown=2*pi;
        if(installed)crown-=2*std::acos((Car::centerZ+a.nominalDelta())/w.radius());
        for(double d:{-1.,1.}){
            // Keep the fitted casing clear of the seat by .35 mm in
            // both exports. Check the two datums independently.
            if(installed)verify(a.center()+d*w.half(),w.rimRadius(),2*pi,"rim bead seat");
            verify(a.center()+d*w.half(),w.rimRadius()+.35,2*pi,"tyre heel");
            verify(a.center()+d*(w.half()-16.33),w.rimRadius()+7.4,2*pi,"inner bead edge");
            verify(a.center()+d*.5*w.casingWidth(setup.isStock()),mix(w.rimRadius(),w.radius(),.63),2*pi,"casing reference");
            verify(a.center()+d*(w.section/2.-83.),w.radius()-16.9,2*pi,"liner crown");
            verify(a.center()+d*(w.section/2.-43.),w.radius(),crown,"tyre crown");
        }
    }
}
Json tyreReference(const Setup& setup,TyrePose pose){
    bool free=pose==TyrePose::Free;
    auto axle=[&](const Axle& a){
        auto mm=[](double v){return std::llround(v*1.e6)/1.e6;};
        return Json{{"free_radius_mm",mm(a.wheel.radius())},{"casing_width_estimate_mm",mm(a.wheel.casingWidth(setup.isStock()))},
                    {"bottom_z_mm",mm(free?Car::centerZ-a.wheel.radius():-a.nominalDelta())},
                    {"top_z_mm",mm(Car::centerZ+a.wheel.radius())}};
    };
    return {{"pose",free?"free":"installed"},{"hub_z_mm",Car::centerZ},
            {"front",axle(setup.front)},{"rear",axle(setup.rear)},
            {"note",free?"Untrimmed nominal sections at the installed hubs. Substitute for installed tyres only. Below-ground extent is intentional.":
                         "Fixed hubs. Flat trim at the assumed contact plane. No measured load, deflection or clearance data."}};
}
} // namespace

static Json inspectStepImpl(const fs::path& file,const SurveyGrid* expected=nullptr,
                            const Setup* wheels=nullptr,TyrePose pose=TyrePose::Installed,
                            const Items* items=nullptr) {
    STEPControl_Reader reader;
    if(reader.ReadFile(file.string().c_str())!=IFSelect_RetDone||reader.TransferRoots()==0)
        throw std::runtime_error("Could not reopen STEP: "+file.string());
    auto s=reader.OneShape(); valid(s,"STEP readback "+file.filename().string());
    Bnd_Box b;
    std::vector<Shape> solids;
    for(TopExp_Explorer e(s,TopAbs_SOLID);e.More();e.Next())solids.push_back(e.Current());
    auto solid=[&](size_t i){return solids[i];};
    // Only split a flat native compound made entirely of solids. Public
    // inspection, nested groups, free edges and vertices keep full bounds.
    bool flat=items&&solids.size()>1&&s.ShapeType()==TopAbs_COMPOUND;
    if(flat)for(TopoDS_Iterator it(s);it.More();it.Next())
        if(it.Value().ShapeType()!=TopAbs_SOLID){flat=false;break;}
    if(flat){
        std::vector<Bnd_Box> boxes(solids.size());
        cadShapes(solids.size(),solid,[&](size_t i){BRepBndLib::AddOptimal(solids[i],boxes[i],false,false);});
        for(const auto& box:boxes)b.Add(box);
    }else BRepBndLib::AddOptimal(s,b,false,false);
    // AddOptimal may sample across degree-one interior knots and miss an
    // extremum there. A bilinear cell reaches its extrema on its corners.
    // Include all retained knot points and verify measured grids one by one.
    double maxResidual=0;
    size_t samples=0;
    for(TopExp_Explorer it(s,TopAbs_FACE);it.More();it.Next()){
        const auto& face=TopoDS::Face(it.Current());
        BRepAdaptor_Surface adaptor(face);
        if(adaptor.GetType()!=GeomAbs_BSplineSurface)continue;
        // BSpline() makes a transformed copy. Only the bilinear case needs it.
        if(adaptor.UDegree()!=1||adaptor.VDegree()!=1||adaptor.IsURational()||adaptor.IsVRational())continue;
        auto spline=adaptor.BSpline();
        if(expected&&(size_t(spline->NbUKnots())!=expected->size()||
                      size_t(spline->NbVKnots())!=expected->at(0).size()))
            throw std::runtime_error("Survey knot count changed");
        for(int i=1;i<=spline->NbUKnots();++i)for(int j=1;j<=spline->NbVKnots();++j){
            double u=spline->UKnot(i),v=spline->VKnot(j);
            auto p=adaptor.Value(u,v);
            if(!expected&&BRepClass_FaceClassifier(face,gp_Pnt2d(u,v),1.e-7).State()==TopAbs_OUT)continue;
            b.Add(p);
            if(expected){
                maxResidual=std::max(maxResidual,p.Distance(pt(expected->at(i-1).at(j-1))));
                ++samples;
            }
        }
    }
    if(expected&&(samples!=expected->size()*expected->at(0).size()||maxResidual>1e-6))
        throw std::runtime_error("STEP surface samples did not round trip");
    double x,y,z,X,Y,Z; b.Get(x,y,z,X,Y,Z);
    int count=0,edges=0,faces=0;
    std::vector<double> masses(solids.size());
    auto measure=[&](size_t i){
        GProp_GProps props;
        BRepGProp::VolumeProperties(solids[i],props,1.e-6,true);
        if(!(props.Mass()>0))throw std::runtime_error("STEP zero or negative volume");
        masses[i]=props.Mass();
    };
    if(items)cadShapes(solids.size(),solid,measure);
    else for(size_t i=0;i<solids.size();++i)measure(i);
    double volume=0;
    for(double mass:masses){volume+=mass;++count;}
    for(TopExp_Explorer e(s,TopAbs_EDGE);e.More();e.Next())++edges;
    for(TopExp_Explorer e(s,TopAbs_FACE);e.More();e.Next())++faces;
    Json info={{"file",file.filename().string()},{"valid",true},{"solids",count},{"faces",faces},{"edge_uses",edges},
            {"min_mm",{x,y,z}},{"max_mm",{X,Y,Z}},{"spans_mm",{X-x,Y-y,Z-z}},{"sum_solid_volumes_mm3",volume}};
    if(items){
        auto model=reader.StepModel();
        std::multiset<std::string> labels;
        for(int n=1;n<=model->NbEntities();++n){
            auto product=Handle(StepBasic_Product)::DownCast(model->Value(n));
            if(!product.IsNull()&&!product->Name().IsNull())labels.insert(product->Name()->ToCString());
        }
        Json products=Json::array();
        for(auto& item:*items){
            auto found=labels.find(item.name);
            if(found==labels.end())throw std::runtime_error("STEP product missing in "+file.string()+" | "+item.name);
            labels.erase(found);
            products.push_back(item.name);
        }
        if(labels.size()!=1)throw std::runtime_error("Unexpected STEP product hierarchy in "+file.string());
        info["assembly"]=*labels.begin();
        info["products"]=std::move(products);
    }
    if(expected){info["sample_points_checked"]=samples;info["sample_max_error_mm_after_reopen"]=maxResidual;}
    if(wheels){
        checkWheelDatums(s,*wheels,pose);
        info["tyres"]=tyreReference(*wheels,pose);
    }
    return info;
}
Json inspectStep(const fs::path& file){return inspectStepImpl(file);}
Json writeSurveyCad(const fs::path& file,const SurveyGrid& grid) {
    // One bilinear surface. Every supplied sample is a pole and lies on
    // the surface at an integer knot. No smoothing across measured points.
    try {
        int m=int(grid.size()),n=int(grid.front().size());
        TColgp_Array2OfPnt p(1,m,1,n);
        TColStd_Array1OfInteger mu(1,m),mv(1,n);
        TColStd_Array1OfReal u(1,m),v(1,n);
        for(int i=1;i<=m;i++){
            mu.SetValue(i,i==1||i==m?2:1);u.SetValue(i,i-1);
            for(int j=1;j<=n;j++)p.SetValue(i,j,pt(grid[i-1][j-1]));
        }
        for(int j=1;j<=n;j++){mv.SetValue(j,j==1||j==n?2:1);v.SetValue(j,j-1);}
        Handle(Geom_BSplineSurface) bs=new Geom_BSplineSurface(p,u,v,mu,mv,1,1);
        double error=0;
        for(int i=0;i<m;i++)for(int j=0;j<n;j++)
            error=std::max(error,bs->Value(i,j).Distance(pt(grid[i][j])));
        if(error>1e-6)throw std::runtime_error("Measured grid interpolation failed");
        Shape face=BRepBuilderAPI_MakeFace(bs,1.e-7).Face();
        writeAssembly(file,"Survey | open surface",{{"Bilinear | verify between samples",face,Datum}});
        auto r=inspectStepImpl(file,&grid);
        r["sample_interpolation_max_mm_before_export"]=error;
        return r;
    }catch(const Standard_Failure& e){
        throw std::runtime_error(std::string("Survey patch: ")+e.GetMessageString());
    }
}

Json writeGaugeCad(const fs::path& file,const Poly& outline,V origin,V travel,V outward,double thickness){
    try {
        BRepBuilderAPI_MakePolygon border;
        for(auto uv:outline)border.Add(pt(origin+travel*uv.x+outward*uv.y));
        border.Close();
        V d=cross(travel,outward)*thickness;
        auto gauge=BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(border.Wire()).Face(),gp_Vec(d.x,d.y,d.z)).Shape();
        writeAssembly(file,"Contour check",{{"Unverified reference | vehicle coordinates",gauge,Datum}});
        return inspectStep(file);
    }catch(const Standard_Failure& e){
        throw std::runtime_error(std::string("Gauge: ")+e.GetMessageString());
    }
}

// Read product labels from the exchanged STEP itself. Neither the order
// of topological traversal nor a face colour identifies an installed part.
static Json inspectProducts(const fs::path& file,const Items& items,
                            const Setup* wheels=nullptr,TyrePose pose=TyrePose::Installed){
    auto result=inspectStepImpl(file,nullptr,wheels,pose,&items);
    if(result.at("solids").get<size_t>()!=items.size()&&file.filename()!="layout.step")
        throw std::runtime_error("Product/solid counts differ in "+file.filename().string());
    return result;
}
Json writeWheelCad(const fs::path& out,const Setup& setup) {
    Items parts;
    try {
        for(auto a:{setup.front,setup.rear})wheelCAD(parts,a,setup);
        writeAssembly(out,"Wheel study | unverified",parts);
        return inspectProducts(out,parts,&setup);
    }catch(const Standard_Failure& e){
        throw std::runtime_error(std::string("Wheel CAD: ")+e.GetMessageString());
    }
}
Json writeMountCad(const fs::path& out,const std::vector<Mount>& mounts) {
    Items items;
    for(const auto& m:mounts){
        auto v=m.normal;
        gp_Circ rim(gp_Ax2(pt(m.center),gp_Dir(v.x,v.y,v.z)),m.diameter/2);
        items.push_back({m.id+" | input circle",BRepBuilderAPI_MakeEdge(rim).Edge(),Gold});
        items.push_back({m.id+" | 10 mm orientation only",datumWire(m.center,m.center+v*10.),Datum});
    }
    writeAssembly(out,"Input references | verify on physical part",items);
    return inspectStep(out);
}
Json writeCad(const fs::path& out,const Skin& skin,const Setup& s,const Model* styled) {
    std::map<std::string,Mat> tints;
    if(styled)for(const auto& p:styled->parts)tints.emplace(p.name,p.mat);
    fs::create_directories(out);
    Json reports=Json::array();
    auto save=[&](std::string file,std::string name,const Items& items,
                  const Setup* wheels=nullptr,TyrePose pose=TyrePose::Installed){
        auto coloured=items;
        for(auto& item:coloured){
            auto found=tints.find(item.name);
            if(found!=tints.end()&&!item.faceFinish)item.mat=found->second;
        }
        writeAssembly(out/file,name,coloured);
        reports.push_back(inspectProducts(out/file,items,wheels,pose));
    };
    try {
        save("layout.step","P2 | dimension lines and inferred planes",datums(s));
        save("base-envelope.step","Bare body | no trim or mounting data",
             {{"Body | reconstructed B-spline",cadBody(skin),Paint}});
        // All removable items keep their own topological solid and their
        // own product label. The full envelope stops at the separate file.
        Items parts;
        auto addSet=[&](std::string file,std::string name,const Items& items){
            save(file,name,items);
            parts.insert(parts.end(),items.begin(),items.end());
        };
        auto component=[](const BodyPanel& p,Mat mat)->Item{
            try {return {p.name,stitch(p.faces),mat};}
            catch(const std::exception& e){throw std::runtime_error(p.name+" | "+e.what());}
        };
        auto group=[&](std::string file,std::string name,const std::vector<BodyPanel>& panels,Mat mat){
            Items items;
            buildParts(items,panels.size(),[&](size_t i,Items& result){detailHost(component(panels[i],mat),result);});
            addSet(file,name,items);
        };
        addSet("centre-display.step","P2 | centre display and carrier study",displayParts());
        addSet("console-inserts.step","P2 | console interface study",consoleDetails());
        auto frames=upperFramePatches(skin);
        group("panels.step","P2 | removable exterior panels",bodyPanelPatches(skin),Paint);
        group("closure-inners.step","P2 | reconstructed hood and liftback pressings",closureBackingPatches(skin),Paint);
        Items sash;
        for(const auto& panel:frames)detailHost(component(panel,sashFinish(panel.name)),sash);
        machineParts(sash,p2::sash::hardware());
        addSet("door-frames.step","P2 | door sashes and mouldings",sash);
        auto lifts=windowLifts();
        addSet("window-lifts.step","P2 | trial window regulators",lifts);
        auto inners=innerDoorPatches(skin);
        group("door-inners.step","P2 | reconstructed inner door pressings",inners,Paint);
        Items seals;
        for(const auto& p:doorWeatherstrips(inners,frames))
            detailHost(component(p,p.name.find("tape")!=std::string::npos?Sill:Seal),seals);
        addSet("door-seals.step","P2 | bonded moving weatherstrips",seals);
        addSet("door-apertures.step","P2 | fixed opening flanges and seals",apertureSet());
        group("door-returns.step","P2 | reconstructed shut faces",shutFaces(inners,frames),Paint);
        Items hoodGear;
        machineParts(hoodGear,bonnet::fittings());
        addSet("hood-linkage.step","P2 | estimated hood links and gas spring joints",hoodGear);
        Items bonnetLocks;
        machineParts(bonnetLocks,bonnetCatch::fittings());
        auto ring=bonnetCatch::loopStep();
        bonnetLocks.push_back({"Hood striker R",ring,Chrome});
        bonnetLocks.push_back({"Hood striker L",left(ring),Chrome});
        addSet("bonnet-locks.step","P2 | hood locks and keepers, released study",bonnetLocks);
        Items gateGear;
        machineParts(gateGear,gate::fittings());
        addSet("gate-linkage.step","P2 | estimated hatch hinges and extended drive joints",gateGear);
        Items latch;
        machineParts(latch,tailCatch::fittings(),false);
        latch.push_back({"Sill catch",tailCatch::stapleStep(),Chrome});
        addSet("tail-catch.step","P2 | estimated liftback lock and sill strike",latch);
        Items hinges;
        joinery(hinges);
        addSet("door-hardware.step","P2 | provisional door hinges and striker hardware",hinges);
        Items structure;
        for(auto& p:structurePatches(skin))detailHost(component(p,Paint),structure);
        sillMembers(structure);
        machineParts(structure,roofside::nuts());
        addSet("structure.step","P2 | inferred aperture carriers",structure);
        Items seatFrames;
        machineParts(seatFrames,tracks::components());
        machineParts(seatFrames,seat::trimFittings());
        addSet("seat-mechanisms.step","P2 | reconstructed front seat channels and supports",seatFrames);
        Items cushionReturns;
        auto upholstery=[&](seat::CoverSet set){
            for(auto& item:set){
                auto sh=apertureBody({item.name,ZincTrim,std::move(item.rows),false,{}});
                cushionReturns.push_back({item.name+(item.paired?" R":""),sh,ZincTrim});
                if(item.paired)cushionReturns.push_back({item.name+" L",left(sh),ZincTrim});
            }
        };
        upholstery(seat::frontReturns());
        upholstery(seat::rearReturns());
        addSet("seat-returns.step","P2 | reconstructed upholstery returns",cushionReturns);
        Items entryTrim;
        for(auto& trim:entry::pressings())detailHost(component(trim.sheet,trim.mat),entryTrim);
        detailHost(component(cabin::floor(true),Seal),entryTrim);
        entryTrim.push_back(component(cabin::lowerTub(),Fabric));
        group("rear-floor.step","P2 | unmeasured cargo pressings",cabin::rearDeck(),Paint);
        addSet("cabin-trim.step","P2 | floor covering and entry mouldings",entryTrim);
        group("hatch-opening.step","P2 | tailgate opening returns",hatchAperture(),Paint);
        group("hatch-trim.step","P2 | liftback trim and lamp pocket references",hatchTrimPatches(),Sill);
        group("front-bulkhead.step","P2 | inferred cowl and toe pressings",scuttle::pressings(),Paint);
        Items scuttleUnits;
        scuttleParts(scuttleUnits);
        addSet("bulkhead-fittings.step","P2 | firewall packaging study",scuttleUnits);
        Items shaft;
        Items matPins;
        machineParts(matPins,mats::hardware());
        addSet("floor-pins.step","P2 | estimated front mat retainers",matPins);
        machineParts(shaft,column::fittings(),false);
        shaft.push_back({column::wireName,capped(column::wireName,column::wire()),Chrome});
        shaft.push_back({column::gasketName,stitch(column::gasket()),Seal});
        shaft.push_back({column::sealName,stitch(column::bellows()),Seal});
        addSet("steering-column.step","P2 | static steering column study",shaft);
        Items frontSupport;
        carrierParts(frontSupport);
        machineParts(frontSupport,fascia::fittings(),false);
        addSet("front-supports.step","P2 | front carrier hardware study",frontSupport);
        Items frontBar;
        impactParts(frontBar);
        addSet("front-beam.step","P2 | inferred front beam and attachments",frontBar);
        Items wall;
        closingPanel(wall);
        machineParts(wall,aftTrim::fittings(),false);
        addSet("rear-bulkhead.step","P2 | reconstruction of rear closing panel, beam and attachments",wall);
        group("end-rails.step","P2 | unmeasured front and rear support envelopes",endRails(),Graphite);
        auto housings=housing::stampings(true);
        for(auto& p:housing::stampings(false))housings.emplace_back(std::move(p));
        group("wheelhouses.step","P2 | reconstructed wheel housings",housings,Paint);
        Items extractors;
        Items dampers;
        damperParts(dampers);
        addSet("dampers.step","P2 | front and rear damper envelopes",dampers);
        airExtractors(extractors);
        addSet("pressure-vents.step","P2 | approximate rear quarter vents",extractors);
        Items liners;
        linerParts(liners);
        machineParts(liners,linerTrim::clips());
        addSet("wheel-liners.step","P2 | wheelhouse liner references",liners);
        group("cooling.step","P2 | single exchanger envelope and inlet",
              {cooling::matrix(),cooling::transition()},Graphite);
        Items deflectors;
        for(const auto& p:airGuides())detailHost({p.wall.name,mouldedShape(p),Seal},deflectors);
        machineParts(deflectors,linerTrim::fixtures());
        addSet("air-deflectors.step","P2 | trial air deflectors ahead of tyres",deflectors);
        Items frontGuards;
        for(const auto& p:foredeck::frontShields())detailHost(component(p,Graphite),frontGuards);
        machineParts(frontGuards,foredeck::hardware(),false);
        addSet("front-shields.step","P2 | front undershields and fixings",frontGuards);
        group("rear-shields.step","P2 | provisional underbody guides",rearShields(),WheelWell);
        Items subframes;
        for(const auto& p:cradlePatches())detailHost(component(p,Graphite),subframes);
        machineParts(subframes,foreAxle::webs());
        machineParts(subframes,foreAxle::clamps());
        addSet("subframes.step","P2 | inferred cradle envelopes and front stabilizer clamps",subframes);
        auto roofTrim=overhead::postTrim();
        roofTrim.push_back(overhead::liner());
        group("headlining.step","P2 | cabin overhead surround and A-post linings",roofTrim,Fabric);
        auto mouldings=claddingPatches(skin);
        for(auto& item:fasciaPatches(skin))mouldings.push_back(std::move(item));
        group("cladding.step","P2 | arches, rocker mouldings and valances",mouldings,Sill);
        Items clips;
        archCAD(clips);
        addSet("arch-retainers.step","P2 | provisional wheel-arch clips",clips);
        Items supports;
        rockerCAD(supports);
        addSet("rocker-supports.step","P2 | provisional rocker rails and door trim clips",supports);
        Items panes;
        for(const auto& p:glazingPatches(skin))
            panes.push_back(component(p,p.name=="Plus panoramic glass"?Sky:p.name.starts_with("A pillar applique")?Black:Glass));
        // Four drop panes, independent of the number of structural and
        // trim pieces in each sash.
        for(bool front:{true,false}){
            std::string label=front?"Front door glass":"Rear door glass";
            Shape pane=doorGlass(front);
            detailHost({label+" R",pane,Glass},panes);
            detailHost({label+" L",left(pane),Glass},panes);
        }
        addSet("glazing.step","P2 | individual glazing references",panes);
        for(const auto& p:aerialPatches())parts.push_back(component(p,p.name=="Roof antenna"?Paint:Black));
        auto both=[&](std::string label,const Shape& shape,Mat mat){
            parts.push_back({label+" R",shape,mat});parts.push_back({label+" L",left(shape),mat});
        };
        Items optics;
        for(const auto& p:opticalPatches(skin)){
            bool front=p.name.starts_with("Headlamp");
            bool lens=p.name.find(" cover ")!=std::string::npos;
            Mat mat=lens?(front?Optic:TintedOptic):Sensor;
            if(p.name.starts_with("Liftback"))mat=p.name.starts_with("Liftback light ")&&p.name!="Liftback light bar"?Black:DarkRed;
            if(p.name=="SmartZone face"||p.name=="Lower shield surround")mat=Paint;
            detailHost(component(p,mat),optics);
        }
        for(const auto& item:smart::components()){
            auto f=smart::datum();
            auto plate=project(f,item.outline,item.front,item.back);
            for(const auto& opening:item.ports)
                plate=cut(plate,project(f,opening,item.front-1.,item.back+1.));
            detailHost({item.name,plate,item.finish},optics);
        }
        sensorHardware(optics);
        machineParts(optics,pod::fittings(),false);
        addSet("optics.step","P2 | optical carriers and covers",optics);
        optic::cad::modules<Items>(skin,ruledPatch,ruledLoft,matched,addSet);
        Items inserts;
        for(const auto& p:insertPatches(skin)){
            Mat mat=p.name=="Rear diffuser"?Sill:(p.name.starts_with("Intake")?Graphite:Black);
            if(p.name.starts_with("Chin "))detailHost(component(p,p.name=="Chin inlet"?WheelWell:Black),inserts);
            else if(p.name.starts_with("Fog bezel ")){
                auto item=component(p,mat);
                auto h=assist::cornerBore(p.faces.front(),p.name.ends_with(" L"));
                gp_Ax2 axis(pt(h.origin-h.axis*h.halfLength),gp_Dir(h.axis.x,h.axis.y,h.axis.z));
                item.shape=cut(item.shape,BRepPrimAPI_MakeCylinder(axis,h.radius,2.*h.halfLength).Shape());
                inserts.push_back(std::move(item));
            }else inserts.push_back(component(p,mat));
        }
        addSet("inserts.step","P2 | bumper inserts",inserts);
        Items compartments;
        for(const auto& p:compartmentPatches(skin)){
            Mat mat=p.name=="Front storage bin"?Fabric:(p.name=="Front compartment surround"?Sill:Graphite);
            auto item=component(p,mat);
            for(auto hole:wipe::ports(p.name)){
                gp_Ax2 axis(pt(hole.center),gp_Dir(0.,0.,1.));
                item.shape=cut(item.shape,BRepPrimAPI_MakeCylinder(axis,hole.radius,115.).Shape());
            }
            if(p.name=="Front compartment surround")for(auto& shape:deckHoles()){
                BRepBuilderAPI_MakePolygon path;
                for(auto q:shape)path.Add(Point(q.x,q.y,670.));
                path.Close();
                auto tool=BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(path.Wire()).Face(),gp_Vec(0,0,188.));
                item.shape=cut(item.shape,tool);
            }
            if(p.name=="Front compartment surround"){
                for(auto& [name,outline]:deckLimits()){
                    BRepBuilderAPI_MakePolygon path;
                    for(auto q:outline)path.Add(Point(q.x,q.y,682.));
                    path.Close();
                    auto tool=BRepPrimAPI_MakePrism(BRepBuilderAPI_MakeFace(path.Wire()).Face(),gp_Vec(0,0,366.));
                    BRepAlgoAPI_Common trim(item.shape,tool);
                    if(!trim.IsDone()||trim.HasErrors())throw std::runtime_error("Cover trim failed");
                    if(name=="Bin front moulding")detailHost({name,trim.Shape(),mat},compartments);
                    else compartments.push_back({name,trim.Shape(),mat});
                }
            }else detailHost(std::move(item),compartments);
        }
        addSet("compartments.step","P2 | front storage and cabin reference surfaces",compartments);
        auto wiperHardware=screenDrive(glazingPatches(skin).front().faces.front());
        addSet("windscreen-drive.step","P2 | LHD windscreen drive study",wiperHardware);
        Items casework;
        pack_design::appendNative(casework);
        addSet("battery-housing.step","P2 | inferred 78 kWh exterior case",casework);
        Items interiorPack;
        Items disconnectStudy;
        machineParts(disconnectStudy,pack_interior::disconnect(),false);
        addSet("battery-disconnect.step","P2 | MY24 disconnect silhouettes",disconnectStudy);
        machineParts(interiorPack,pack_interior::fittings(),false);
        addSet("battery-interior.step","P2 | inferred 78 kWh module packaging",interiorPack);
        Items trim;
        trimCAD(trim);
        addSet("trim.step","P2 | mirror, pull and trim envelopes",trim);
        for(auto a:{s.front,s.rear}){
            std::string name=a.isFront?"Front ":"Rear ";
            auto rotor=disc(a);
            both(name+"replacement disc reference",rotor,Brake);
            both(name+"disc retainer",rollingShape(a,rolling::retainer()),Chrome);
            save(a.isFront?"front_disc_reference.step":"rear_disc_reference.step",
                               a.isFront?"375 x 35 | reference only":"340 x 20 | reference only",
                               {{"Replacement envelope in car coordinates R",rotor,Brake}});
        }
        Items hubs;
        for(auto a:{s.front,s.rear}){
            std::string name=a.isFront?"Front ":"Rear ";
            auto pair=[&](std::string label,Shape right,Mat mat){
                hubs.push_back({name+label+" R",right,mat});hubs.push_back({name+label+" L",left(right),mat});
            };
            pair("Wheel hub proxy",rollingShape(a,rolling::flange()),Chrome);
            pair("Joint shank",rollingShape(a,rolling::joint(a)),Graphite);
            pair("Axle washer",rollingShape(a,rolling::axleWasher()),Chrome);
            pair("Axle bolt",rollingShape(a,rolling::axleBolt()),Chrome);
            pair("Bearing envelope",rollingShape(a,rolling::bearing()),Graphite);
            for(int i=0;i<4;++i)
                pair(rolling::registerName(i),rollingShape(a,rolling::bearingScrew(i)),Chrome);
        }
        addSet("hub-references.step","P2 | schematic AWD hub stack",hubs);
        mountModules(s,addSet);
        addSet("rear-release-lights.step","P2 | estimated rear opener lamps",rearReleaseLights());
        beltModules(addSet);
        brakeCAD::modules(s,addSet);
        save("body-and-discs.step","P2 MY24 | exterior and replacement disc references",parts);
        for(auto a:{s.front,s.rear})wheelCAD(parts,a,s);
        if(s.isStock()){
            // An alternative at the same four hubs, deliberately excluded
            // from every installed assembly and wheel set.
            Items freeTyres;
            for(auto a:{s.front,s.rear}){
                auto tyre=tireCAD(a,s.isStock(),TyrePose::Free);
                std::string label=a.isFront?"Front free tyre":"Rear free tyre";
                freeTyres.push_back({label+" R",tyre,Tyre});
                freeTyres.push_back({label+" L",left(tyre),Tyre});
            }
            save("free-radius-tyres.step","P2 | nominal unloaded tyre sections",freeTyres,&s,TyrePose::Free);
        }
        save("vehicle.step","P2 MY24 | package reference",parts,&s);
    }catch(const Standard_Failure& e){
        throw std::runtime_error(std::string("OCCT: ")+e.GetMessageString());
    }
    return reports;
}
} // namespace p2
