#include "dxf.hpp"
#include "p2/contact.hpp"
#include "p2/assembly.hpp"
#include "part-numbers.hpp"
#include <manifold/cross_section.h>
#include <fstream>
#include <iomanip>
#include <algorithm>
#include <stdexcept>

namespace p2 {
namespace {
void createParent(const fs::path& path) {
    if(path.has_parent_path())fs::create_directories(path.parent_path());
}
std::string quote(std::string value){
    std::string out="\"";
    for(char c:value){
        if(c=='"')out+=c;
        out+=c;
    }
    return out+'"';
}
void doorSample(const fs::path& folder,const Model& car) {
    // A rectangular sample from the actual two skins. Keep both in the
    // same rigid frame. No mid-gap union or extra bracing in the files.
    const V start{2370,-940,697},size{150,110,100};
    auto window=box(start+size*.5,size);
    Model specimen;
    fs::create_directories(folder);
    for(auto p:car.parts){
        if(p.group!="Panels"||(p.name!="Front door L"&&p.name!="Rear door L"))continue;
        p.solid=checked((exchangeMesh(p)^window).Translate(-start).WithPrecision(1.e-6).RemoveDegenerates(),p.name);
        if(p.solid.Decompose().size()!=1)throw std::logic_error("Fragmented door sample");
        writeStl(folder/(fileId(p.name)+".stl"),p.solid);
        specimen.parts.push_back(p);
    }
    if(specimen.parts.size()!=2)throw std::logic_error("Missing door skin for sample");
    const auto& a=specimen.parts[0].solid;
    const auto& b=specimen.parts[1].solid;
    auto gap=a.MinGap(b,20.);
    if(!(gap>0.&&gap<20.))throw std::runtime_error("Door sample edges cannot be resolved");
    writeAssembly3mf(folder/"both-edges-mm.3mf",specimen);
    writeSectionSet(folder/"mid-height.dxf",specimen,'z',size.z*.5);
    writeJson(folder/"origin.json",{{"scale",1},{"units","mm"},{"vehicle_point_equals_print_point_plus_mm",{start.x,start.y,start.z}},
        {"crop_spans_mm",{size.x,size.y,size.z}},{"members",{specimen.parts[0].name,specimen.parts[1].name}},
        {"digital_minimum_separation_mm",gap},{"fit_verified",false},
        {"purpose","Two real crops of the reconstructed skins. Gap, fold radii and wall gauges are model choices. Preserve relative placement to compare edges."}});
}
// Each native product appears in at most one focused file, and in
// vehicle.step. Keep the focused file when possible. Cross-check against
// reopened products so a label change cannot silently drop an association.
struct NativeProducts {
    std::map<std::string,std::string> files;
    std::set<std::string> seen;
    NativeProducts(const Json& cad,const std::string& id,bool complete){
        const std::string wheels=id+"-wheels.step";
        auto add=[&](const Json& file,bool replace){
            for(std::string label:file.at("products")){
                if(!files.emplace(label,file.at("file").get<std::string>()).second){
                    if(!replace)throw std::runtime_error("Duplicate STEP product "+label);
                    files.at(label)=file.at("file");
                }
            }
        };
        if(complete)for(auto& rec:cad)if(rec.at("file")=="vehicle.step")add(rec,false);
        for(auto& rec:cad){
            auto f=rec.at("file").get<std::string>();
            if(f==wheels){add(rec,complete);continue;}
            if(!complete||f.ends_with("-wheels.step")||f=="vehicle.step"||
               f=="layout.step"||f=="base-envelope.step"||f=="free-radius-tyres.step"||
               f.ends_with("_disc_reference.step"))continue;
            for(std::string label:rec.at("products")){
                auto& target=files.at(label);
                if(target=="vehicle.step"||target=="body-and-discs.step")target=f;
            }
        }
    }
    Json link(const Part& p){
        std::string label=p.name,kind="component";
        if(p.name.find(" replacement disc ")!=std::string::npos)
            label.insert(label.size()-2," reference");
        else if(p.group.ends_with(" wheels")&&(p.name.find(" tyre ")!=std::string::npos||
                                                p.name.find(" acoustic strip ")!=std::string::npos)){
            label.insert(label.size()-2," section proxy");kind="tyre section";
        }else if(p.group=="Handles"&&p.name.find(" pull ")!=std::string::npos)kind="envelope";
        auto it=files.find(label);
        if(it==files.end())return nullptr;
        if(!seen.insert(label).second&&kind!="envelope")
            throw std::runtime_error("Ambiguous STEP association "+label);
        return {{"file","cad/"+it->second},{"product",label},{"scope",kind}};
    }
    void check()const{
        for(auto& [label,file]:files)if(!seen.contains(label))
            throw std::runtime_error("Unmapped product "+file+" | "+label);
    }
};
} // namespace

void writeComponents(const fs::path& root,const Model& full,bool exportMeshes,
                     const Json& cad,const std::string& selected,
                     const std::map<std::string,Model>& otherWheels) {
    NativeProducts native(cad,selected,true);
    const fs::path parts=root/"parts";
    fs::create_directories(parts);
    fs::create_directories(root/"reports");
    const auto numbers=Json::parse(referenceData());
    std::map<std::string,const Json*> byId;
    for(const auto& group:numbers.at("components")){
        if(group.value("wheel",selected)!=selected)continue;
        for(std::string id:group.at("ids"))
            if(!byId.emplace(id,&group).second)throw std::logic_error("Repeated reference group "+id);
    }
    std::ofstream csv(parts/"parts.csv");
    csv.exceptions(std::ios::badbit|std::ios::failbit);
    csv<<"component_id,assembly_id,assembly,component,class,role,primary,finish,triangles,shells,"
          "min_x_mm,min_y_mm,min_z_mm,max_x_mm,max_y_mm,max_z_mm,area_mm2,volume_mm3,stl,evidence,fit_verified,step_file,step_product,step_scope,"
          "oe_manufacturer_status,part_numbers,reference_applicability,reference_sources\n";
    csv<<std::fixed<<std::setprecision(6);
    Json list=Json::array();
    std::set<std::string> ids;
    Catalogue c;
    for(auto& part:full.parts){
        auto id=c.next(part);
        if(!ids.insert(id).second)throw std::logic_error("Duplicate part ID "+id);
        auto entry=component(part,id);
        std::string status="unknown",codes,scope,links;
        entry["references"]=Json::array();
        if(auto it=byId.find(id);it!=byId.end()){
            const auto& group=*it->second;
            entry["references"]=group.at("references");
            entry["reference_applicability"]=scope=group.at("applicability").get<std::string>();
            std::set<std::string> cited;
            for(const auto& ref:group.at("references")){
                auto type=ref.at("type").get<std::string>();
                // Match the viewer regardless of the order of alternatives.
                // Supplier IDs and hardware markings do not identify an OE part.
                if(type=="oe"||type=="manufacturer"){
                    auto level=ref.at("status").get<std::string>();
                    if(level=="known"||status=="unknown"||(level=="candidate"&&status=="possible"))
                        status=level;
                }
                if(!codes.empty())codes+=" | ";
                codes+=type+" "+ref.at("number").get<std::string>();
                for(std::string alias:ref.value("aliases",Json::array()))codes+=" / "+alias;
                for(std::string key:ref.at("sources")){
                    const auto& url=numbers.at("sources").at(key).at(1).get_ref<const std::string&>();
                    if(!cited.insert(url).second)continue;
                    if(!links.empty())links+=" | ";
                    links+=url;
                }
            }
        }
        entry["oe_manufacturer_status"]=status;
        auto a=classify(part);
        std::string group=fileId(a.title),path;
        auto m=exchangeMesh(part);
        auto info=inspectMesh(m);
        entry["geometry"]=info;
        entry["finish"]=finish(part.mat).name;
        entry["individual_stl"]=exportMeshes;
        if(exportMeshes){
            path=(fs::path("parts")/"stl"/group/(id+".stl")).generic_string();
            createParent(root/path);
            entry["stl_crc32"]=writeStlChecked(root/path,m);
            entry["stl"]=path;
        }
        auto step=native.link(part);
        if(!step.is_null())entry["native_step"]=step;
        list.push_back(entry);
        csv<<id<<','<<group<<','<<quote(a.title)<<','<<quote(part.name)<<','<<quote(part.group)<<','
           <<a.role<<','<<(a.bodyPart?"true":"false")<<','<<quote(finish(part.mat).name)<<','
           <<m.NumTri()<<','<<info.at("shells")<<',';
        for(auto p:{low(m),high(m)})csv<<p.x<<','<<p.y<<','<<p.z<<',';
        csv<<m.SurfaceArea()<<','<<m.Volume()<<','<<path<<','<<quote(part.basis)<<",false,";
        if(!step.is_null())csv<<step.at("file").get<std::string>()<<','<<quote(step.at("product").get<std::string>())<<','<<step.at("scope").get<std::string>();
        else csv<<",,";
        csv<<','<<status<<','<<quote(codes)<<','<<quote(scope)<<','<<quote(links)<<"\n";
    }
    csv.close();
    native.check();
    Json alternate=Json::object(),wheelMeshes=Json::object();
    for(auto& [id,model]:otherWheels){
        NativeProducts other(cad,id,false);
        Catalogue names;
        auto& records=alternate[id]=Json::object();
        for(auto& part:model.parts){
            auto key=names.next(part);
            if(exportMeshes){
                auto file=fs::path("parts")/"wheels"/id/(key+".stl");
                createParent(root/file);
                wheelMeshes[id][key]={{"stl",file.generic_string()},{"finish",finish(part.mat).name},
                    {"stl_crc32",writeStlChecked(root/file,exchangeMesh(part))}};
            }
            auto link=other.link(part);
            if(!link.is_null())records[key]=std::move(link);
        }
        other.check();
    }
    Json optional=Json::array(),service=Json::array();
    for(const auto& kit:numbers.at("kits")){
        (kit.value("service",false)?service:optional).push_back(kit);
    }
    writeJson(root/"reports"/"parts.json",{{"units","mm"},{"axes","+X rearward, +Y vehicle right, +Z up"},
        {"reference_sources",numbers.at("sources")},
        {"optional_kits",std::move(optional)},{"service_kits",std::move(service)},
        {"reference_only",numbers.at("standalone")},
        {"origin","Front plane, car center plane, nominal ground"},{"fit_verified",false},{"wheel",selected},{"component_count",full.parts.size()},{"alternate_wheel_step",std::move(alternate)},
        {"alternate_wheel_stl",std::move(wheelMeshes)},{"components",std::move(list)}});
    if(exportMeshes){
        doorSample(parts/"door-gap-proof",full);
        writeAssembly3mf(parts/"P2-assembled-mm.3mf",full);
    }
}
void extract(const fs::path& out,const Model& full,const std::string& id,bool assembly,double scale){
    if(!std::isfinite(scale)||scale<=0.)throw std::invalid_argument("Invalid scale");
    Model picked;Catalogue catalogue;
    for(auto& p:full.parts){
        auto key=catalogue.next(p);
        if((assembly?fileId(classify(p).title):key)==id)picked.parts.push_back(p);
    }
    if(picked.parts.empty())throw std::invalid_argument("Unknown selection "+id+". Check parts/parts.csv");
    if(!assembly&&picked.parts.size()!=1)throw std::logic_error("Component ID is ambiguous");
    auto ext=out.extension();
    if(ext==".stl"){
        if(picked.parts.size()!=1)throw std::invalid_argument("Use .3mf or .glb to keep separate pieces");
        createParent(out);
        writeStl(out,exchangeMesh(picked.parts[0]),scale);
    }else if(ext==".3mf"){
        createParent(out);
        writeAssembly3mf(out,picked,scale);
    }else if(ext==".glb"){
        if(scale!=1.)throw std::invalid_argument("GLB inspection assets always use the full model scale");
        createParent(out);
        writeGlb(out,picked);
    }else throw std::invalid_argument("Expected a .stl, .3mf or .glb output");
}

static void writeContours(const fs::path& out,char axis,double station,
                          const std::map<std::string,std::vector<Poly>>& contours){
    if(contours.empty())throw std::invalid_argument("Section misses the selection");
    createParent(out);
    std::ofstream f(out);
    f.exceptions(std::ios::badbit|std::ios::failbit);
    f<<std::fixed<<std::setprecision(8)
     <<"999\nP2 component sections in mm at "<<axis<<"="<<station<<". Reconstructed, fit unverified.";
    std::vector<std::string> layers;
    for(const auto& c:contours)layers.push_back(c.first);
    dxf::layers(f,layers);
    for(const auto& [tag,rings]:contours)for(const auto& raw:rings){
        try{writeDxfLoop(f,raw,axis,tag);}
        catch(const std::exception& e){throw std::runtime_error(out.filename().string()+" / "+tag+" / "+e.what());}
    }
    f<<"0\nENDSEC\n0\nEOF\n";
    f.close();
}

void contact::section(const fs::path& out,const contact::Selection& selection,char axis,double station){
    if(axis!='x'&&axis!='y'&&axis!='z')throw std::invalid_argument("Section axis must be x, y or z");
    const int k=axis-'x';
    std::map<std::string,std::vector<Poly>> contours;
    for(auto& [id,p]:selection.members){
        if(p.low[k]>station||p.high[k]<station)continue;
        auto loops=sections(p.solid(),axis,station);
        if(!loops.empty())contours.emplace(id,std::move(loops));
    }
    writeContours(out,axis,station,contours);
}

Json contact::pairSection(const fs::path& file,const std::string& id,const Solid& block,
                          const Solid& host,V a,V b,std::size_t maxPoints){
    if(id=="test-block")throw std::invalid_argument("Duplicate section layer");
    contact::Selection sel;
    sel.members.emplace(id,contact::Member{host,low(host),high(host),{}});
    sel.members.emplace("test-block",contact::Member{block,low(block),high(block),{}});
    std::size_t count=0;
    V u{1.,0.,0.};
    if(std::abs((a-b).y)>1.e-9){
        u=normalize(V{a.x-b.x,a.y-b.y,0.});
        if(u.x<0.)u=-u;
    }
    V n{-u.y,u.x,0.};
    const double y=dot(b,n);
    const manifold::mat3x4 rotate{{u.x,n.x,0.},{u.y,n.y,0.},{0.,0.,1.},{0.,0.,0.}};
    Json cut={{"axes",u.y==0.?"XZ":"UZ"},{"horizontal",{u.x,u.y,0.}},
              {"normal",{n.x,n.y,0.}},{"station_mm",y},{"component_id",id}};
    if(u.y==0.)cut["y_mm"]=y;
    std::vector<manifold::CrossSection> slices;
    for(auto& [name,part]:sel.members){
        if(u.y!=0.){
            auto s=part.solid().Transform(rotate);
            part={s,low(s),high(s),{}};
        }
        Json loops=Json::array();
        auto w=name=="test-block"?a:b;
        const P witness{dot(w,u),-w.z};
        double deviation=1.e30;
        auto rings=sections(part.solid(),'y',y);
        if(maxPoints)slices.emplace_back(rings);
        for(auto& poly:rings){
            count+=poly.size();
            if(maxPoints&&count>maxPoints)return nullptr;
            Json loop=Json::array();
            P prev=poly.back();
            for(auto p:poly){
                loop.push_back({p.x,-p.y});
                P e=p-prev;
                double t=dot(e,e)>0.?std::clamp(dot(witness-prev,e)/dot(e,e),0.,1.):0.;
                deviation=std::min(deviation,length(witness-(prev+e*t)));
                prev=p;
            }
            loops.push_back(std::move(loop));
        }
        // A one-point tangency does not necessarily define a closed
        // section. Preserve the original 3D witness without moving it.
        if(loops.empty()||deviation>.00001)return nullptr;
        cut[name=="test-block"?"block":"component"]=std::move(loops);
    }
    if(slices.size()==2){
        auto common=(slices.front()^slices.back()).ToPolygons();
        Json loops=Json::array();
        for(const auto& ring:common){
            count+=ring.size();
            if(count>maxPoints)return nullptr;
            Json path=Json::array();
            for(auto p:ring)path.push_back({p.x,-p.y});
            loops.push_back(std::move(path));
        }
        cut["shared"]=std::move(loops);
    }
    contact::section(file,sel,'y',y);
    cut["file"]=file.filename().string();

    return cut;
}

void writeSectionSet(const fs::path& out,const Model& full,char axis,double station){
    if(axis!='x'&&axis!='y'&&axis!='z')throw std::invalid_argument("Section axis must be x, y or z");
    const int k=axis-'x';
    std::map<std::string,std::vector<Poly>> contours;
    Catalogue names;
    for(auto& p:full.parts){
        auto id=names.next(p);
        if(low(p.solid)[k]>station||high(p.solid)[k]<station)continue;
        auto loops=sections(exchangeMesh(p),axis,station);
        if(!loops.empty())contours.emplace(id,std::move(loops));
    }
    writeContours(out,axis,station,contours);
}
void writeWheelSections(const fs::path& directory,const Model& layer,const Setup& setup){
    if(!setup.isStock())return;
    // At the nominal spoke phase the factory valve lies at 6 o'clock.
    // Offset by .021 mm to avoid cutting on a circumferential seam.
    for(auto& axle:{setup.front,setup.rear}){
        Model corner;
        auto group=axle.isFront?"Front wheels":"Rear wheels";
        for(auto& p:layer.parts)if(p.group==group&&p.name.ends_with(" R"))corner.parts.push_back(p);
        auto file=setup.id+(axle.isFront?"-front-r.dxf":"-rear-r.dxf");
        writeSectionSet(directory/file,corner,'x',axle.x()+.021);
    }
}
} // namespace p2
