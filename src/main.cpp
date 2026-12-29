#include "p2/floor.hpp"
#include "p2/appearance.hpp"
#include "roof_return.hpp"
#include "console.hpp"
#include "reach.hpp"
#include "p2/clearance.hpp"
#include "window_lift.hpp"
#include "aperture.hpp"
#include "p2/closures.hpp"
#include "p2/assembly.hpp"
#include "p2/contact.hpp"
#include "p2/linkages.hpp"
#include "../tools/project_cli_export.hpp"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>

using namespace p2;
namespace {
const char* usage=R"(P2 Reference | MY24 Long range Dual motor | Pilot + Plus + Performance
Millimetres. Reconstructed reference geometry. Physical fit is unverified.

Build the installed project first with sh tools/generate-set.sh build/p2 NEW_DIR.
Use --bundle NEW_DIR for that parked vehicle, including both seats at 55%.
  p2 finishes
  p2 wheels   [--config FILE] [--out FILE]
  p2 reach    --bundle DIR --out NEW_DIR
  p2 pose     --bundle DIR --open front-door-l=67,front-window-l=100,liftback=60 --out NEW.glb|.3mf
  p2 clearance --file REGISTERED.stl --out NEW_DIR [--within MM]
               --bundle DIR
               [--attach PART_ID] [--open NAME=VALUE,...]
               [--sweep NAME [--intervals N] [--guard MM] | --travel DX,DY,DZ]
  p2 phone    --out NEW_DIR [--bundle GENERATED_DIR] [--length MM] [--width MM] [--thickness MM] [--radius MM]
  p2 interfaces --out DIR
  p2 motions  [--out TRACKS.json]
  p2 extract  --bundle DIR (--part ID | --assembly ID) --out NEW.3mf|.glb|.stl [--scale N]
  p2 section  --axis x|y|z --at MM --out FILE.dxf
              --bundle DIR [--assembly all|ID | --part ID]
  p2 coupon   --view DIRECTION --region REGION.json --out NEW_DIR [--base MM]
              (--bundle DIR --part ID | --scan REGISTERED.stl)
  p2 gauge    --view left|right|front|rear|top|bottom --station MM
              --start MM --end MM --out DIR [--spacing MM] [--thickness MM] [--stand-off MM]
              (--scan REGISTERED.stl | --bundle DIR [--part ID | --assembly all|ID])
  p2 compare  --points POINTS.csv [--frame DATUMS.json] --out REPORT.json
              --bundle DIR [--part ID | --assembly all|ID]
  p2 mounts   --points CIRCLES.csv [--frame HUBS.json] --out DIR
  p2 frame --frame DATUMS.json --out REPORT.json
  p2 compare-mounts --baseline A.csv --candidate B.csv --out REPORT.json
                    [--baseline-frame A.json] [--candidate-frame B.json]
  p2 patch    --points GRID.csv [--frame DATUMS.json] --out DIR
  p2 scan-patch --scan REGISTERED.stl --region REGION.json --out NEW_DIR
  p2 panel-patch --part ID --view DIRECTION --region REGION.json --out NEW_DIR
                 --bundle DIR
  p2 align    --file BINARY.stl --frame DATUMS.json --out DIR
  p2 inspect-step --file FILE.step

Clearance tests a closed binary STL in the installed pose. --attach follows
a part through motion without exempting it from testing. --sweep samples a
full opening at N+1 positions (default 21). Add --guard MM to bound gaps
between samples and flag any unresolved interval. Reporting distance defaults
to 10 mm. --bundle reuses a generated assembly and its selected wheels.

Extract uses scale 1:N, default 1:1. GLB stays full size in metres with
installed finishes. Use .3mf or .glb for multiple pieces. Keep the build
source tree and its project Python environment for GLB and 3MF exports.
Pose values are absolute. Shared surface IDs require their listed owner.
Read component and assembly IDs in parts/parts.csv.
Section, gauge and compare default to all installed components. Each
component crossed by a section gets its own DXF layer. Installed gauges
require a continuous contact surface and a new or empty directory. --stand-off adds outward placement
in mm, default 0. Local print contours and source depths stay the same.
For multiple targets append
component_id to the probe CSV header and label each row.
For clearance, --sweep samples an articulated movement. --travel tests
a continuous straight translation in vehicle millimetres at a fixed pose.
The STL is the start position before the optional attachment transform.

Internal builder and native studies only (intermediate geometry):
  p2 generate --technical-input --out DIR [--wheel ID] [--config FILE] [--scale N]
              [--all-wheels] [--no-step] [--no-print] [--paint ID] [--seats ID]
  p2 wheels --technical-input --check
Use --technical-input for procedural studies, --envelope or a reduced
technical --bundle. Those files do not represent the installed project.
)";
struct Args {
    std::string command;
    std::map<std::string,std::string> values;
    Args(int argc,char** argv) {
        command=argc>=2?argv[1]:"--help";
        const std::map<std::string,std::set<std::string>> allowed{
            {"finishes",{}},{"generate",{"--paint","--seats","--out","--wheel","--scale","--config","--no-step","--no-print","--all-wheels"}},
            {"wheels",{"--config","--out","--check"}},{"section",{"--envelope","--bundle","--axis","--at","--out","--wheel","--config","--assembly","--part"}},
            {"clearance",{"--file","--out","--within","--wheel","--config","--bundle","--attach","--open","--sweep","--intervals","--guard","--travel"}},
            {"reach",{"--out","--wheel","--config","--bundle"}},
            {"phone",{"--out","--bundle","--length","--width","--thickness","--radius"}},
            {"interfaces",{"--out"}},{"motions",{"--out"}},{"pose",{"--bundle","--paint","--seats","--open","--wheel","--config","--out"}},
            {"extract",{"--bundle","--paint","--seats","--assembly","--part","--out","--wheel","--config","--scale"}},
            {"coupon",{"--part","--bundle","--view","--region","--out","--scan","--wheel","--config","--base"}},
            {"gauge",{"--envelope","--bundle","--out","--view","--station","--start","--end","--thickness","--spacing","--stand-off","--scan","--part","--assembly","--wheel","--config"}},
            {"compare",{"--envelope","--bundle","--points","--out","--frame","--part","--assembly","--wheel","--config"}},{"mounts",{"--points","--out","--frame"}},
            {"frame",{"--frame","--out"}},
            {"compare-mounts",{"--baseline","--candidate","--out","--baseline-frame","--candidate-frame"}},
            {"patch",{"--points","--out","--frame"}},{"align",{"--file","--frame","--out"}},
            {"scan-patch",{"--scan","--region","--out"}},
            {"panel-patch",{"--part","--view","--bundle","--wheel","--config","--region","--out"}},
            {"inspect-step",{"--file"}},{"-h",{}},{"--help",{}}};
        if(!allowed.contains(command))throw std::invalid_argument("Unknown command "+command);
        const std::set<std::string> studies{"generate","wheels","reach","pose","extract","section",
            "clearance","phone","coupon","gauge","compare","panel-patch"};
        for(int i=2;i<argc;++i){
            std::string key=argv[i];
            if(values.contains(key))throw std::invalid_argument("Repeated option "+key);
            if(key=="--technical-input"&&studies.contains(command)){values[key]="yes";continue;}
            if(!allowed.at(command).contains(key))throw std::invalid_argument("Unknown option "+key);
            if(key=="--envelope"||key=="--check"||key=="--no-step"||key=="--no-print"||key=="--all-wheels"){values[key]="yes";continue;}
            if(++i>=argc||std::string(argv[i]).starts_with("--")||!*argv[i])
                throw std::invalid_argument("Expected a value after "+key);
            values[key]=argv[i];
        }
        if(!studies.contains(command))return;
        const bool technical=has("--technical-input");
        if(has("--bundle")){
            if(has("--wheel")||has("--config")||has("--paint")||has("--seats"))
                throw std::invalid_argument("Use the bundle's installed wheels and finishes without overrides");
            if(technical&&(command=="reach"||command=="pose"||command=="extract"))
                throw std::invalid_argument("Omit --technical-input for installed exports");
            auto doc=readJson(fs::path(require("--bundle"))/"reports"/"parts.json");
            const bool installed=doc.contains("installed_solid_count");
            if((technical&&installed)||(!technical&&!installed))
                throw std::invalid_argument("Use --bundle with a complete project set. Only native or reduced studies take --technical-input");
            if(!technical&&command=="reach")project::checkCatalogue(doc);
        }else if(!technical){
            if(command=="wheels"&&has("--check"))
                throw std::invalid_argument("Wheel checks require --technical-input and cover only procedural geometry");
            if(command=="generate"||has("--envelope"))
                throw std::invalid_argument("Build the installed project with sh tools/generate-set.sh build/p2 NEW_DIR. Internal inputs require --technical-input");
            if(command!="phone"&&command!="wheels"&&!has("--scan"))
                throw std::invalid_argument("Use --bundle DIR with the installed project from tools/generate-set.sh");
        }
        if(technical)std::cerr<<"Technical input only. Geometry and checks do not represent the installed project.\n";
    }
    bool has(const std::string& key)const{return values.contains(key);}
    std::string get(const std::string& key,std::string fallback) const {return has(key)?values.at(key):fallback;}
    std::string require(const std::string& key)const{
        if(!has(key))throw std::invalid_argument(key+" is required");
        return values.at(key);
    }
};
template<class T> T asNumber(const std::string& s,T lo,T hi){
    T v{};
    auto [p,ec]=std::from_chars(s.data(),s.data()+s.size(),v);
    if(ec!=std::errc()||p!=s.data()+s.size()||!std::isfinite(v)||v<lo||v>hi)
        throw std::invalid_argument("Invalid or out-of-range value "+s);
    return v;
}
fs::path prepareFile(const fs::path& p){
    if(p.has_parent_path())fs::create_directories(p.parent_path());
    return p;
}
void section(const fs::path& path,const Solid& shape,char axis,double pos){
    auto rings=sections(shape,axis,pos);
    if(rings.empty())throw std::invalid_argument("Section misses the base body");
    writeDXF(prepareFile(path),rings,axis,pos);
}
const Setup& selectSetup(const std::vector<Setup>& all,const std::string& name) {
    auto i=std::find_if(all.begin(),all.end(),[&](auto& s){return s.id==name;});
    if(i==all.end())throw std::invalid_argument("Unknown wheel setup "+name+". Run p2 wheels to list the options");
    return *i;
}
appearance::Scheme scheme(const Args& args){
    return appearance::choose(args.get("--paint","magnesium"),args.get("--seats","zinc"));
}
Model selectedModel(const Args& args,Setup* chosen=nullptr){
    auto finishes=scheme(args);
    auto all=readSetups(args.get("--config","config/wheels.json"));
    auto& setup=selectSetup(all,args.get("--wheel","factory20"));
    if(chosen)*chosen=setup;
    Model m=buildExterior(buildSkin());
    m.append(buildWheels(setup));m.append(buildCockpit());
    appearance::apply(m,finishes);
    return m;
}
bool contactRequested(const Args& args){
    int sources=args.has("--part")+args.has("--assembly")+args.has("--scan")+args.has("--envelope");
    if(sources>1)
        throw std::invalid_argument("Choose one of --scan, --part, --assembly and --envelope");
    bool installed=!args.has("--scan")&&!args.has("--envelope");
    if(!installed&&(args.has("--wheel")||args.has("--config")||args.has("--bundle")))
        throw std::invalid_argument("Wheel setup and bundle options need installed component geometry");
    if(args.has("--bundle")&&(args.has("--wheel")||args.has("--config")))
        throw std::invalid_argument("A bundle uses its installed wheels. Omit --wheel and --config");
    if(args.has("--bundle")){
        auto out=fs::path(args.require("--out"));
        if(fs::exists(out)&&!fs::is_directory(out)){
            auto relative=fs::relative(out,args.require("--bundle"));
            if((!relative.empty()&&*relative.begin()!="..")||fs::hard_link_count(out)>1)
                throw std::invalid_argument("Choose an output that does not replace a bundle file or shared link");
        }
    }
    return installed;
}
contact::Selection contactTarget(const Args& args){
    auto id=args.get("--part",args.get("--assembly","all"));
    bool assembly=!args.has("--part");
    if(args.has("--bundle"))return clearance::bundleSelection(args.require("--bundle"),id,assembly);
    Setup chosen;
    auto model=selectedModel(args,&chosen);
    return contact::select(model,chosen,id,assembly);
}
links::Settings parseMotion(const std::string& entries){
    links::Settings angles;
    for(size_t start=0;start<=entries.size();){
        size_t stop=entries.find(',',start);
        auto item=entries.substr(start,stop-start);
        auto eq=item.find('=');
        if(eq==std::string::npos)throw std::invalid_argument("Expected name=value[,name=value]");
        auto id=item.substr(0,eq);
        if(angles.contains(id))throw std::invalid_argument("Duplicate channel "+id);
        if(id.empty()||!links::channels().contains(id))throw std::invalid_argument("Unknown motion "+id);
        angles.emplace(id,asNumber<double>(item.substr(eq+1),0.,links::channels().at(id).maximum));
        if(stop==std::string::npos)break;
        start=stop+1;
    }
    links::validatePose(angles);
    return angles;
}
// Cut the actual two solids at the reported pose. Use the corresponding
// contact rail or raised outline only, so the opaque side walls cannot
// cover the witness in the inspection view. The local vertical section
// goes through both witnesses. A parallel side cut can miss a corner.
Json phoneSection(const fs::path& file,const Solid& start,V delta,const Json& pair,
                  const Model& source,const fs::path& bundle){
    std::string id=pair.at("component_id");
    auto point=[](const Json& q){return V{q.at(0),q.at(1),q.at(2)};};
    const auto a=point(pair.at("on_candidate_mm")),b=point(pair.at("on_component_mm"));
    const auto block=start.Translate(delta*pair.at("fraction").get<double>());
    contact::Selection sel;
    if(bundle.empty()){
        Catalogue ids;
        for(const auto& p:source.parts){
            if(ids.next(p)!=id)continue;
            auto s=exchangeMesh(p);
            sel.members.emplace(id,contact::Member{s,low(s),high(s),{}});
            break;
        }
    }else sel=clearance::bundleSelection(bundle,id,false);
    if(!sel.members.contains(id))throw std::logic_error("Missing charging tray witness");
    return contact::pairSection(file,id,block,sel.members.at(id).solid(),a,b);
}

// Use the same two registered starts as the downloadable test blocks.
// Never assume a block can reach the second leg after an earlier hit.
Json phoneStudy(const fs::path& dir,const tunnel::PhoneBlock& block,const Model& source,
                const std::string& wheel,const fs::path& bundle,bool reviews=true){
    auto spec=tunnel::writePhone(dir,block);
    auto& moves=spec.at("moves");
    bool stopped=false;
    for(size_t k=0;k<moves.size();++k){
        auto& move=moves[k];
        clearance::Request r;
        r.file=dir/move.at("stl").get<std::string>();
        auto d=move.at("travel_mm");
        r.travel=V{d[0],d[1],d[2]};
        r.within=2.;
        r.wheel=wheel;r.bundle=bundle;
        if(reviews&&!bundle.empty())r.output=dir/(k?"slide":"lowering");
        auto begin=clearance::candidate(r.file);
        auto study=clearance::evaluate(r,begin,source);
        auto cut=phoneSection(dir/(k?"slide.dxf":"lowering.dxf"),begin,*r.travel,study.at("critical_pair"),source,bundle);
        if(!cut.is_null())move["section"]=std::move(cut);
        if(r.output.empty())writeJson(dir/(k?"slide.json":"lowering.json"),study);
        move["report"]=r.output.empty()?(k?"slide.json":"lowering.json"):
                                       (k?"slide/clearance.json":"lowering/clearance.json");
        move["critical_pair"]=study.at("critical_pair");
        move["checked_components"]=study.at("component_count");
        move["encountered_components"]=study.at("encountered_components");
        move["reached"]=!stopped;
        if(!stopped&&study.at("encountered_components")!=0){
            stopped=true;
            spec["first_stop"]={{"move",k},{"fraction",study.at("critical_pair").at("fraction")}};
        }
    }
    spec["complete_in_model"]=!stopped;
    writeJson(dir/"path.json",spec);
    return spec;
}

void generate(const Args& args,const std::vector<Setup>& all){
    const auto finishes=scheme(args);
    auto& chosen=selectSetup(all,args.get("--wheel","factory20"));
    auto n=asNumber<int>(args.get("--scale","24"),1,250);
    fs::path out=args.require("--out");
    if(fs::exists(out)&&(!fs::is_directory(out)||!fs::is_empty(out)))
        throw std::invalid_argument("Choose a new or empty directory for technical inputs");
    auto layers=out/"layers",print=out/"print",reports=out/"reports";
    fs::create_directories(layers);fs::create_directories(reports);
    appearance::writeTrim(layers/"trim");
    auto skin=buildSkin();
    auto exterior=buildExterior(skin);
    appearance::apply(exterior,finishes);
    auto full=exterior;
    auto wheels=buildWheels(chosen);
    full.append(wheels);
    auto cabin=buildCockpit();
    appearance::apply(cabin,finishes);
    full.append(cabin);
    checkLabels(full);
    auto report=measure(skin,full,chosen);
    report["appearance"]=appearance::report(finishes);
    std::cerr<<"Writing the visual assembly and separate cabin\n";
    writeInterfaces(out/"references"/"uk-towbar");
    writeJson(out/"references"/"roof-carrier-study.json",roofside::evidence());
    auto motion=links::keyframes();
    writeJson(reports/"motion.json",motion);
    writeJson(reports/"playback.json",links::playback(motion.at("tracks")));
    openingReach(out/"references"/"openings",full);
    p2::cabin::writeCargoSections(out/"references"/"cargo",full);
    Model pack;
    for(const auto& part:full.parts)
        if(part.group=="Battery"||part.group.starts_with("Battery "))pack.parts.push_back(part);
    auto spread=clearance::checkStack(pack);
    spread["scope"]="Relative straight-line motion of the isolated pack in its exploded view. Installed volumes require a separate check. No vehicle disassembly or extraction sequence.";
    writeJson(reports/"pack-display.json",spread);
    if(pack.parts.empty()||!spread["hits"].empty())
        throw std::runtime_error("Battery display failed. Inspect reports/pack-display.json");
    writeJson(reports/"window-lifts.json",lift::report());
    writeJson(reports/"door-seals.json",sealSections(skin));
    writeJson(reports/"aperture.json",aperture::witnesses());
    writeGlb(out/"vehicle.glb",full);
    writeGlb(layers/"cabin.glb",cabin);
    writeGlb(layers/"exterior.glb",exterior);
    std::map<std::string,Model> otherWheels;
    Json cad=Json::array();
    auto reference=referenceEnvelope();
    writeStl(layers/"base-envelope-mm.stl",reference);
    report["visual_body_without_trim"]=report["body_without_trim"];
    report["body_without_trim"]=inspectMesh(reference);
    report["base_source"]="Optional styling reference in base-envelope STL, sections/envelope and --envelope only. Component sections, probes and gauges use installed solids by default.";
    report["cabin_objects"]=cabin.parts.size();
    Json available=Json::array();
    Json printReports=Json::object();
    for(auto& s:all){
        if(s.id!=chosen.id&&!args.has("--all-wheels"))continue;
        std::cerr<<"Wheel layer "<<s.id<<"\n";
        auto layer=s.id==chosen.id?wheels:buildWheels(s);
        checkLabels(layer);
        writeGlb(layers/(s.id+".glb"),layer);
        writeWheelSections(out/"sections"/"wheels",layer,s);
        auto specs=s.report();
        specs["model_check"]=wheelStudy(layer,s,exterior);
        available.push_back(specs);
        if(s.id!=chosen.id&&!args.has("--no-print")){
            fs::create_directories(out/"parts"/"wheels");
            writeAssembly3mf(out/"parts"/"wheels"/(s.id+".3mf"),layer);
        }
        if(!args.has("--no-print")){
            fs::create_directories(print);
            auto solid=buildPrint(skin,exterior,s);
            auto info=inspectMesh(solid);
            if(info["degenerate_triangles"]!=0)throw std::runtime_error("Print includes degenerate faces");
            auto stem=s.id+"-1to"+std::to_string(n);
            write3mf(print/(stem+".3mf"),solid,1./n);
            if(s.id==chosen.id) {
                writeStl(print/(s.id+"-full-mm.stl"),solid);
                if(n!=1){
                    write3mf(print/(s.id+"-full-mm.3mf"),solid);
                    writeStl(print/(stem+".stl"),solid,1./n);
                }
            }
            info["scale_denominator"]=n;
            auto size=high(solid)-low(solid);
            info["scaled_spans_mm"]={size.x/n,size.y/n,size.z/n};
            printReports[s.id]=info;
        }
        if(s.id!=chosen.id)otherWheels.emplace(s.id,std::move(layer));
    }
    writeJson(reports/"wheels.json",available);
    if(!printReports.empty())writeJson(reports/"prints.json",printReports);
    std::cerr<<"Exporting the sections\n";
    auto dx=out/"sections";
    for(int x:{250,500,860,1160,1600,2000,2450,2800,3200,3595,4100,4400})
        section(dx/"envelope"/("X"+std::to_string(x)+".dxf"),reference,'x',x);
    for(int y:{0,425,700})section(dx/"envelope"/("Y"+std::to_string(y)+".dxf"),reference,'y',y);
    for(int z:{300,500,740,930,1150,1350})section(dx/"envelope"/("Z"+std::to_string(z)+".dxf"),reference,'z',z);
    {
        // Reuse the exchange meshes. A separate layer follows each physical
        // part so that coincident axes never weld neighbouring components.
        const auto parts=contact::select(full,chosen,"all",true);
        auto cut=[&](char axis,int station){
            auto label=std::string(1,char('X'+axis-'x'))+std::to_string(station);
            contact::section(dx/"assembly"/(label+".dxf"),parts,axis,station);
        };
        for(int x:{250,500,860,875,1160,1600,1810,2000,2450,2800,2860,3200,3595,4100,4400})cut('x',x);
        for(int y:{0,425,700})cut('y',y);
        for(int z:{300,500,725,740,930,1150,1350})cut('z',z);
    }
    writeDrawings(out,skin,full,chosen);
#ifdef P2_HAS_STEP
    if(!args.has("--no-step")){
        std::cerr<<"Exporting and reopening STEP solids\n";
        cad=writeCad(out/"cad",skin,chosen,&full);
        if(args.has("--all-wheels")){
            for(auto& s:all)
                cad.push_back(writeWheelCad(out/"cad"/(s.id+"-wheels.step"),s));
        }
        writeJson(reports/"step.json",cad);
        report["exported_step"]=true;
    }else report["exported_step"]=false;
#else
    if(!args.has("--no-step"))std::cerr<<"Built without OCCT. Skipping STEP outputs.\n";
    report["exported_step"]=false;
#endif
    std::cerr<<"Writing the component catalogue, assemblies and cut samples\n";
    writeComponents(out,full,!args.has("--no-print"),cad,chosen.id,otherWheels);
    auto phone=out/"references"/"phone";
    // For printable sets, replay the serialized triangles. A line of
    // first contact can move appreciably along an edge even when the
    // difference between the exchange mesh and the STL is microscopic.
    const auto bundle=args.has("--no-print")?fs::path{}:out;
    auto nominal=phoneStudy(phone,{},full,chosen.id,bundle,false);
    auto wide=phoneStudy(phone/"large",{163.,82.,9.6,11.5},full,chosen.id,bundle,false);
    if(!nominal.at("complete_in_model").get<bool>()||wide.at("complete_in_model").get<bool>())
        throw std::runtime_error("Charging tray controls changed. Inspect both phone path reports");
    writeJson(reports/"dimensions.json",report);
    std::cout<<"Created technical inputs in "<<out<<" with "<<chosen.id<<". Dimensions in mm. Physical fit unverified.\n";
}
} // namespace

int main(int argc,char** argv)try{
    Args args(argc,argv);
    auto& cmd=args.command;
    if(cmd=="--help"||cmd=="-h"){
        std::cout<<usage;
#ifndef P2_HAS_STEP
        std::cout<<"This binary was built without STEP support.\n";
#endif
    }else if(cmd=="reach"){
        fs::path path=args.require("--out");
        if(path.empty()||(fs::exists(path)&&(!fs::is_directory(path)||!fs::is_empty(path))))
            throw std::invalid_argument("Choose a new or empty directory for the opening study");
        auto report=args.has("--bundle")?project::openings(args.require("--bundle"),path):
                                         openingReach(path,selectedModel(args));
        std::cout<<report.at("openings").size()<<" sampled projections in "<<path<<"\n"
                 <<report.at("projection").get<std::string>()<<"\n";
    }else if(cmd=="phone"){
        const fs::path path=args.require("--out");
        if(fs::exists(path)&&(!fs::is_directory(path)||!fs::is_empty(path)))
            throw std::invalid_argument("Choose a new or empty directory for the phone study");
        tunnel::PhoneBlock q;
        q.length=asNumber(args.get("--length","148"),20.,320.);
        q.width=asNumber(args.get("--width","72"),10.,220.);
        q.thickness=asNumber(args.get("--thickness","9.6"),1.,60.);
        q.radius=asNumber(args.get("--radius","9"),.3,110.);
        auto spec=args.has("--bundle")?phoneStudy(path,q,{},"",args.require("--bundle")):
                                       tunnel::writePhone(path,q);
        for(auto& leg:spec.at("moves"))if(leg.contains("section")){
            leg["section"].erase("component");
            leg["section"].erase("block");
        }
        std::cout<<spec.dump(2)<<'\n';
    }else if(cmd=="finishes"){
        std::cout<<appearance::report().dump(2)<<'\n';
    }else if(cmd=="generate"||cmd=="wheels"){
        auto all=readSetups(args.get("--config","config/wheels.json"));
        if(cmd=="generate")generate(args,all);
        else {
            Json result=Json::array();
            Model body;
            if(args.has("--check")){
                addUnderbody(body);
                addCladding(body,buildSkin());
            }
            for(auto& s:all){
                auto spec=s.report();
                if(args.has("--check"))spec["model_check"]=wheelStudy(buildWheels(s),s,body);
                result.push_back(spec);
            }
            if(args.has("--out"))writeJson(prepareFile(args.require("--out")),result);
            else std::cout<<result.dump(2)<<'\n';
        }
    }else if(cmd=="clearance"){
        clearance::Request q;
        q.file=args.require("--file");q.output=args.require("--out");
        q.bundle=args.get("--bundle","");
        if(!q.bundle.empty()&&(args.has("--wheel")||args.has("--config")))
            throw std::invalid_argument("A bundle uses its installed wheels. Omit --wheel and --config");
        if(q.bundle.empty())q.wheel=args.get("--wheel","factory20");
        q.within=asNumber<double>(args.get("--within","10"),0.,10000.);
        q.attach=args.get("--attach","");
        if(args.has("--open"))q.settings=parseMotion(args.require("--open"));
        if(args.has("--guard"))q.guard=asNumber<double>(args.require("--guard"),0.,10000.);
        if(q.guard&&!args.has("--sweep"))throw std::invalid_argument("--guard requires --sweep");
        if(args.has("--travel")){
            if(args.has("--sweep")||args.has("--intervals"))
                throw std::invalid_argument("Use --travel at a fixed vehicle pose, without --sweep or --intervals");
            const auto value=args.require("--travel");
            size_t start=0;
            V travel{};
            for(int i=0;i<3;i++){
                auto end=value.find(',',start);
                if((end==std::string::npos)!=(i==2))
                    throw std::invalid_argument("Use --travel DX,DY,DZ in mm");
                travel[i]=asNumber<double>(value.substr(start,end-start),-100000.,100000.);
                if(i<2)start=end+1;
            }
            if(!(length(travel)>0.))throw std::invalid_argument("--travel needs a nonzero displacement");
            q.travel=travel;
        }
        if(args.has("--sweep")){
            q.sweep=args.require("--sweep");
            q.intervals=asNumber<int>(args.get("--intervals","20"),1,10000);
            if(!links::channels().contains(q.sweep)||q.settings.contains(q.sweep))
                throw std::invalid_argument("Sweep one known motion omitted from --open");
            auto final=q.settings;
            final[q.sweep]=links::channels().at(q.sweep).maximum;
            links::validatePose(final);
        }else if(args.has("--intervals"))throw std::invalid_argument("--intervals requires --sweep");
        if(fs::exists(q.output)&&(!fs::is_directory(q.output)||!fs::is_empty(q.output)))
            throw std::invalid_argument("Use a new or empty directory for clearance results");
        auto solid=clearance::candidate(q.file);
        auto result=clearance::evaluate(q,solid,q.bundle.empty()?selectedModel(args):Model{});
        result.erase("samples");result.erase("by_component");
        std::cout<<result.dump(2)<<'\n';
    }else if(cmd=="interfaces"){
        writeInterfaces(args.require("--out"));
        std::cout<<interfaceNotes().dump(2)<<"\n";
    }else if(cmd=="motions"){
        if(args.has("--out"))writeJson(prepareFile(args.require("--out")),links::keyframes());
        else std::cout<<links::keyframes().at("channels").dump(2)<<'\n';
    }else if(cmd=="pose"){
        auto angles=parseMotion(args.require("--open"));
        fs::path out=args.require("--out");
        if(out.extension()!=".glb"&&out.extension()!=".3mf")throw std::invalid_argument("Choose .3mf or .glb");
        if(args.has("--bundle")){
            project::parked(angles);
            links::validatePose(angles);
            return project::exportFile(args.require("--bundle"),out,"all",true,1.,angles);
        }
        auto model=selectedModel(args);
        auto report=links::pose(model,angles);
        if(out.extension()==".glb")writeGlb(prepareFile(out),model);
        else writeAssembly3mf(prepareFile(out),model);
        std::cout<<report.dump(2)<<'\n';
    }else if(cmd=="extract"){
        if(args.has("--assembly")==args.has("--part"))throw std::invalid_argument("Choose exactly one of --assembly or --part");
        auto n=asNumber<double>(args.get("--scale","1"),1,250);
        auto id=args.get("--part",args.get("--assembly",""));
        auto path=args.require("--out");
        if(args.has("--bundle"))
            return project::exportFile(args.require("--bundle"),path,id,args.has("--assembly"),1./n,{});
        extract(path,selectedModel(args),id,args.has("--assembly"),1./n);
    }else if(cmd=="section"){
        auto a=args.require("--axis");
        if(a.size()!=1)throw std::invalid_argument("Expected one axis letter");
        auto d=asNumber<double>(args.require("--at"),-5000,5000);
        auto path=args.require("--out");
        if(contactRequested(args))contact::section(path,contactTarget(args),a[0],d);
        else section(path,referenceEnvelope(),a[0],d);
    }else if(cmd=="gauge"){
        auto mm=[&](std::string key){return asNumber<double>(args.require(key),-5000,5000);};
        Gauge g{args.require("--view"),mm("--station"),mm("--start"),mm("--end"),
                asNumber<double>(args.get("--thickness","4"),1,15),asNumber<double>(args.get("--spacing","0.5"),.1,5),
                asNumber<double>(args.get("--stand-off","0"),0.,5000.)};
        auto file=args.get("--scan","");
        auto out=args.require("--out");
        auto info=contactRequested(args)?contact::gauge(out,g,contactTarget(args)):
            writeGauge(out,g,file.empty()?referenceEnvelope():Solid{},file);
        std::cout<<info.dump(2)<<'\n';
    }else if(cmd=="frame"){
        fs::path input=args.require("--frame"),out=args.require("--out");
        if(fs::exists(out)&&fs::exists(input)&&fs::equivalent(out,input))
            throw std::invalid_argument("Choose a different path for the report");
        auto report=inspectFrame(input);
        writeJson(prepareFile(out),report);
        std::cout<<report.dump(2)<<'\n';
    }else if(cmd=="compare-mounts"){
        fs::path out=args.require("--out");
        if(fs::exists(out))for(auto k:{"--baseline","--candidate","--baseline-frame","--candidate-frame"}){
            if(args.has(k)&&fs::exists(args.require(k))&&fs::equivalent(args.require(k),out))
                throw std::invalid_argument("Do not overwrite survey input");
        }
        auto report=compareMounts(args.require("--baseline"),args.require("--candidate"),
                                  args.get("--baseline-frame",""),args.get("--candidate-frame",""));
        writeJson(prepareFile(out),report);
        std::cout<<report["matched_count"]<<" matched features. See "<<out<<". Physical fit unverified.\n";
        if(report["matched_count"]==0)return 2;
    }else if(cmd=="coupon"){
        if(args.has("--part")==args.has("--scan"))
            throw std::invalid_argument("Choose one --part or --scan");
        bool part=contactRequested(args);
        auto spec=readJson(args.require("--region"));
        auto view=args.require("--view");
        auto dir=args.require("--out");
        auto base=asNumber<double>(args.get("--base","3.2"),2.,30.);
        auto report=contact::coupons(dir,part?contactTarget(args):contact::Selection{},
                                      part?"":args.require("--scan"),view,spec,base);
        std::cout<<"Two 1:1 coupons, nominal combined height "<<report["mated_height_mm"]
                 <<" mm. Print separately. Physical fit unverified.\n";
    }else if(cmd=="panel-patch"){
        args.require("--part");
        auto spec=readJson(args.require("--region"));
        auto view=args.require("--view");
        contact::axes(view);
        contactRequested(args);
        auto info=contact::panelPatch(contactTarget(args),view,spec,args.require("--out"));
        std::cout<<info.dump(2)<<'\n';
    }else if(cmd=="scan-patch"){
        auto info=scanPatch(args.require("--scan"),readJson(args.require("--region")),args.require("--out"));
        std::cout<<info.dump(2)<<'\n';
    }else if(cmd=="align"){
        std::cout<<registerStl(args.require("--file"),args.require("--out"),args.require("--frame")).dump(2)<<'\n';
    }else if(cmd=="compare"||cmd=="mounts"||cmd=="patch"){
        fs::path file=args.require("--points"),out=args.require("--out"),frame=args.get("--frame","");
        if(fs::exists(out)&&((fs::exists(file)&&fs::equivalent(out,file))||
                              (!frame.empty()&&fs::exists(frame)&&fs::equivalent(out,frame))))
            throw std::invalid_argument("Do not overwrite survey input");
        if(cmd=="compare"){
            bool selected=contactRequested(args);
            auto config=args.get("--config","config/wheels.json");
            if(selected&&fs::exists(out)&&fs::exists(config)&&fs::equivalent(out,config))
                throw std::invalid_argument("Do not overwrite wheel configuration");
            auto info=selected?contact::compare(file,prepareFile(out),contactTarget(args),frame):
                compareScan(file,prepareFile(out),referenceEnvelope(),frame);
            std::cout<<info.dump(2)<<'\n';
            if(info["hits"]==0||(selected&&info["misses"]!=0))return 2;
        }else if(cmd=="patch")std::cout<<surveyPatch(file,out,frame).dump(2)<<'\n';
        else std::cout<<surveyMounts(file,out,frame).dump(2)<<'\n';
    }else if(cmd=="inspect-step"){
#ifdef P2_HAS_STEP
        std::cout<<inspectStep(args.require("--file")).dump(2)<<'\n';
#else
        throw std::invalid_argument("Rebuild with P2_STEP=ON to inspect a STEP file");
#endif
    }
    return 0;
}catch(const std::exception& e){std::cerr<<"p2: "<<e.what()<<"\nRun p2 --help for usage.\n";return 1;}
