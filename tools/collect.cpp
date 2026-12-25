// Stream P2's individual AP214 exports into an assembly at installed coordinates.
// Retain every surface, tolerance, shell and style record. Only entity numbers,
// the placement item for faceted products and the new parent assembly are added
// or changed. This reader accepts just the two formats emitted by this project.
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace {
using Json=nlohmann::json;
using View=std::string_view;
using Id=std::uint32_t;

void require(bool ok,View msg){
    if(!ok)throw std::runtime_error(std::string(msg));
}
std::string key(const std::string& value){
    require(!value.empty()&&value.size()<177&&std::all_of(value.begin(),value.end(),[](unsigned char ch){
        return std::isalnum(ch)||ch=='-'||ch=='_';
    }),"Invalid assembly key");
    return value;
}
void trim(View& s){
    while(!s.empty()&&std::isspace(static_cast<unsigned char>(s.front())))s.remove_prefix(1);
}
Id readId(View& s){
    require(s.starts_with('#'),"Missing entity number");
    s.remove_prefix(1);
    Id id{};
    auto [end,err]=std::from_chars(s.begin(),s.end(),id);
    require(err==std::errc{}&&id,"Invalid entity number");
    s.remove_prefix(end-s.begin());
    return id;
}
struct Sequence {
    Id last{};
    Id next(){
        require(last<2147483646,"Exceeded the STEP reader's entity limit");
        return ++last;
    }
};

struct Record {Id local; View body;};
struct Part {
    std::string source;
    std::vector<Record> records;
    std::unordered_map<Id,Id> ids{{1,1},{2,2}};
    Id rep{},definition{},origin{};
    bool facet{};
    explicit Part(const Json& item,Sequence& seq){
        namespace fs=std::filesystem;
        fs::path path=item.at("step").get<std::string>();
        auto bytes=fs::file_size(path);
        require(bytes>0&&bytes<1024ull*1024*1024,"Invalid size of individual STEP");
        std::ifstream file(path,std::ios::binary);
        source.resize(bytes);
        require(bool(file.read(source.data(),std::streamsize(bytes))),"Cannot load component");
        View s(source);
        constexpr auto schema="FILE_SCHEMA(('AUTOMOTIVE_DESIGN { 1 0 10303 214 1 1 1 1 }'));" ;
        auto begin=s.find("\nDATA;\n"),end=s.rfind("\nENDSEC;");
        require(s.starts_with("ISO-10303-21;")&&s.find(schema)<begin&&begin!=View::npos&&
                end!=View::npos&&end>begin+7&&s.substr(end).starts_with("\nENDSEC;\nEND-ISO-10303-21;"),
                "Expected a P2 AP214 file");
        s=s.substr(begin+7,end-begin-7);
        require(s.find("/*")==View::npos,"Unexpected STEP comment");
        std::size_t products=0,units=0,solids=0;
        std::set<Id> common;
        // Semicolons and # within STEP strings are not delimiters. Escaped
        // apostrophes occur in pairs and therefore leave the state unchanged.
        while(!s.empty()){
            auto id=readId(s);
            trim(s);
            require(s.starts_with('='),"Expected an entity definition");
            s.remove_prefix(1); trim(s);
            bool quoted=false;
            std::size_t i=0;
            for(;i<s.size();++i){
                if(s[i]=='\'')quoted=!quoted;
                if(!quoted&&s[i]==';')break;
            }
            require(i<s.size()&&i,"Unterminated entity");
            View body=s.substr(0,i);
            s.remove_prefix(i+1);trim(s);
            if(id<=2){
                require(common.insert(id).second&&
                        (id==1?body.starts_with("APPLICATION_PROTOCOL_DEFINITION("):
                                body.starts_with("APPLICATION_CONTEXT(")),"Unexpected common record");
                continue;
            }
            auto mapped=seq.next();
            require(ids.emplace(id,mapped).second,"Duplicate STEP entity");
            records.push_back({id,body});
            if(body.starts_with("PRODUCT("))++products;
            if(body.starts_with("PRODUCT_DEFINITION(")){
                require(!definition,"Multiple product definitions");
                definition=mapped;
            }
            if(body.starts_with("ADVANCED_BREP_SHAPE_REPRESENTATION(")||
               body.starts_with("FACETED_BREP_SHAPE_REPRESENTATION(")){
                require(!rep,"Multiple product representations");
                rep=mapped;
                facet=body.starts_with("FACETED");
                require(facet?body=="FACETED_BREP_SHAPE_REPRESENTATION('',(#17),#11)":
                    body.starts_with("ADVANCED_BREP_SHAPE_REPRESENTATION('',(#11,#"),
                    "Unexpected representation placement");
            }
            if(id==11&&body=="AXIS2_PLACEMENT_3D('',#12,#13,#14)")origin=mapped;
            if(body.find("SI_UNIT(.MILLI.,.METRE.)")!=View::npos)++units;
            if(body.starts_with("FACETED_BREP(")||body.starts_with("MANIFOLD_SOLID_BREP(")||
               body.starts_with("BREP_WITH_VOIDS("))++solids;
            require(!body.starts_with("NEXT_ASSEMBLY_USAGE_OCCURRENCE("),"Nested STEP assembly");
        }
        require(common.size()==2&&products==1&&units==1&&solids==1&&definition&&rep&&
                item.at("representation")== (facet?"faceted":"native"),"Invalid individual STEP record set");
        if(facet)origin=11; // New identity placement in the representation item list.
        require(origin,"Missing installed frame");
    }
    void write(std::ostream& out)const{
        std::string line;
        for(const auto& [id,body]:records){
            line.clear();
            auto ref=[&](Id local){
                auto it=ids.find(local);
                require(it!=ids.end(),"Unresolved AP214 reference");
                line+='#';line+=std::to_string(it->second);
            };
            ref(id);line+='=';
            bool quoted=false;
            std::size_t start=0;
            for(std::size_t i=0;i<body.size();++i){
                if(body[i]=='\'')quoted=!quoted;
                if(quoted||body[i]!='#')continue;
                line.append(body.substr(start,i-start));
                View tail=body.substr(i);
                auto child=readId(tail);
                if(facet&&ids.at(id)==rep&&child==17)line+="#11,";
                ref(child);
                start=body.size()-tail.size();
                i=start-1;
            }
            line.append(body.substr(start));
            line+=";\n";
            out<<line;
        }
    }
};

void assemble(const Json& plan,std::ostream& out){
    auto name=key(plan.at("name").get<std::string>());
    const auto& list=plan.at("parts");
    require(plan.at("units")=="mm"&&plan.at("fit_verified")==false&&list.is_array()&&
            !list.empty()&&list.size()<=10000,"Invalid assembly plan");
    std::set<std::string> keys,products;
    for(const auto& item:list){
        require(keys.insert(key(item.at("id").get<std::string>())).second,"Repeated component ID");
        require(products.insert(item.at("product").get<std::string>()).second,"Repeated product name");
    }
    out<<"ISO-10303-21;\nHEADER;\n"
       <<"FILE_DESCRIPTION(('P2 | installed mm | reference only | fit unverified'),'2;1');\n"
       <<"FILE_NAME('"<<name<<".step','2026-12-25T00:00:00Z',('P2'),('P2'),'p2_collect','P2','');\n"
       <<"FILE_SCHEMA(('AUTOMOTIVE_DESIGN { 1 0 10303 214 1 1 1 1 }'));\nENDSEC;\nDATA;\n"
       <<"#1=APPLICATION_PROTOCOL_DEFINITION('international standard','automotive_design',2000,#2);\n"
       <<"#2=APPLICATION_CONTEXT('core data for automotive mechanical design processes');\n"
       <<"#3=SHAPE_DEFINITION_REPRESENTATION(#4,#10);\n"
       <<"#4=PRODUCT_DEFINITION_SHAPE('','',#5);\n"
       <<"#5=PRODUCT_DEFINITION('design','',#6,#9);\n"
       <<"#6=PRODUCT_DEFINITION_FORMATION('','',#7);\n"
       <<"#7=PRODUCT('"<<name<<"','"<<name<<"','Installed mm. Physical fit unverified.',(#8));\n"
       <<"#8=PRODUCT_CONTEXT('',#2,'mechanical');\n"
       <<"#9=PRODUCT_DEFINITION_CONTEXT('part definition',#2,'design');\n"
       <<"#10=SHAPE_REPRESENTATION('',(#11";
    Sequence seq{20};
    std::vector<Id> poses;
    for(std::size_t i=0;i<list.size();++i){
        poses.push_back(seq.next());
        out<<(i%10==9?",\n#":",#")<<poses.back();
    }
    out<<"),#15);\n"
       <<"#11=AXIS2_PLACEMENT_3D('',#12,#13,#14);\n"
       <<"#12=CARTESIAN_POINT('',(0.,0.,0.));\n"
       <<"#13=DIRECTION('',(0.,0.,1.));\n"
       <<"#14=DIRECTION('',(1.,0.,0.));\n"
       <<"#15=(GEOMETRIC_REPRESENTATION_CONTEXT(3) GLOBAL_UNCERTAINTY_ASSIGNED_CONTEXT((#19))\n"
       <<"GLOBAL_UNIT_ASSIGNED_CONTEXT((#16,#17,#18)) REPRESENTATION_CONTEXT('','3D'));\n"
       <<"#16=(LENGTH_UNIT() NAMED_UNIT(*) SI_UNIT(.MILLI.,.METRE.));\n"
       <<"#17=(NAMED_UNIT(*) PLANE_ANGLE_UNIT() SI_UNIT($,.RADIAN.));\n"
       <<"#18=(NAMED_UNIT(*) SI_UNIT($,.STERADIAN.) SOLID_ANGLE_UNIT());\n"
       <<"#19=UNCERTAINTY_MEASURE_WITH_UNIT(LENGTH_MEASURE(1.E-07),#16,'distance_accuracy_value','');\n"
       <<"#20=PRODUCT_RELATED_PRODUCT_CATEGORY('part',$,(#7));\n";
    for(auto pose:poses)out<<'#'<<pose<<"=AXIS2_PLACEMENT_3D('',#12,#13,#14);\n";
    for(std::size_t i=0;i<list.size();++i){
        auto id=list[i].at("id").get<std::string>();
        try{
            Part part(list[i],seq);
            part.write(out);
            Id link=seq.next(),rel=seq.next(),motion=seq.next(),shape=seq.next(),use=seq.next();
            out<<'#'<<link<<"=CONTEXT_DEPENDENT_SHAPE_REPRESENTATION(#"<<rel<<",#"<<shape<<");\n"
               <<'#'<<rel<<"=(REPRESENTATION_RELATIONSHIP('','',#"<<part.rep<<",#10)\n"
               <<"REPRESENTATION_RELATIONSHIP_WITH_TRANSFORMATION(#"<<motion<<")\n"
               <<"SHAPE_REPRESENTATION_RELATIONSHIP());\n"
               <<'#'<<motion<<"=ITEM_DEFINED_TRANSFORMATION('','',#"<<part.origin<<",#"<<poses[i]<<");\n"
               <<'#'<<shape<<"=PRODUCT_DEFINITION_SHAPE('Placement','Placement of an item',#"<<use<<");\n"
               <<'#'<<use<<"=NEXT_ASSEMBLY_USAGE_OCCURRENCE('"<<i+1<<"','"<<id<<"','',#5,#"<<part.definition<<",$);\n";
        }catch(const std::exception& e){throw std::runtime_error(id+": "+e.what());}
    }
    out<<"ENDSEC;\nEND-ISO-10303-21;\n";
}
} // namespace

int main(int argc,char**)try{
    if(argc!=1)throw std::runtime_error("Use tools/assemblies.py to select a model and components.");
    std::ios::sync_with_stdio(false);
    std::cout.exceptions(std::ios::badbit|std::ios::failbit);
    assemble(Json::parse(std::cin),std::cout);
    std::cout.flush();
    return 0;
}catch(const std::exception& e){
    std::cerr<<"p2_collect: "<<e.what()<<'\n';
    return 1;
}
