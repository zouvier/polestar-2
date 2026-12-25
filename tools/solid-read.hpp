#pragma once
// Shared readback for native AP214 products, standalone and in assemblies.
#include "step-read.hpp"
#include <BRep_Tool.hxx>
#include <TopExp.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <algorithm>
#include <array>
#include <cmath>

namespace verification {
inline void checkSolid(bool ok,const std::string& message){
    if(!ok)throw std::runtime_error(message);
}
struct Document {
    Handle(XCAFApp_Application) application;
    Handle(TDocStd_Document) doc;
    Handle(XCAFDoc_ShapeTool) tool;
    TDF_Label root;
    explicit Document(const fs::path& file):application(XCAFApp_Application::GetApplication()){
        application->NewDocument("MDTV-XCAF",doc);
        STEPCAFControl_Reader reader;
        reader.SetNameMode(true);
        reader.SetColorMode(true);
        checkSolid(reader.ReadFile(file.string().c_str())==IFSelect_RetDone&&reader.Transfer(doc),
            "STEP read failed: "+file.string());
        tool=XCAFDoc_DocumentTool::ShapeTool(doc->Main());
        TDF_LabelSequence free;
        tool->GetFreeShapes(free);
        checkSolid(free.Length()==1,"Expected one free shape in "+file.string());
        root=free.Value(1);
    }
    ~Document(){application->Close(doc);}
    Document(const Document&)=delete;
};
inline int count(const TopoDS_Shape& shape,TopAbs_ShapeEnum what){
    TopTools_IndexedMapOfShape entities;
    TopExp::MapShapes(shape,what,entities);
    return entities.Extent();
}
struct Solid {
    std::array<double,6> limits{};
    std::array<int,5> topology{};
    gp_Pnt centroid;
    double volume{};
    std::vector<gp_Pnt> vertices;
    explicit Solid(const TopoDS_Shape& shape){
        checkSolid(!shape.IsNull()&&BRepCheck_Analyzer(shape).IsValid(),"Invalid product");
        topology={count(shape,TopAbs_SOLID),count(shape,TopAbs_SHELL),
                  count(shape,TopAbs_FACE),count(shape,TopAbs_WIRE),count(shape,TopAbs_EDGE)};
        checkSolid(topology.front()==1,"Expected one solid");
        GProp_GProps props;
        BRepGProp::VolumeProperties(shape,props,1.e-6,true);
        volume=props.Mass();
        checkSolid(std::isfinite(volume)&&volume>0.,"Invalid signed volume");
        centroid=props.CentreOfMass();
        Bnd_Box box;
        BRepBndLib::AddOptimal(shape,box,false,false);
        box.Get(limits[0],limits[1],limits[2],limits[3],limits[4],limits[5]);
        TopTools_IndexedMapOfShape vs;
        TopExp::MapShapes(shape,TopAbs_VERTEX,vs);
        for(int i=1;i<=vs.Extent();++i)vertices.push_back(BRep_Tool::Pnt(TopoDS::Vertex(vs(i))));
        auto less=[](const gp_Pnt& a,const gp_Pnt& b){return a.X()<b.X();};
        std::sort(vertices.begin(),vertices.end(),less);
    }
    // Search in a thin X slab, then test full Euclidean distance.
    double delta(const Solid& other)const{
        double maximum=0.;
        for(auto& v:vertices){
            auto it=std::lower_bound(other.vertices.begin(),other.vertices.end(),v.X()-.001,
                [](const gp_Pnt& p,double d){return p.X()<d;});
            double nearest=1.;
            for(;it!=other.vertices.end()&&it->X()<=v.X()+.001;++it){
                nearest=std::min(nearest,it->SquareDistance(v));
                if(nearest==0.)break;
            }
            maximum=std::max(maximum,nearest);
        }
        return std::sqrt(maximum);
    }
};
} // namespace verification
