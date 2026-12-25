#pragma once
// Independent QA on the installed files. Resolve each located occurrence
// to a product label, never an order in the STEP text or topology walker.
#include "p2/config.hpp"
#include <BRepBndLib.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepGProp.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <STEPCAFControl_Reader.hxx>
#include <TDataStd_Name.hxx>
#include <TDocStd_Document.hxx>
#include <TopExp_Explorer.hxx>
#include <XCAFApp_Application.hxx>
#include <XCAFDoc_DocumentTool.hxx>
#include <XCAFDoc_ShapeTool.hxx>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>

namespace verification {
using namespace p2;
inline Json read(const fs::path& path){
    std::ifstream in(path);
    if(!in)throw std::runtime_error("Cannot open "+path.string());
    return Json::parse(in);
}
inline std::string nameOf(const TDF_Label& label){
    Handle(TDataStd_Name) name;
    if(!label.FindAttribute(TDataStd_Name::GetID(),name))
        throw std::runtime_error("Missing STEP product label");
    return TCollection_AsciiString(name->Get(),'?').ToCString();
}
struct Item {
    std::string name;
    std::string id;
    std::string scope;
    TopoDS_Shape shape;
    Bnd_Box bounds;
    double volume{};
};
struct Vehicle {
    std::string name;
    std::vector<Item> parts;
    double volume{},reportedVolume{};
    explicit Vehicle(const fs::path& root){
        auto file=root/"cad"/"vehicle.step";
        auto info=read(root/"reports"/"parts.json");
        auto report=read(root/"reports"/"step.json");
        Json expected;
        std::map<std::string,const Json*> catalog;
        std::set<std::string> products;
        for(const auto& f:report)if(f.at("file")==file.filename().string())expected=f;
        if(!expected.at("valid").get<bool>())throw std::runtime_error("Failed generation report");
        reportedVolume=expected.at("sum_solid_volumes_mm3").get<double>();
        for(const auto& k:expected.at("products")){
            if(!products.insert(k.get<std::string>()).second)throw std::runtime_error("Duplicate reported STEP product");
        }
        for(auto& p:info.at("components")){
            if(!p.contains("native_step")||p.at("native_step").is_null())continue;
            auto key=p.at("native_step").at("product").get<std::string>();
            if(!catalog.emplace(key,&p).second)throw std::runtime_error("Ambiguous product "+key);
        }
        if(products.size()!=catalog.size()||catalog.empty())
            throw std::runtime_error("Native STEP catalogue entries do not match the manifest");
        std::cerr<<"Opening "<<file<<" with "<<catalog.size()<<" product records\n";
        auto app=XCAFApp_Application::GetApplication();
        Handle(TDocStd_Document) doc;
        app->NewDocument("MDTV-XCAF",doc);
        {
            STEPCAFControl_Reader reader;
            reader.SetNameMode(true);
            if(reader.ReadFile(file.string().c_str())!=IFSelect_RetDone||!reader.Transfer(doc))
                throw std::runtime_error("Cannot transfer STEP assembly");
        }
        auto tool=XCAFDoc_DocumentTool::ShapeTool(doc->Main());
        TDF_LabelSequence roots,children;
        tool->GetFreeShapes(roots);
        if(roots.Length()!=1||!tool->GetComponents(roots.Value(1),children,false))
            throw std::runtime_error("Expected one vehicle assembly");
        name=nameOf(roots.Value(1));
        if(name!=expected.at("assembly").get<std::string>())throw std::runtime_error("Unexpected assembly label "+name);
        for(int i=1;i<=children.Length();++i){
            const auto& instance=children.Value(i);
            TDF_Label def;
            if(!tool->GetReferredShape(instance,def))throw std::runtime_error("Missing product reference");
            Item p;
            p.name=nameOf(def);
            if(!products.erase(p.name)||!catalog.contains(p.name))
                throw std::runtime_error("Unexpected STEP product "+p.name);
            const auto& component=*catalog.at(p.name);
            p.id=component.at("component_id").get<std::string>();
            p.scope=component.at("native_step").at("scope").get<std::string>();
            p.shape=tool->GetShape(instance);
            if(p.shape.IsNull()||!BRepCheck_Analyzer(p.shape).IsValid())
                throw std::runtime_error("Invalid located product "+p.name);
            TopExp_Explorer solids(p.shape,TopAbs_SOLID);
            if(!solids.More())throw std::runtime_error("No solid in "+p.name);
            solids.Next();
            if(solids.More())throw std::runtime_error("More than one solid in "+p.name);
            BRepBndLib::AddOptimal(p.shape,p.bounds,false,false);
            GProp_GProps props;
            BRepGProp::VolumeProperties(p.shape,props,1.e-6,true);
            p.volume=props.Mass();
            if(!(p.volume>0.))throw std::runtime_error("Nonpositive signed volume "+p.name);
            volume+=p.volume;
            parts.push_back(std::move(p));
        }
        app->Close(doc);
        if(!products.empty()||parts.size()!=expected.at("solids").get<size_t>())
            throw std::runtime_error("Missing STEP products");
        if(std::abs(volume-reportedVolume)>std::max(1.e-2,reportedVolume*1.e-9))
            throw std::runtime_error("Reopened volume no longer matches the assembly report");
        std::cerr<<"Matched "<<parts.size()<<" located, valid STEP products by label\n";
    }
};
inline void save(const fs::path& path,const Json& obj){
    auto staging=path.string()+".partial";
    std::ofstream out(staging);
    out.exceptions(std::ios::badbit|std::ios::failbit);
    out<<obj.dump()<<'\n';
    out.close();
    fs::rename(staging,path);
}
} // namespace verification
