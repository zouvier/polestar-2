// Reopen vehicle.step with XDE and section the located product instances.
// The source of the comparison is the STEP file on disk, never the input
// surface definitions or the cached rendering triangles.
#include "step-read.hpp"
#include <BRepAlgoAPI_Section.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <BRepBndLib.hxx>
#include <Bnd_Box.hxx>
#include <BRepAdaptor_Curve.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <gp_Cylinder.hxx>
#include <gp_Lin.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepTools_WireExplorer.hxx>
#include <GCPnts_QuasiUniformDeflection.hxx>
#include <STEPControl_Reader.hxx>
#include <ShapeAnalysis_FreeBounds.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Wire.hxx>
#include <TopExp_Explorer.hxx>
#include <gp_Pln.hxx>
#include <fstream>
#include <iostream>
using namespace p2;
using namespace verification;
namespace {
constexpr double seal=0.005,deflect=0.002,span=1.;
// A section plane tangent to a shaft can return a lone generator
// joined to the head outline. Keep that zero-area contact explicitly,
// outside the list of closed section regions. Never close an open
// chain by drawing an edge or perturbing the inspection station.
bool tangentGenerator(const BRepAlgoAPI_Section& section,const TopoDS_Edge& edge,
                      const gp_Pln& plane,Json& contacts){
    TopoDS_Shape face;
    if(!section.HasAncestorFaceOn1(edge,face)||face.ShapeType()!=TopAbs_FACE)return false;
    BRepAdaptor_Surface surface(TopoDS::Face(face));
    BRepAdaptor_Curve curve(edge);
    if(surface.GetType()!=GeomAbs_Cylinder||curve.GetType()!=GeomAbs_Line)return false;
    auto barrel=surface.Cylinder();
    auto dir=barrel.Axis().Direction();
    constexpr double linear=1.e-6,angular=1.e-9;
    if(std::abs(plane.Axis().Direction().Dot(dir))>angular||
       !curve.Line().Direction().IsParallel(dir,angular)||
       std::abs(plane.Distance(barrel.Location())-barrel.Radius())>linear)return false;
    auto a=curve.Value(curve.FirstParameter()),b=curve.Value(curve.LastParameter());
    for(auto p:{a,b}){
        if(plane.Distance(p)>linear||
           std::abs(gp_Lin(barrel.Axis()).Distance(p)-barrel.Radius())>linear)return false;
    }
    contacts.push_back({{"start_mm",{a.X(),a.Y(),a.Z()}},{"end_mm",{b.X(),b.Y(),b.Z()}},
                        {"radius_mm",barrel.Radius()}});
    return true;
}
// A body can end on the section plane over just part of its height.
// The section then contains the outline AND an internal edge of the
// coplanar patch. On the unfitted retry, intersect with a planar face.
// Remove an edge only when the *same topological edge* bounds two
// distinct cells of the intersection, with opposite orientations.
// No endpoint matching, guessed bridges or changes of station.
void removeInteriorEdges(const TopoDS_Shape& shape,const gp_Pln& plane,
                         Handle(TopTools_HSequenceOfShape)& edges,Json& seams){
    bool hasFace=false;
    for(TopExp_Explorer it(shape,TopAbs_FACE);it.More();it.Next()){
        BRepAdaptor_Surface s(TopoDS::Face(it.Current()));
        if(s.GetType()!=GeomAbs_Plane)continue;
        auto face=s.Plane();
        if(plane.Axis().Direction().IsParallel(face.Axis().Direction(),1.e-9)&&
           plane.Distance(face.Location())<1.e-6){hasFace=true;break;}
    }
    if(!hasFace)return;
    Bnd_Box bounds;
    BRepBndLib::Add(shape,bounds);
    if(bounds.IsVoid()||bounds.IsOpen())throw std::runtime_error("No finite planar envelope");
    double size=std::max(plane.Location().Distance(bounds.CornerMin()),
                         plane.Location().Distance(bounds.CornerMax()))+std::sqrt(bounds.SquareExtent())+1.;
    auto sheet=BRepBuilderAPI_MakeFace(plane,-size,size,-size,size).Face();
    BRepAlgoAPI_Common region(shape,sheet);
    if(!region.IsDone()||region.HasErrors()||!BRepCheck_Analyzer(region.Shape()).IsValid())
        throw std::runtime_error("Cannot verify planar section cells");
    TopTools_IndexedDataMapOfShapeListOfShape cells;
    TopExp::MapShapesAndAncestors(region.Shape(),TopAbs_EDGE,TopAbs_FACE,cells);
    for(int k=edges->Length();k>0;--k){
        const auto& edge=edges->Value(k);
        if(!cells.Contains(edge))continue;
        const auto& faces=cells.FindFromKey(edge);
        if(faces.Extent()!=2||faces.First().IsSame(faces.Last()))continue;
        auto side=[&](const TopoDS_Shape& face){
            BRepAdaptor_Surface patch(TopoDS::Face(face));
            if(patch.GetType()!=GeomAbs_Plane)return 0;
            auto support=patch.Plane();
            auto normal=plane.Axis().Direction();
            if(!normal.IsParallel(support.Axis().Direction(),1.e-9)||
               plane.Distance(support.Location())>1.e-6)return 0;
            // One face can inherit the original end cap's outward normal,
            // while the adjacent slice inherits the cutting sheet's normal.
            int sense=normal.Dot(support.Axis().Direction())<0.?-1:1;
            if(face.Orientation()==TopAbs_REVERSED)sense=-sense;
            for(TopExp_Explorer it(face,TopAbs_EDGE);it.More();it.Next()){
                if(!it.Current().IsSame(edge))continue;
                if(it.Current().Orientation()==TopAbs_FORWARD)return sense;
                if(it.Current().Orientation()==TopAbs_REVERSED)return -sense;
            }
            return 0;
        };
        if(side(faces.First())*side(faces.Last())!=-1)continue;
        BRepAdaptor_Curve curve(TopoDS::Edge(edge));
        auto a=curve.Value(curve.FirstParameter()),b=curve.Value(curve.LastParameter());
        seams.push_back({{"start_mm",{a.X(),a.Y(),a.Z()}},{"end_mm",{b.X(),b.Y(),b.Z()}},
                         {"incident_faces",2}});
        edges->Remove(k);
    }
}

Json cut(const TopoDS_Shape& shape,char axis,double station,double& maxLeak,double& maxMiss,
         int &edgeCount,bool approximate,Json& contacts,Json& seams){
    gp_Dir n(axis=='X',axis=='Y',axis=='Z');
    gp_Pln plane(gp_Pnt(n.X()*station,n.Y()*station,n.Z()*station),n);
    BRepAlgoAPI_Section section(shape,plane,false);
    section.Approximation(approximate);
    section.Build();
    if(!section.IsDone()||section.HasErrors())throw std::runtime_error("Section failure");
    Handle(TopTools_HSequenceOfShape) edges=new TopTools_HSequenceOfShape;
    Handle(TopTools_HSequenceOfShape) wires=new TopTools_HSequenceOfShape;
    for(TopExp_Explorer e(section.Shape(),TopAbs_EDGE);e.More();e.Next()){
        auto edge=TopoDS::Edge(e.Current());
        if(!tangentGenerator(section,edge,plane,contacts))edges->Append(edge);
    }
    if(!approximate&&edges->Length())removeInteriorEdges(shape,plane,edges,seams);
    Json rings=Json::array();
    if(!edges->Length())return rings;
    int available=edges->Length(),used=0;
    ShapeAnalysis_FreeBounds::ConnectEdgesToWires(edges,seal,false,wires);
    for(int k=1;k<=wires->Length();k++){
        auto wire=TopoDS::Wire(wires->Value(k));
        std::vector<gp_Pnt> loop;
        for(BRepTools_WireExplorer it(wire);it.More();it.Next()){
            auto e=it.Current();
            ++used;
            BRepAdaptor_Curve curve(e);
            GCPnts_QuasiUniformDeflection dist(curve,deflect,GeomAbs_C0);
            if(!dist.IsDone()||dist.NbPoints()<2)throw std::runtime_error("Curve sampling failure");
            std::vector<gp_Pnt> path;
            path.push_back(curve.Value(dist.Parameter(1)));
            for(int j=2;j<=dist.NbPoints();j++){
                double a=dist.Parameter(j-1),b=dist.Parameter(j);
                auto sample=[&](auto& self,double t0,double t1,int depth)->void{
                    if(depth>24)throw std::runtime_error("Parameter refinement limit");
                    double mid=(t0+t1)/2.;
                    auto p=curve.Value(t0),q=curve.Value(t1);
                    gp_Pnt center((p.XYZ()+q.XYZ())*.5);
                    if(p.Distance(q)>span||center.Distance(curve.Value(mid))>deflect){
                        self(self,t0,mid,depth+1);
                        self(self,mid,t1,depth+1);
                    }else path.push_back(q);
                };
                sample(sample,a,b,0);
            }
            if(e.Orientation()==TopAbs_REVERSED)std::reverse(path.begin(),path.end());
            if(!loop.empty()){
                maxLeak=std::max(maxLeak,loop.back().Distance(path.front()));
                loop.pop_back();
            }
            loop.insert(loop.end(),path.begin(),path.end());
        }
        if(loop.size()<4)throw std::runtime_error("Short wire");
        maxLeak=std::max(maxLeak,loop.front().Distance(loop.back()));
        if(maxLeak>seal)throw std::runtime_error("Open wire of "+std::to_string(maxLeak)+" mm");
        loop.pop_back();
        Json points=Json::array();
        for(auto p:loop){
            maxMiss=std::max(maxMiss,plane.Distance(p));
            if(axis=='X')points.push_back({p.Y(),p.Z()});
            else if(axis=='Y')points.push_back({p.X(),p.Z()});
            else points.push_back({p.X(),p.Y()});
        }
        rings.push_back(std::move(points));
    }
    if(available!=used)throw std::runtime_error("Lost section edge");
    edgeCount+=used;
    return rings;
}

struct Station{char axis;int position;};
constexpr Station planes[]={{'X',875},{'X',1810},{'X',2860},{'Z',725},{'Y',0}};
} // namespace
int main(int argc,char**argv)try{
    if(argc<2||argc>3)throw std::invalid_argument("Usage: p2_native root [output.json]");
    fs::path root=argv[1],out=argc==3?fs::path(argv[2]):root/"reports"/"native-sections.json";
    Vehicle vehicle(root);
    Json result={{"source","cad/vehicle.step"},{"units","mm"},{"coordinates",{{"X","Y,Z"},{"Z","X,Y"},{"Y","X,Z"}}},
        {"assembly",vehicle.name},{"closed_implicit",true},{"deflection_setting_mm",deflect},
        {"join_limit_mm",seal},{"max_chord_target_mm",span},{"sum_solid_volumes_mm3",vehicle.volume},
        {"internal_seams",Json::array()},{"cylindrical_tangencies",Json::array()},{"product_count",vehicle.parts.size()},{"errors",Json::array()}};
    int edgeCount=0;
    double maxLeak=0.,maxMiss=0.;
    for(auto& p:vehicle.parts){
        double a[3],b[3];
        p.bounds.Get(a[0],a[1],a[2],b[0],b[1],b[2]);
        result["products"][p.id]={{"product",p.name},{"scope",p.scope},{"volume_mm3",p.volume},
                                    {"min_mm",{a[0],a[1],a[2]}},{"max_mm",{b[0],b[1],b[2]}}};
        for(auto [axis,station]:planes){
            auto id=std::string(1,axis)+std::to_string(station);
            auto& loops=result["stations"][id][p.id]=Json::array();
            int k=axis-'X';
            if(station<a[k]||station>b[k])continue;
            std::cout<<id<<" "<<p.name<<std::flush;
            double leak=0.,miss=0.;
            auto issue=[&](const std::string& reason){
                result["errors"].push_back({{"station",id},{"id",p.id},{"detail",reason}});
                std::cout<<" FAILED "<<reason;
            };
            // The optional spline fit can discard an intersection branch
            // on a shallow moulded shelf. Retry without fitting, at the
            // identical plane, with the same edge and closure criteria.
            for(bool fit:{true,false}){
                std::string reason;
                leak=miss=0.;
                try{
                    Json contacts=Json::array(),seams=Json::array();
                    loops=cut(p.shape,axis,station,leak,miss,edgeCount,fit,contacts,seams);
                    if(!seams.empty())result["internal_seams"].push_back(
                        {{"station",id},{"id",p.id},{"segments",seams}});
                    if(!contacts.empty())result["cylindrical_tangencies"].push_back(
                        {{"station",id},{"id",p.id},{"segments",contacts}});
                }
                catch(const Standard_Failure& e){reason=e.GetMessageString();}
                catch(const std::exception& e){reason=e.what();}
                if(reason.empty())break;
                if(!fit)issue(reason);
                else result["retried_without_fit"].push_back({{"station",id},{"id",p.id},{"first_attempt",reason}});
            }
            maxLeak=std::max(maxLeak,leak);
            maxMiss=std::max(maxMiss,miss);
            std::cout<<" loops "<<loops.size()<<" join "<<leak<<" plane "<<miss<<" edges "<<edgeCount<<'\n';
        }
    }
    result["max_join_mm"]=maxLeak;
    result["max_off_plane_mm"]=maxMiss;
    result["edge_count"]=edgeCount;
    save(out,result);
    std::cerr<<"Saved native sections to "<<out<<" with "<<result["errors"].size()<<" failures\n";
    return result["errors"].empty()?0:1;
}catch(const Standard_Failure& e){std::cerr<<e.GetMessageString()<<'\n';return 2;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
