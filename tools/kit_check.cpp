// Independent XDE import of the issued AP214 assembly. Match every occurrence
// by definition label AND stable part ID. Reopen source native geometry or
// test every directed face against the original faceted product's STL.
#include "solid-read.hpp"
#include "faceted/verify.hpp"
#include <OSD_ThreadPool.hxx>
#include <Standard_Failure.hxx>

using namespace verification;
namespace {
Json native(const Json& input,const TopoDS_Shape& located){
    Document product(input.at("step").get<std::string>());
    checkSolid(!product.tool->IsAssembly(product.root)&&nameOf(product.root)==input.at("product").get<std::string>(),
               "Incorrect single STEP product");
    Solid original(product.tool->GetShape(product.root)),copy(located);
    checkSolid(copy.topology==original.topology&&copy.vertices.size()==original.vertices.size(),
               "Changed topology");
    double bound=0;
    for(int i=0;i<6;++i)bound=std::max(bound,std::abs(copy.limits[i]-original.limits[i]));
    const double centroid=copy.centroid.Distance(original.centroid);
    const double vertex=std::max(original.delta(copy),copy.delta(original));
    const double volume=std::abs(original.volume-copy.volume);
    checkSolid(bound<=1.e-3&&centroid<=1.e-4&&vertex<=1.e-4&&volume<=std::max(1.e-5,original.volume*1.e-8),
               "Native geometry moved or changed");
    return {{"faces",copy.topology[2]},{"vertices",copy.vertices.size()},{"volume_mm3",copy.volume},
            {"bound_delta_mm",bound},{"centroid_delta_mm",centroid},{"vertex_delta_mm",vertex},
            {"volume_delta_mm3",volume}};
}
Json faceted(const Json& input,const TopoDS_Shape& placed){
    auto m=facet::load(input.at("stl").get<std::string>());
    auto r=facet::compare(m,placed);
    return {{"faces",r.faces},{"vertices",r.vertices},{"volume_mm3",r.volume},{"bound_delta_mm",r.boxDelta},
            {"vertex_delta_mm",r.maxDelta},{"volume_delta_mm3",std::abs(r.inputVolume-r.volume)}};
}
void check(const Json& plan,const fs::path& file){
    std::map<std::string,const Json*> expected;
    for(const auto& p:plan.at("parts"))
        checkSolid(expected.emplace(p.at("product").get<std::string>(),&p).second,"Duplicate product");
    Document assembly(file);
    TDF_LabelSequence children;
    checkSolid(nameOf(assembly.root)==plan.at("name").get<std::string>()&&
               assembly.tool->GetComponents(assembly.root,children,false)&&
               size_t(children.Length())==expected.size(),"Assembly label or member count changed");
    Json data=Json::object();
    for(int i=1;i<=children.Length();++i){
        const auto& occ=children.Value(i);
        TDF_Label def;
        checkSolid(assembly.tool->GetReferredShape(occ,def)&&!assembly.tool->IsAssembly(def),
                   "Missing product definition or unexpected nesting");
        auto title=nameOf(def);
        checkSolid(expected.contains(title),"Unexpected STEP product "+title);
        const Json& item=*expected.at(title);
        auto id=item.at("id").get<std::string>();
        checkSolid(!data.contains(id)&&nameOf(occ)==id,"Changed occurrence ID "+nameOf(occ)+" for "+id);
        auto transform=assembly.tool->GetLocation(occ).Transformation();
        for(int a=1;a<=3;++a)for(int b=1;b<=4;++b)
            checkSolid(std::abs(transform.Value(a,b)-(a==b?1.:0.))<1.e-10,"Moved occurrence "+id);
        auto shape=assembly.tool->GetShape(occ);
        try{
            data[id]=item.at("representation")=="native"?native(item,shape):faceted(item,shape);
        }catch(const std::exception& e){throw std::runtime_error(id+": "+e.what());}
        expected.erase(title);
    }
    checkSolid(expected.empty(),"Missing assembly product");
    std::cout<<"RESULT "<<data.dump()<<"\n";
}
} // namespace

int main(int argc,char** argv)try{
    if(argc!=2)throw std::runtime_error("Expected one STEP assembly and a plan on standard input.");
    OSD_ThreadPool::DefaultPool(1)->SetNbDefaultThreadsToLaunch(1);
    check(Json::parse(std::cin),argv[1]);
    return 0;
}catch(const Standard_Failure& e){
    std::cerr<<"OCCT: "<<e.GetMessageString()<<"\n";
    return 1;
}catch(const std::exception& e){
    std::cerr<<"p2_kit_check: "<<e.what()<<"\n";
    return 1;
}
