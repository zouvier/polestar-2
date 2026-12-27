#include "p2/appearance.hpp"
#include "dxf.hpp"
#include "p2/assembly.hpp"
#include "p2/closures.hpp"
#include <zlib.h>
#include <bit>
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <random>
#include <streambuf>
#include <system_error>
#include <utility>
#include <stdexcept>

namespace p2 {
namespace {
constexpr char modelNotice[]=
    "Unofficial digital twin. For non-commercial education and prototype evaluation only. "
    "Physical fit unverified. No asset license granted.";
constexpr char projectURL[]="https://github.com/zouvier/polestar-2";

static_assert(std::endian::native==std::endian::little);
static_assert(sizeof(float)==4&&sizeof(uint32_t)==4);
struct Bytes:std::vector<uint8_t> {
    template<class T> void put(T value) {
        auto b=reinterpret_cast<const uint8_t*>(&value);
        insert(end(),b,b+sizeof(value));
    }
    void text(const std::string& s){insert(end(),s.begin(),s.end());}
    void save(const fs::path& out) const {
        std::ofstream f(out,std::ios::binary);
        f.exceptions(std::ios::badbit|std::ios::failbit);
        f.write(reinterpret_cast<const char*>(data()),std::streamsize(size()));
        f.close();
    }
};
// Only the three OPC records and a pair of DEFLATE buffers are retained.
// Keep the existing ZIP32 limits and never emit ZIP64 sentinel values.
uint32_t zipSize(uint32_t before,size_t count,uint32_t limit=0xfffffffeu){
    if(before>limit||count>limit-before)throw std::runtime_error("3MF entry too large");
    return before+uint32_t(count);
}
void zipWrite(std::FILE* out,const void* data,size_t size){
    if(std::fwrite(data,1,size,out)!=size||std::ferror(out))
        throw std::runtime_error("3MF write failed");
}
struct ZipItem {
    std::string name;
    uint32_t offset=0,crc=0,compressed=0,size=0;
    void sizes(Bytes& b)const{b.put(crc);b.put(compressed);b.put(size);}
};

// NO_FLUSH across buffer boundaries keeps the same raw stream as a single
// Z_FINISH. Finish explicitly: a destructor must not publish a partial entry.
class DeflateBuffer final:public std::streambuf {
    std::FILE* out;
    ZipItem& item;
    z_stream z{};
    bool active=true;
    char input[32768];
    Bytef output[32768];
    void drain(int mode){
        const auto n=size_t(pptr()-pbase());
        if(!n&&mode==Z_NO_FLUSH)return;
        item.size=zipSize(item.size,n,0x7fffffffu);
        z.next_in=reinterpret_cast<Bytef*>(input);
        z.avail_in=uInt(n);
        item.crc=uint32_t(crc32(item.crc,z.next_in,z.avail_in));
        do{
            z.next_out=output;
            z.avail_out=sizeof(output);
            const auto pending=z.avail_in;
            const int rc=deflate(&z,mode);
            const auto bytes=sizeof(output)-z.avail_out;
            if(rc!=Z_OK&&rc!=Z_STREAM_END)throw std::runtime_error("3MF compression failed");
            if(bytes){
                item.compressed=zipSize(item.compressed,bytes);
                zipWrite(out,output,bytes);
            }
            if(rc==Z_STREAM_END){
                if(mode!=Z_FINISH||z.avail_in)throw std::runtime_error("3MF short compression");
                break;
            }
            if(pending==z.avail_in&&!bytes)throw std::runtime_error("3MF compression stalled");
        }while(z.avail_in||mode==Z_FINISH);
        setp(input,input+sizeof(input));
    }
    int_type overflow(int_type c)override{
        drain(Z_NO_FLUSH);
        if(!traits_type::eq_int_type(c,traits_type::eof()))sputc(traits_type::to_char_type(c));
        return traits_type::not_eof(c);
    }
    int sync()override{drain(Z_NO_FLUSH);return 0;}
public:
    DeflateBuffer(std::FILE* out,ZipItem& item):out(out),item(item){
        if(deflateInit2(&z,6,Z_DEFLATED,-MAX_WBITS,8,Z_DEFAULT_STRATEGY)!=Z_OK)
            throw std::runtime_error("Deflate initialization failed");
        setp(input,input+sizeof(input));
    }
    DeflateBuffer(const DeflateBuffer&)=delete;
    DeflateBuffer& operator=(const DeflateBuffer&)=delete;
    ~DeflateBuffer()override{if(active)deflateEnd(&z);}
    void finish(){
        drain(Z_FINISH);
        const bool complete=z.total_in==item.size&&z.total_out==item.compressed;
        active=false;
        if(deflateEnd(&z)!=Z_OK||!complete)throw std::runtime_error("3MF compression finalization failed");
    }
};

// Backpatch each local header so flags stay zero and there is no data
// descriptor. fpos_t also works where long cannot represent the file size.
template<class Emit>
void zip(std::FILE* out,Emit emit){
    std::array items{ZipItem{"[Content_Types].xml"},ZipItem{"_rels/.rels"},ZipItem{"3D/3dmodel.model"}};
    uint32_t offset=0;
    auto append=[&](const Bytes& bytes){
        offset=zipSize(offset,bytes.size());
        zipWrite(out,bytes.data(),bytes.size());
    };
    auto entry=[&](ZipItem& item,auto write){
        if(item.name.size()>0xffffu)throw std::runtime_error("3MF entry name too long");
        item.offset=offset;
        std::fpos_t start,end;
        if(std::fgetpos(out,&start))throw std::runtime_error("3MF position failed");
        auto header=[&]{
            Bytes b;
            b.put<uint32_t>(0x04034b50);b.put<uint16_t>(20);b.put<uint16_t>(0);
            b.put<uint16_t>(8);b.put<uint16_t>(0);b.put<uint16_t>(33);
            item.sizes(b);b.put<uint16_t>(item.name.size());b.put<uint16_t>(0);b.text(item.name);
            return b;
        };
        append(header());
        DeflateBuffer buffer(out,item);
        std::ostream xml(&buffer);
        xml.exceptions(std::ios::badbit|std::ios::failbit);
        write(xml);
        buffer.finish();
        offset=zipSize(offset,item.compressed);
        if(std::fgetpos(out,&end)||std::fsetpos(out,&start))throw std::runtime_error("3MF seek failed");
        const auto finalHeader=header();
        zipWrite(out,finalHeader.data(),finalHeader.size());
        if(std::fsetpos(out,&end))throw std::runtime_error("3MF seek failed");
    };
    entry(items[0],[](std::ostream& xml){xml<<R"(<?xml version="1.0" encoding="UTF-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="model" ContentType="application/vnd.ms-package.3dmanufacturing-3dmodel+xml"/></Types>)";});
    entry(items[1],[](std::ostream& xml){xml<<R"(<?xml version="1.0" encoding="UTF-8"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Target="/3D/3dmodel.model" Id="rel1" Type="http://schemas.microsoft.com/3dmanufacturing/2013/01/3dmodel"/></Relationships>)";});
    entry(items[2],emit);

    const auto cd=offset;
    for(const auto& item:items){
        Bytes b;
        b.put<uint32_t>(0x02014b50);b.put<uint16_t>(20);b.put<uint16_t>(20);b.put<uint16_t>(0);
        b.put<uint16_t>(8);b.put<uint16_t>(0);b.put<uint16_t>(33);
        item.sizes(b);b.put<uint16_t>(item.name.size());
        for(int j=0;j<4;j++)b.put<uint16_t>(0);
        b.put<uint32_t>(0);b.put(item.offset);b.text(item.name);
        append(b);
    }
    static_assert(std::tuple_size_v<decltype(items)><0xffffu);
    Bytes end;
    end.put<uint32_t>(0x06054b50);end.put<uint16_t>(0);end.put<uint16_t>(0);
    end.put<uint16_t>(items.size());end.put<uint16_t>(items.size());
    end.put(offset-cd);end.put(cd);end.put<uint16_t>(0);
    append(end);
}
V vertex(const Mesh& m,size_t i){
    return V(&m.vertProperties[i*m.numProp]);
}
// Local visibility on actual folds. This affects shading only. No strokes
// or depth offsets are drawn over the panel openings. Ray tests are
// restricted to actual returns and the regions around separate pulls.
class Reveal{
    struct Body{
        const Part* part;V lo,hi;
        bool includes(V p)const{
            return p.x>=lo.x&&p.x<=hi.x&&p.y>=lo.y&&p.y<=hi.y&&p.z>=lo.z&&p.z<=hi.z;
        }
    };
    std::vector<Body> surfaces;
    std::vector<Body> grips;
    static constexpr double radius=26.,reach=82.;
public:
    explicit Reveal(const Model& car){
        for(auto& p:car.parts){
            if(p.group=="Handles"&&appearance::bodyPaint(p.mat)){
                Body envelope{&p,low(p.solid)-V(reach),high(p.solid)+V(reach)};
                grips.push_back(envelope);
                surfaces.push_back(envelope);
                continue;
            }
            if(p.group!="Panels"&&p.group!="Closure structure"&&
               p.group!="Door frames"&&p.group!="Cladding"&&p.group!="Door structure"&&
               p.group!="Glazing seals"&&p.group!="Jambs")continue;
            auto span=p.group=="Panels"?reach:radius;
            surfaces.push_back({&p,low(p.solid)-V(span),high(p.solid)+V(span)});
        }
    }
    std::vector<uint8_t> occlusion(const Part& part,const Mesh& mesh)const{
        const size_t n=mesh.vertProperties.size()/mesh.numProp;
        std::vector<uint8_t> light(n,255);
        bool handle=part.group=="Handles"&&appearance::bodyPaint(part.mat);
        bool door=part.group=="Panels"&&part.name.find(" door ")!=std::string::npos;
        if(part.hemVertices.empty()&&!handle)return {};
        auto key=[](V p){return std::array<int,3>{int(std::lround(p.x*1000)),
                                     int(std::lround(p.y*1000)),int(std::lround(p.z*1000))};};
        std::set<std::array<int,3>> edge;
        for(auto p:part.hemVertices)edge.insert(key(p));
        for(size_t i=0;i<n;++i){
            auto p=vertex(mesh,i);
            bool recess=handle||(door&&std::any_of(grips.begin(),grips.end(),
                                       [&](const Body& body){return body.includes(p);}));
            if(!recess&&!edge.contains(key(p)))continue;
            V normal(&mesh.vertProperties[i*mesh.numProp+3]);
            if(length(normal)<.8)continue;
            V a=normalize(cross(normal,std::abs(normal.z)>.83?V{1,0,0}:V{0,0,1}));
            V b=cross(normal,a);
            if(recess){
                // Cosine-weighted directions around each actual handle,
                // including both the underside and its return to the door.
                constexpr int count=41;
                double total=0.;
                for(int k=0;k<count;++k){
                    double r2=(k+.5)/count,theta=k*2.399963229728653;
                    V dir=normal*std::sqrt(1.-r2)+(a*std::cos(theta)+b*std::sin(theta))*std::sqrt(r2);
                    double nearest=1.;
                    for(auto& body:surfaces){
                        if(&part==body.part||!body.includes(p))continue;
                        if(body.part->group!="Panels"&&body.part->group!="Handles")continue;
                        for(auto hit:body.part->solid.RayCast(p+normal*.015,p+dir*reach))
                            nearest=std::min(nearest,hit.distance);
                    }
                    total+=1.-ease((nearest-.45)/.55);
                }
                light[i]=uint8_t(std::lround(255*(.09+.91*std::pow(1.-total/count,1.65))));
                continue;
            }
            std::array<double,9> shadows{};
            for(auto& body:surfaces){
                if(&part==body.part||!body.includes(p))continue;
                for(int k=0;k<9;k++){
                    if(shadows[k]>.93)continue;
                    double theta=(k&7)*pi*.25;
                    double slope=k==8?0.:(k&1?.62:1.32);
                    V dir=normalize(normal+(a*std::cos(theta)+b*std::sin(theta))*slope);
                    auto hits=body.part->solid.RayCast(p+normal*.02,p+dir*radius);
                    for(auto& hit:hits){
                        double d=hit.distance;
                        shadows[k]=std::max(shadows[k],1.-ease((d-.19)/.81));
                    }
                }
            }
            double total=0;for(auto occluded:shadows)total+=occluded;
            light[i]=uint8_t(std::lround(255*(.028+.972*sqr(1.-total/9.))));
        }
        return light;
    }
};
std::array<double,4> color(std::string hex){
    std::array<double,4> values{0,0,0,1};
    for(int k=0;k<3;k++){
        double v=std::stoi(hex.substr(2*k+1,2),nullptr,16)/255.;
        values[k]=(v<=.04045?v/12.92:std::pow((v+.055)/1.055,2.4));
    }
    return values;
}
// Average normals only across already connected smooth glass vertices.
// No positions move and property splits still protect the pane returns.
void softenGlass(Mesh& m){
    const auto n=m.vertProperties.size()/m.numProp;
    std::vector<V> norm(n),acc(n);
    for(size_t i=0;i<n;i++)norm[i]=V(&m.vertProperties[i*m.numProp+3]);
    for(int pass=0;pass<5;pass++){
        acc=norm;
        for(size_t t=0;t<m.triVerts.size();t+=3){
            for(int k=0;k<3;k++){
                auto a=m.triVerts[t+k],b=m.triVerts[t+(k+1)%3];
                if(dot(norm[a],norm[b])>.992){acc[a]+=norm[b];acc[b]+=norm[a];}
            }
        }
        for(size_t i=0;i<n;i++)if(length(acc[i])>.1)norm[i]=normalize(acc[i]);
    }
    for(size_t i=0;i<n;i++)for(int j=0;j<3;j++)m.vertProperties[i*m.numProp+3+j]=norm[i][j];
}
} // namespace

uint32_t writeStlChecked(const fs::path& file,const Solid& s,double scale){
    auto mesh=checked(s,file.filename().string()).GetMeshGL64();
    Bytes data;
    data.text("P2 MY24 | mm | reconstructed display model | no physical fit validation");data.resize(80,0);
    data.put<uint32_t>(mesh.triVerts.size()/3);
    for(size_t t=0;t<mesh.triVerts.size();t+=3){
        // The facet normal belongs to the three coordinates actually
        // written, including after binary32 conversion. Recompute in
        // double to avoid cancellation in thin edge returns.
        auto mm=[&](size_t j){
            auto v=vertex(mesh,mesh.triVerts[t+j])*scale;
            return V{float(v.x),float(v.y),float(v.z)};
        };
        auto a=mm(0),b=mm(1),c=mm(2);
        auto n=cross(b-a,c-a);
        if(!(length(n)>0))throw std::runtime_error("Degenerate triangle at STL serialization");
        for(auto p:{normalize(n),a,b,c})for(int i=0;i<3;i++)data.put<float>(float(p[i]));
        data.put<uint16_t>(0);
    }
    data.save(file);
    return uint32_t(crc32_z(0,data.data(),data.size()));
}

void writeStl(const fs::path& file,const Solid& s,double scale){
    writeStlChecked(file,s,scale);
}

namespace {
void meshXML(std::ostream& xml,const Mesh& m,double scale){
    for(size_t i=0;i<m.vertProperties.size()/m.numProp;i++){
        V p=vertex(m,i)*scale;
        for(int k=0;k<3;k++)p[k]=float(p[k]);
        xml<<"<vertex x=\""<<p.x<<"\" y=\""<<p.y<<"\" z=\""<<p.z<<"\"/>\n";
    }
    xml<<"</vertices><triangles>\n";
    for(size_t t=0;t<m.triVerts.size();t+=3){
        xml<<"<triangle v1=\""<<m.triVerts[t]<<"\" v2=\""<<m.triVerts[t+1]<<"\" v3=\""<<m.triVerts[t+2]<<"\"/>\n";
    }
    xml<<"</triangles></mesh>";
}
// Reserve a sibling exclusively. Only a closed, complete archive may replace
// an older result. Never truncate the destination or reuse a stale partial.
template<class Emit>
void modelPackage(const fs::path& file,Emit emit){
    const auto old=fs::symlink_status(file);
    if(fs::exists(old)){
        // Renaming over a directory entry must not bypass write protection.
        constexpr auto writable=fs::perms::owner_write|fs::perms::group_write|fs::perms::others_write;
        if(!fs::is_regular_file(old)||(old.permissions()&writable)==fs::perms::none||
           !std::fstream(file,std::ios::binary|std::ios::in|std::ios::out))
            throw std::runtime_error("Cannot replace 3MF destination");
    }
    std::random_device random;
    fs::path stage;
    std::FILE* out=nullptr;
    for(int tries=0;tries<16&&!out;++tries){
        stage=file.parent_path()/(".p2-"+std::to_string(random())+".tmp");
        if(stage==file)continue;
#ifdef _WIN32
        out=_wfopen(stage.c_str(),L"wbx");
#else
        out=std::fopen(stage.c_str(),"wbx");
#endif
        if(!out&&errno!=EEXIST)throw std::system_error(errno,std::generic_category(),"Create 3MF");
    }
    if(!out)throw std::runtime_error("Cannot reserve 3MF temporary file");
    try{
        if(fs::exists(old))fs::permissions(stage,old.permissions()&fs::perms::all);
        zip(out,emit);
        if(std::fflush(out)||std::ferror(out))throw std::runtime_error("3MF flush failed");
        if(std::fclose(std::exchange(out,nullptr)))throw std::runtime_error("3MF close failed");
        fs::rename(stage,file);
    }catch(...){
        if(out)std::fclose(out);
        std::error_code ignored;
        fs::remove(stage,ignored);
        throw;
    }
}
std::string xmlName(const std::string& s) {
    std::string out;
    for(auto c:s){
        if(c=='&')out+="&amp;";
        else if(c=='"')out+="&quot;";
        else if(c=='<')out+="&lt;";
        else if(c=='>')out+="&gt;";
        else out+=c;
    }
    return out;
}
void solidXML(std::ostream& xml,const Mesh& m,double scale,bool gauge){
    std::string name=gauge?"1:1 reference gauge | verify reference surface":"MY24 P2 PPP | display model";
    // Serialize exactly the binary32 positions used by the STL writer. 17
    // decimal digits preserve them even when an importer parses as double.
    xml<<std::setprecision(17)<<R"(<?xml version="1.0" encoding="UTF-8"?>
<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">
<metadata name="Title">)"<<name<<R"(</metadata>
<metadata name="Description">Reconstructed shapes, not for part fitment. Scale factor )"
       <<scale<<". "<<modelNotice<<" "<<projectURL<<R"(</metadata>
<resources><object id="1" type="model" name=")"<<name<<R"("><mesh><vertices>
)";
    meshXML(xml,m,scale);
    xml<<"</object></resources><build><item objectid=\"1\"/></build></model>\n";
}

void assemblyXML(std::ostream& xml,const Model& model,double scale){
    xml<<std::setprecision(17)<<R"(<?xml version="1.0" encoding="UTF-8"?>
<model unit="millimeter" xml:lang="en-US" xmlns="http://schemas.microsoft.com/3dmanufacturing/core/2015/02">
<metadata name="Title">P2 MY24 PPP | separate components</metadata>
<metadata name="Description">Reconstructed vehicle in a shared coordinate system. Physical fit unverified. Scale )"
       <<scale<<". "<<modelNotice<<" "<<projectURL<<R"(</metadata>
<resources>
<basematerials id="1">
)";
    std::map<Mat,int> slots;
    for(auto& p:model.parts)if(!slots.contains(p.mat)){
        int i=int(slots.size());slots.emplace(p.mat,i);
        auto& material=finish(p.mat);
        xml<<"<base name=\""<<xmlName(material.name)<<"\" displaycolor=\""<<material.hex<<"FF\"/>\n";
    }
    xml<<"</basematerials>\n";
    int next=2;
    std::map<std::string,std::vector<int>> groups;
    Catalogue catalogue;
    for(auto& part:model.parts){
        int i=next++;
        auto id=catalogue.next(part);
        groups[classify(part).title].push_back(i);
        auto mesh=checked(exchangeMesh(part),id).GetMeshGL64();
        xml<<"<object id=\""<<i<<"\" type=\"model\" name=\""<<xmlName(part.name)
           <<"\" partnumber=\""<<id<<"\" pid=\"1\" pindex=\""<<slots.at(part.mat)
           <<"\"><mesh><vertices>\n";
        meshXML(xml,mesh,scale);
        xml<<"</object>\n";
    }
    // A single build item with named child assemblies protects the shared
    // origin when a slicer would independently drop each object to Z zero.
    auto compound=[&](std::string title,const std::vector<int>& refs){
        int i=next++;
        xml<<"<object id=\""<<i<<"\" type=\"model\" name=\""<<xmlName(title)<<"\"><components>\n";
        for(auto item:refs)xml<<"<component objectid=\""<<item<<"\"/>\n";
        xml<<"</components></object>\n";
        return i;
    };
    std::vector<int> refs;
    for(auto& [name,items]:groups)refs.push_back(compound(name,items));
    int vehicle=compound("P2 MY24 | reference",refs);
    xml<<"</resources><build><item objectid=\""<<vehicle<<"\"/></build></model>\n";
}
} // namespace

void write3mf(const fs::path& file,const Solid& s,double scale,bool gauge){
    auto m=checked(s,file.filename().string()).GetMeshGL64();
    modelPackage(file,[&](std::ostream& xml){solidXML(xml,m,scale,gauge);});
}

void writeAssembly3mf(const fs::path& file,const Model& model,double scale){
    if(model.parts.empty())throw std::invalid_argument("The assembly is empty");
    modelPackage(file,[&](std::ostream& xml){assemblyXML(xml,model,scale);});
}
void writeGlb(const fs::path& file,const Model& model,const Json& inspection) {
    Json doc={{"asset",{{"version","2.0"},{"generator","P2 reference | C++20"}}},{"scene",0},
              {"extras",{{"source_units","mm"},{"units","metre"},{"fit_verified",false},{"axes","source(X,Y,Z) to glTF(X,Z,-Y)"}}}};
    doc["extras"]["model_use"]=modelNotice;
    doc["extras"]["project_url"]=projectURL;
    if(!inspection.is_null())doc["extras"]["p2_inspection"]=inspection;
    for(auto k:{"scenes","nodes","meshes","bufferViews","accessors","materials"})doc[k]=Json::array();
    Bytes bin;
    std::map<Mat,int> materials;
    std::map<std::string_view,int> inserts;
    std::map<std::string,int> groups;
    Json root=Json::array();
    auto accessor=[&](size_t start,int count,int dim,bool indices){
        int view=int(doc["bufferViews"].size());
        doc["bufferViews"].push_back({{"buffer",0},{"byteOffset",start},{"byteLength",bin.size()-start},
                                       {"target",indices?34963:34962}});
        int acc=int(doc["accessors"].size());
        doc["accessors"].push_back({{"bufferView",view},{"count",count},{"componentType",indices?5125:5126},
                                    {"type",dim==3?"VEC3":dim==2?"VEC2":"SCALAR"}});
        return acc;
    };
    Catalogue catalogue;
    Reveal lit(model);
    for(const auto& part:model.parts){
        if(!materials.contains(part.mat)){
            const auto& f=finish(part.mat);
            auto base=color(f.hex);
            Json mat={{"name",f.name},{"pbrMetallicRoughness",{{"baseColorFactor",base},{"roughnessFactor",f.roughness},
                                                               {"metallicFactor",f.metallic}}}};
            if(part.mat==Glass||part.mat==Sky){
                mat["pbrMetallicRoughness"]["baseColorFactor"][3]=part.mat==Glass?.44:.72;
                mat["alphaMode"]="BLEND";
            }
            if(part.mat==Optic||part.mat==TintedOptic){
                mat["pbrMetallicRoughness"]["baseColorFactor"][3]=part.mat==Optic?.087:.134;
                mat["alphaMode"]="BLEND";
            }
            if(f.glow>0)mat["emissiveFactor"]={base[0]*f.glow,base[1]*f.glow,base[2]*f.glow};
            materials[part.mat]=int(doc["materials"].size());
            doc["materials"].push_back(mat);
        }
        if(!groups.contains(part.group)){
            groups[part.group]=int(doc["nodes"].size());root.push_back(groups[part.group]);
            doc["nodes"].push_back({{"name",part.group},{"children",Json::array()}});
        }
        Mesh m=exchangeMesh(part).CalculateNormals(part.group=="Brakes"?27.:42.).GetMeshGL64();
        if(m.numProp<6)throw std::runtime_error("Missing normal properties");
        if((part.mat==Glass||part.mat==Sky)&&part.group!="Side glass")softenGlass(m);
        int n=int(m.vertProperties.size()/m.numProp);
        size_t offset=bin.size();
        std::array<float,3> lo{1.e6f,1.e6f,1.e6f},hi{-1.e6f,-1.e6f,-1.e6f};
        for(int i=0;i<n;i++){
            V p=vertex(m,i)*.001;
            std::array<float,3> coords{float(p.x),float(p.z),-float(p.y)};
            for(int k=0;k<3;k++){float v=coords[k];bin.put(v);lo[k]=std::min(lo[k],v);hi[k]=std::max(hi[k],v);}
        }
        int pos=accessor(offset,n,3,false);
        doc["accessors"][pos]["min"]=lo;doc["accessors"][pos]["max"]=hi;
        offset=bin.size();
        for(int i=0;i<n;i++){
            V p(&m.vertProperties[i*m.numProp+3]);
            p=length(p)>1e-10?normalize(p):V{0,0,1};
            if(part.group=="Side glass"){
                auto analytic=sideGlassNormal(vertex(m,i));
                double alignment=dot(analytic,p);
                if(std::abs(alignment)>.72)p=alignment>0?analytic:-analytic;
            }
            bin.put<float>(p.x);bin.put<float>(p.z);bin.put<float>(-p.y);
        }
        int norm=accessor(offset,n,3,false);
        offset=bin.size();
        for(auto j:m.triVerts)bin.put<uint32_t>(j);
        int idx=accessor(offset,int(m.triVerts.size()),1,true);
        Json primitive={{"attributes",{{"POSITION",pos},{"NORMAL",norm}}},{"indices",idx},{"material",materials.at(part.mat)}};
        // Keep the print mesh intact. UVs index existing vertex records, so
        // no seam splits or geometric perforations are needed. Retain them
        // on the cloth variants for the viewer's live trim switch.
        auto slot=appearance::tileKey(part);
        if(!slot.empty()){
            offset=bin.size();
            for(int i=0;i<n;++i){
                auto uv=appearance::trimCoords(part,vertex(m,i));
                bin.put(uv[0]);bin.put(uv[1]);
            }
            primitive["attributes"]["TEXCOORD_0"]=accessor(offset,n,2,false);
            if(part.mat==ZincTrim){
                if(!inserts.contains(slot)){
                    auto& tex=doc["textures"];
                    auto& images=doc["images"];
                    auto& views=doc["bufferViews"];
                    int id=int(tex.size());
                    const auto& bytes=appearance::tile(slot);
                    images.push_back({{"bufferView",int(views.size())},{"mimeType","image/png"},{"name",slot}});
                    views.push_back({{"buffer",0},{"byteOffset",bin.size()},{"byteLength",bytes.size()}});
                    bin.insert(bin.end(),bytes.begin(),bytes.end());
                    while(bin.size()%4)bin.push_back(0);
                    if(!id)doc["samplers"]=Json::array({{{"magFilter",9729},{"minFilter",9987},
                                                          {"wrapS",10497},{"wrapT",10497}}});
                    tex.push_back({{"sampler",0},{"source",id}});
                    Json mat=doc["materials"][materials.at(part.mat)];
                    mat["extras"]={{"repeat",slot},{"basis","Photographic approximation"}};
                    mat["pbrMetallicRoughness"]["baseColorTexture"]={{"index",id}};
                    inserts[slot]=int(doc["materials"].size());
                    doc["materials"].push_back(std::move(mat));
                }
                primitive["material"]=inserts.at(slot);
            }
        }
        auto factor=lit.occlusion(part,m);
        if(part.tone){
            // Tone and visibility are independent factors. Applying the
            // rocker finish must preserve visibility at all door returns.
            factor.resize(n,255);
            for(int i=0;i<n;i++){
                auto v=part.tone(vertex(m,i),V(&m.vertProperties[i*m.numProp+3]));
                factor[i]=uint8_t((unsigned(factor[i])*unsigned(v)+127)/255);
            }
        }
        if(!factor.empty()){
            auto begin=bin.size();
            for(auto light:factor)bin.insert(bin.end(),{light,light,light,255});
            int vector=accessor(begin,n,4,false);
            auto& attr=doc["accessors"][vector];
            attr["normalized"]=true;attr["type"]="VEC4";attr["componentType"]=5121;
            primitive["attributes"]["COLOR_0"]=vector;
        }
        int next=int(doc["meshes"].size());
        doc["meshes"].push_back({{"name",part.name},{"primitives",Json::array({primitive})}});
        int node=int(doc["nodes"].size());
        doc["nodes"].push_back({{"name",part.name},{"mesh",next},{"extras",component(part,catalogue.next(part))}});
        doc["nodes"][groups[part.group]]["children"].push_back(node);
    }
    doc["scenes"].push_back({{"nodes",root}});
    doc["buffers"]=Json::array({{{"byteLength",bin.size()}}});
    std::string json=doc.dump();
    while(json.size()%4)json+=' ';
    Bytes out;out.put<uint32_t>(0x46546c67);out.put<uint32_t>(2);out.put<uint32_t>(28+json.size()+bin.size());
    out.put<uint32_t>(json.size());out.put<uint32_t>(0x4e4f534a);out.text(json);
    out.put<uint32_t>(bin.size());out.put<uint32_t>(0x004e4942);
    out.insert(out.end(),bin.begin(),bin.end());out.save(file);
}
// A section can visit a vertex twice where an edge lies exactly on the
// cutting plane. Remove only consecutive repeats at DXF text precision.
// The closed flag supplies the last segment without repeating the start.
Poly dxfRing(const Poly& raw,char axis) {
    if(axis!='x'&&axis!='y'&&axis!='z')throw std::invalid_argument("Unknown DXF cut axis");
    if(raw.size()<3)throw std::runtime_error("Malformed raw section");
    auto quantize=[](double x){
        if(!std::isfinite(x))throw std::runtime_error("Non-finite section coordinate");
        return std::round(x*1.e8)*1.e-8;
    };
    auto same=[](P p,P q){return p.x==q.x&&p.y==q.y;};
    Poly result;
    result.reserve(raw.size());
    for(P p:raw){
        if(axis=='x')p={p.y,-p.x};
        if(axis=='y')p={p.x,-p.y};
        P v{quantize(p.x),quantize(p.y)};
        if(result.empty()||!same(result.back(),v))result.push_back(v);
    }
    if(result.size()>1&&same(result.back(),result.front()))result.pop_back();
    // Slice can return the same edge in both directions when the plane
    // only touches a cylindrical boss. A collapsed loop is a contact only
    // if the unrounded points are collinear. Keep rejecting real features
    // that would vanish when rounding coordinates for exchange.
    auto order=[](P a,P b){return a.x==b.x?a.y<b.y:a.x<b.x;};
    auto [first,last]=std::minmax_element(raw.begin(),raw.end(),order);
    P d=*last-*first;
    if(std::all_of(raw.begin(),raw.end(),[&](P p){
        P q=p-*first;
        return static_cast<long double>(q.x)*d.y==static_cast<long double>(q.y)*d.x;
    })){
        auto [lo,hi]=std::minmax_element(result.begin(),result.end(),order);
        return same(*lo,*hi)?Poly{*lo}:Poly{*lo,*hi};
    }
    if(result.size()<3)throw std::runtime_error("Degenerate DXF cut at output precision");
    auto a=result.front(),b=result[1]-a;
    if(std::all_of(result.begin(),result.end(),[&](P p){
        auto q=p-a;return q.x*b.y==q.y*b.x;
    }))throw std::runtime_error("Flattened DXF cut at output precision");
    return result;
}
static void writeDxfEntity(std::ostream& f,const Poly& ring,const std::string& layer){
    if(ring.size()<3){
        // A comment preserves the contact and source without inventing a
        // closed area or introducing a stray cut path for a CAM importer.
        f<<"999\nP2 zero-area contact "<<layer;
        for(P v:ring)f<<" "<<v.x<<","<<v.y;
        f<<"\n";
        return;
    }
    f<<"0\nLWPOLYLINE\n100\nAcDbEntity\n8\n"<<layer
     <<"\n100\nAcDbPolyline\n90\n"<<ring.size()<<"\n70\n1\n";
    for(P v:ring)f<<"10\n"<<v.x<<"\n20\n"<<v.y<<"\n";
}
void writeDxfLoop(std::ostream& f,const Poly& raw,char axis,const std::string& layer){
    auto full=dxfRing(raw,axis);
    if(full.size()<3){writeDxfEntity(f,full,layer);return;}
    // A shaft tangent to the cutting plane can share one point with
    // the section of its head. Trace the closed walks independently at
    // full input precision. The out-and-back edge is a contact only.
    using Key=std::pair<double,double>;
    auto key=[](P p){return Key{p.x,p.y};};
    std::map<Key,size_t> index;
    Poly path;
    // Adjacent corners from two evaluations of the same beam station
    // can differ by a single floating-point step on either axis.
    // Collapse only such consecutive repeats before splitting a walk.
    // Validate the original ring first, and recheck each split at DXF
    // output precision so a thin feature still fails the export.
    auto adjacent=[](double a,double b){return std::nextafter(a,b)==b;};
    for(size_t j=0;j<=raw.size();++j){
        auto p=raw[j%raw.size()];
        if(j<raw.size()&&!path.empty()&&adjacent(path.back().x,p.x)&&adjacent(path.back().y,p.y))continue;
        auto [it,added]=index.emplace(key(p),path.size());
        if(added){path.push_back(p);continue;}
        auto start=it->second;
        if(start+1==path.size())continue;
        Poly piece(path.begin()+start,path.end());
        piece.push_back(p);
        writeDxfEntity(f,dxfRing(piece,axis),layer);
        while(path.size()>start+1){
            index.erase(key(path.back()));
            path.pop_back();
        }
    }
    if(path.size()!=1)throw std::runtime_error("Open DXF section walk");
}
void writeDXF(const fs::path& file,const std::vector<Poly>& rings,char axis,double d,const std::string& label){
    std::ofstream f(file);f.exceptions(std::ios::badbit|std::ios::failbit);
    f<<std::fixed<<std::setprecision(8)
     <<"999\n"<<label<<" in mm at "<<axis<<"="<<d;
    dxf::layers(f,{"REFERENCE_ONLY"});
    for(const auto& raw:rings)writeDxfLoop(f,raw,axis,"REFERENCE_ONLY");
    f<<"0\nENDSEC\n0\nEOF\n";
}
} // namespace p2
