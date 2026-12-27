#include "p2/appearance.hpp"
#include "seat_trim.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <zlib.h>
#include <string>
#include <stdexcept>

namespace p2::appearance {
namespace {
struct Option {const char* id;Mat mat;};
constexpr Option paints[]={{"magnesium",Paint},{"snow",SnowPaint},{"thunder",ThunderPaint},
                           {"midnight",MidnightPaint},{"jupiter",JupiterPaint},{"space",SpacePaint}};
constexpr Option trims[]={{"zinc",ZincTrim},{"slate",SlateTrim},{"charcoal",CharcoalTrim}};
Mat lookup(const auto& entries,std::string_view key){
    for(auto e:entries)if(e.id==key)return e.mat;
    throw std::invalid_argument("Unknown finish "+std::string(key)+". See p2 finishes.");
}
Json swatch(Mat m){
    const auto& f=finish(m);
    return {{"name",f.name},{"hex",f.hex},{"metalness",f.metallic},{"roughness",f.roughness}};
}
bool upholstery(Mat m){return m==Fabric||m==ZincNap||m==ZincStitch||m==ZincTrim||m==SlateTrim||m==CharcoalTrim;}
} // namespace
bool bodyPaint(Mat m){
    for(auto option:paints)if(option.mat==m)return true;
    return false;
}
Scheme choose(std::string paint,std::string seats){
    lookup(paints,paint);lookup(trims,seats);
    return {paint,seats};
}
std::string_view role(const Part& p){
    const auto& g=p.group;
    const auto& n=p.name;
    auto has=[&](std::string_view token){return n.find(token)!=std::string::npos;};
    // White housings, moulded clips, the power marking and the cabin
    // textiles share stock colours with other parts. Keep them independent.
    if(g=="Door trim"){
        // Zinc wraps the large inset and the padded pull. The lower
        // textile band and ribs on the back are separate, dark pieces.
        if(has("upper pad")||has("armrest pad")||has("elbow cushion"))return "bolster";
        if(has("grip seam"))return "stitch";
    }
    if(g=="Cockpit"&&(n=="Fascia edge"||n=="Textile fascia"))return "ash";
    if(g=="Centre console"&&n=="Selector surround")return "ash";
    if(g=="Centre console"&&n=="Armrest insert")return "bolster";
    // The small bight covers and their surrounds match the upholstery
    // colour in Zinc photos. The guide slot and belt parts stay dark.
    if(g=="Rear seats"&&(has("guide cover")||has("guide surround")))return "bolster";
    if(bodyPaint(p.mat)){
        if(g=="Bulkhead fittings"||g=="Cooling"||g=="Cladding"||g=="Markings"||has("post clip"))return "";
        return "paint";
    }
    if(!upholstery(p.mat)||has(" core")||has("underpad")||has("load face"))return "";
    if(g=="Front seats"||g=="Rear seats"||g=="Backrest L"||g=="Backrest R"||
       g=="Rear armrest"||g=="Centre restraint"){
        if(has("stitch")||has("fell")||has("piping")||has("seam"))return "stitch";
        if(has("shoulder band"))return "nap";
        // The returns and centre seat are plain. The
        // lower lumbar and thigh panels have the finer perforation.
        if(has("apron"))return "bolster";
        if(has("lumbar insert")||has("Cushion centre")||has("Bench seat insert")||has("Thigh cushion")||
           has("Bench nose")||has("Bench pad")||has("Backrest pad")||
           n=="Backrest L"||n=="Backrest R"||n=="Squab L"||n=="Squab R")return "cushion";
        if(has("backrest insert")||has("yoke")||has("Rear restraint face")||
           n=="Head restraint L"||n=="Head restraint R")return "perforated";
        return "bolster";
    }
    return "";
}
void apply(Model& model,const Scheme& scheme){
    const Mat paint=lookup(paints,scheme.paint),seat=lookup(trims,scheme.seats);
    for(auto& p:model.parts){
        auto key=role(p);
        if(key=="paint")p.mat=paint;
        else if(key=="ash")p.mat=seat==ZincTrim?LightAsh:Cabin;
        else if(key=="stitch"&&seat==ZincTrim)p.mat=ZincStitch;
        else if(key=="nap"&&seat==ZincTrim)p.mat=ZincNap;
        else if(!key.empty())p.mat=seat;
        else if(p.mat==Paint)p.mat=NeutralPlastic;
    }
}

// Display-only repeat for the Zinc inserts. A full tile has an even number
// of staggered rows, so each edge wraps on the same pitch. The omissions are
// whole perforations, leaving smooth diagonal fields among the small holes.
// The repeat and dot size are inferred from photos, not a cutting template.
namespace {
struct Sheet {
    int nx,ny;
    double w,h,top;
};
constexpr Sheet repeat{512,512,47.2,49.44,0.};
constexpr Sheet headrest{1024,1024,240.,seat::headChartHeight,seat::headChartTop};
constexpr Sheet yoke{2048,1024,480.,240.,1060.};
constexpr double pitch=2.36, rise=2.06, width=20*pitch, height=24*rise;
using Bytes=std::vector<uint8_t>;

double sample(double x,double y,bool bands,double limit){
    int j=int(std::floor(y/rise));
    double shift=j%2?.75:.25;
    int i=int(std::round(x/pitch-shift));
    double cx=(i+shift)*pitch,cy=(j+.5)*rise;
    if(std::abs(cx)>limit)return .976;
    if(bands){
        // The two columns tilt in opposite directions and are staggered
        // by half a period. Wrap the centre as well as the sample point.
        double u=cx-width*std::floor(cx/width);
        double v=u<width*.5 ? cy-.89*(u-width*.25) : cy+.89*(u-width*.75)+height*.5;
        if(v-height*std::floor(v/height)<18.6)return .976;
    }
    double dx=x-cx,dy=y-cy,dist=std::sqrt(dx*dx+dy*dy);
    if(dist>.655)return .976;
    if(dist<.383)return .045;
    if(dist<.493)return .045+(.76-.045)*(dist-.383)/.11;
    return std::lerp(.76+.17*dy/dist,.976,(dist-.493)/.162);
}

void u32(Bytes& b,uint32_t n){
    for(int shift=24;shift>=0;shift-=8)b.push_back(uint8_t(n>>shift));
}
void chunk(Bytes& b,const char (&tag)[5],const Bytes& data){
    u32(b,uint32_t(data.size()));
    auto start=b.size();
    b.insert(b.end(),tag,tag+4);
    b.insert(b.end(),data.begin(),data.end());
    u32(b,uint32_t(crc32_z(0,b.data()+start,b.size()-start)));
}
Bytes makeTile(bool bands,Sheet sheet=repeat){
    // Base-colour textures in glTF are sRGB. Use an 8-bit greyscale PNG.
    auto [nx,ny,w,h,top]=sheet;
    Bytes raw;
    raw.reserve(ny*(nx+1));
    for(int row=0;row<ny;++row){
        raw.push_back(0);
        double y[2],limit[2];
        for(int k:{0,1}){
            y[k]=h*(row+.25+.5*k)/ny;
            double z=top-(std::floor(y[k]/rise)+.5)*rise;
            limit[k]=top>0.?seat::perforationLimit(top==headrest.top,z):1.e5;
        }
        for(int col=0;col<nx;++col){
            double sum=0;
            for(int k:{0,1})for(double dx:{.25,.75})
                sum+=sample(w*((col+dx)/nx-(top>0.?.5:0.)),y[k],bands,limit[k]);
            raw.push_back(uint8_t(std::lround(255.*(1.055*std::pow(sum*.25,1./2.4)-.055))));
        }
    }
    Bytes b={137,80,78,71,13,10,26,10},meta;
    u32(meta,nx);u32(meta,ny);
    meta.insert(meta.end(),{8,0,0,0,0});
    chunk(b,"IHDR",meta);
    uLongf size=compressBound(raw.size());
    Bytes z(size);
    if(compress2(z.data(),&size,raw.data(),raw.size(),9)!=Z_OK)throw std::runtime_error("Trim compression");
    z.resize(size);
    chunk(b,"IDAT",z);chunk(b,"IEND",{});
    return b;
}
} // namespace

std::string_view tileKey(const Part& p){
    auto face=role(p);
    if(face=="cushion")return face;
    if(face!="perforated")return "";
    if(p.name.starts_with("Head restraint "))return "headrest";
    if(p.name.starts_with("Shoulder yoke"))return "yoke";
    return face;
}
std::array<float,2> trimCoords(const Part& p,V point){
    auto key=tileKey(p);
    if(key=="headrest"||key=="yoke"){
        auto chart=key=="headrest"?headrest:yoke;
        double u=point.y-std::copysign(tracks::mid,point.y);
        return {float(.5+u/chart.w),float((chart.top-point.z)/chart.h)};
    }
    if(p.name.find("lumbar insert")!=std::string::npos){
        // Project along the side of the bolster. Both inserts are
        // handed. Use the distance from the seat centre for the turn.
        double a=std::abs(std::abs(point.y)-tracks::mid);
        double t=.975*point.z+.221*point.x;
        return {float((.79*a-.614*(.975*point.x-.221*point.z))/width),float(-t/height)};
    }
    bool upright=role(p)=="perforated"||p.name.starts_with("Backrest");
    double along=upright? .9510565163*point.z+.3090169944*point.x : point.x;
    return {float(point.y/width),float(-along/height)};
}
const std::vector<uint8_t>& tile(std::string_view slot){
    static const Bytes bands=makeTile(true),dots=makeTile(false);
    if(slot=="headrest"){static const Bytes face=makeTile(true,headrest);return face;}
    if(slot=="yoke"){static const Bytes shoulders=makeTile(true,yoke);return shoulders;}
    if(slot=="perforated")return bands;
    if(slot=="cushion")return dots;
    throw std::invalid_argument("Untextured finish");
}
void writeTrim(const fs::path& folder){
    fs::create_directories(folder);
    for(const std::string slot:{"perforated","cushion","headrest","yoke"}){
        const auto& b=tile(slot);
        std::ofstream file(folder/(slot+".png"),std::ios::binary);
        file.exceptions(std::ios::badbit|std::ios::failbit);
        file.write(reinterpret_cast<const char*>(b.data()),std::streamsize(b.size()));
        file.close();
    }
}

Json report(const Scheme& chosen){
    auto body=Json::array(),seats=Json::array();
    for(auto [id,m]:paints){
        auto c=swatch(m);c["id"]=id;body.push_back(c);
    }
    for(auto [id,m]:trims){
        auto c=swatch(m);c["id"]=id;c["ash"]=swatch(m==ZincTrim?LightAsh:Cabin);
        c["stitch"]=swatch(m==ZincTrim?ZincStitch:m);c["nappa"]=m==ZincTrim;
        c["nap"]=swatch(m==ZincTrim?ZincNap:m);
        seats.push_back(c);
    }
    return {{"paint",chosen.paint},{"seats",chosen.seats},{"exterior",body},{"interior",seats},
            {"basis","MY24 brochure pp. 38–45. Approximate display colours. Seat shapes are shared across finishes."}};
}
} // namespace p2::appearance
