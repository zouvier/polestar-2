// Write one installed component per file from an exchanged XDE assembly.
// The delivered assemblies use identity occurrences. Fail on a moved
// occurrence instead of silently exporting its unlocated definition.
#include "solid-read.hpp"
#include "product-records.hpp"
#include <zlib.h>
#include <OSD_ThreadPool.hxx>
#include <algorithm>
#include <cmath>
#include <cctype>
#include <array>

using namespace p2;
using namespace verification;
namespace {
void require(bool ok,const std::string& message){
    if(!ok)throw std::runtime_error(message);
}
std::string safe(std::string name){
    require(!name.empty()&&name.front()!='.'&&name.size()<177&&
        std::all_of(name.begin(),name.end(),[](unsigned char c){
            return std::isalnum(c)||c=='-'||c=='_'||c=='.';
        }),"Invalid component path element");
    return name;
}
uint32_t checksum(const fs::path& file){
    std::ifstream in(file,std::ios::binary);
    std::array<unsigned char,65536> bytes{};
    uint32_t crc=0;
    while(in){
        in.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
        crc=uint32_t(crc32(crc,bytes.data(),uInt(in.gcount())));
    }
    require(in.eof()&&!in.bad(),"Error checking "+file.string());
    return crc;
}
Json exportOne(ProductRecords& records,const TDF_Label& label,const TopoDS_Shape& placed,const fs::path& target){
    const auto name=nameOf(label);
    require(!fs::exists(target),"Refusing to overwrite "+target.string());
    Solid source(placed);
    auto entities=records.write(name,target);
    Document single(target);
    require(nameOf(single.root)==name,"Product label changed on readback");
    Solid check(single.tool->GetShape(single.root));
    require(check.topology==source.topology&&check.vertices.size()==source.vertices.size(),
            "Product topology changed on readback");
    double bound=0.;
    for(size_t j=0;j<6;++j)bound=std::max(bound,std::abs(source.limits[j]-check.limits[j]));
    double centroid=source.centroid.Distance(check.centroid);
    double delta=std::max(source.delta(check),check.delta(source));
    double volume=std::abs(source.volume-check.volume);
    require(delta<=1.e-4&&bound<=1.e-3&&centroid<=1.e-4&&volume<=std::max(1.e-5,source.volume*1.e-8),
        "Changed geometry in "+name+" (limit "+std::to_string(bound)+" centroid "+std::to_string(centroid)+
        " vertex "+std::to_string(delta)+" volume "+std::to_string(volume)+")");
    return {{"product",name},{"entities",entities},{"bytes",fs::file_size(target)},
        {"crc32",checksum(target)},{"faces",check.topology[2]},{"shells",check.topology[1]},
        {"vertices",check.vertices.size()},{"bounds_mm",check.limits},{"volume_mm3",check.volume},
        {"volume_delta_mm3",volume},{"max_vertex_delta_mm",delta},
        {"centroid_delta_mm",centroid},{"max_bound_delta_mm",bound}};
}
using Keys=std::map<std::string,std::string>;
void process(const fs::path& input,const fs::path& output,const std::string& layer,
             const std::string& file,Keys planned,const Json& expected,Json& rows){
    std::cerr<<"Opening "<<file<<" for "<<planned.size()<<" products\n";
    fs::create_directories(output/layer);
    Document assembly(input/"cad"/file);
    require(expected.at("valid").get<bool>()&&nameOf(assembly.root)==expected.at("assembly").get<std::string>(),
        "Assembly does not match generation report");
    ProductRecords records(input/"cad"/file);
    TDF_LabelSequence labels;
    require(assembly.tool->GetComponents(assembly.root,labels,false),"Not an assembly");
    auto names=expected.at("products").get<std::set<std::string>>();
    require(size_t(labels.Length())==names.size(),"Unexpected assembly size");
    for(int i=1;i<=labels.Length();++i){
        TDF_Label definition;
        const auto& occurrence=labels.Value(i);
        require(assembly.tool->GetReferredShape(occurrence,definition),"Missing product definition");
        auto title=nameOf(definition);
        require(names.erase(title)>0,"Unknown or duplicate product "+title);
        auto selected=planned.find(title);
        if(selected==planned.end())continue;
        auto id=selected->second;
        auto relative=fs::path(layer)/(id+".step");
        try{
            auto placed=assembly.tool->GetShape(occurrence);
            auto row=exportOne(records,definition,placed,output/relative);
            row["source"]="cad/"+file;
            row["path"]=relative.generic_string();
            rows[layer][id]=std::move(row);
        }catch(const std::exception& e){
            throw std::runtime_error(id+": "+e.what());
        }
        planned.erase(selected);
        if(rows[layer].size()%100==0)std::cerr<<layer<<" "<<rows[layer].size()<<" read back\n";
    }
    require(planned.empty()&&names.empty(),"Missing native component");
    std::cerr<<"Verified "<<rows[layer].size()<<" single-product files in "<<layer<<"\n";
}
} // namespace
int main(int argc,char**argv)try{
    if(argc!=3&&argc!=4){
        std::cerr<<"Usage: p2_products MODEL NEW_DIRECTORY [stock-group.step]\n";
        return 2;
    }
    OSD_ThreadPool::DefaultPool(1);
    fs::path input=argv[1],output=argv[2];
    std::string only=argc==4?safe(argv[3]):"";
    auto parts=read(input/"reports"/"parts.json");
    auto steps=read(input/"reports"/"step.json");
    std::map<std::string,Json> metadata;
    for(auto& group:steps)metadata.emplace(group.at("file").get<std::string>(),group);
    const auto primary=safe(parts.at("wheel").get<std::string>());
    auto stock=only.empty()?"vehicle.step":only;
    Keys keys;
    auto add=[&](const std::string& id,const Json& ref,const std::string& limit){
        if(ref.at("scope")!="component")return;
        if(!limit.empty()&&ref.at("file")!="cad/"+limit)return;
        require(keys.emplace(ref.at("product").get<std::string>(),safe(id)).second,"Duplicate product");
    };
    for(auto& p:parts.at("components"))if(p.contains("native_step"))
        add(p.at("component_id").get<std::string>(),p.at("native_step"),only);
    require(!keys.empty()&&metadata.contains(stock),"No matching stock products");
    require(!fs::is_symlink(output)&&fs::create_directory(output),"Use a new output directory");
    Json rows=Json::object();
    process(input,output,primary,stock,std::move(keys),metadata.at(stock),rows);
    if(only.empty()&&parts.contains("alternate_wheel_step")){
        for(auto& [layer,refs]:parts.at("alternate_wheel_step").items()){
            keys.clear();
            std::string file=safe(layer)+"-wheels.step";
            for(auto& [id,ref]:refs.items())add(id,ref,file);
            if(!keys.empty())process(input,output,layer,file,std::move(keys),metadata.at(file),rows);
        }
    }
    save(output/"index.json",{{"units","mm"},{"fit_verified",false},{"selection",only.empty()?"all":only},{"layers",rows}});
    return 0;
}catch(const Standard_Failure& e){
    std::cerr<<"STEP readback: "<<e.GetMessageString()<<"\n";return 1;
}catch(const std::exception& e){
    std::cerr<<e.what()<<"\n";return 1;
}
