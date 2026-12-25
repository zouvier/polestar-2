#include "reach.hpp"
#include "dxf.hpp"
#include "p2/assembly.hpp"
#include "p2/linkages.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <set>
#include <stdexcept>

namespace p2 {
namespace {
using Cloud=std::vector<V>;
struct Group {
    // Only tracks sharing the same transform can be reduced together.
    std::map<std::string,Cloud> tracks;
    std::vector<std::string> components;
};
Cloud vertices(const Solid& s){
    auto mesh=s.GetMeshGL64();
    Cloud v;
    v.reserve(mesh.vertProperties.size()/mesh.numProp);
    for(size_t i=0;i<mesh.vertProperties.size();i+=mesh.numProp)
        v.emplace_back(mesh.vertProperties.data()+i);
    if(v.empty())throw std::runtime_error("Empty opening geometry");
    return v;
}
double turn(P a,P b,P c){
    return (b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
}
// Monotone chain. Quantize first at DXF precision to avoid zero edges
// where coincident samples come from two overlapping projections.
Poly boundary(Poly cloud){
    for(auto& p:cloud)for(int i=0;i<2;i++)p[i]=std::round(p[i]*1.e8)*1.e-8;
    std::sort(cloud.begin(),cloud.end(),[](P a,P b){return a.x<b.x||(a.x==b.x&&a.y<b.y);});
    Poly ring;
    for(int k=0;k<2;k++){
        size_t start=ring.size();
        for(auto p:cloud){
            while(ring.size()>=start+2&&turn(ring[ring.size()-2],ring.back(),p)<=1.e-11)ring.pop_back();
            ring.push_back(p);
        }
        if(ring.size()>start)ring.pop_back();
        std::reverse(cloud.begin(),cloud.end());
    }
    if(ring.size()<3)throw std::runtime_error("Degenerate projected bounds");
    return ring;
}
Json coords(V p){return {p.x,p.y,p.z};}
Json xy(const Poly& p){
    Json j=Json::array();
    for(auto v:p)j.push_back({v.x,v.y});
    return j;
}
struct Peak {
    double value=-std::numeric_limits<double>::infinity(),degrees{};
    V point{},source{};
    std::string track;
    void observe(double v,double a,V p,V original,const std::string& t){
        if(v>value)*this={v,a,p,original,t};
    }
    Json dump()const{
        return {{"mm",value},{"degrees",degrees},{"point_mm",coords(point)},
                {"source_mm",coords(source)},{"track",track}};
    }
};
void writeDrawing(const fs::path& file,const std::string& name,bool plan,
                  const std::vector<std::pair<std::string,Poly>>& rings){
    std::ofstream f;
    f.exceptions(std::ios::badbit|std::ios::failbit);
    f.open(file);
    f<<"999\n"<<name<<" | mm | "<<(plan?"X rearward, Y vehicle right":"X rearward, Z up")
     <<" | sampled convex projections, estimated pivots, windows up and mirrors out. Fit unverified.";
    std::vector<std::string> names;
    for(auto& [layer,_]:rings)names.push_back(layer);
    dxf::layers(f,names);
    f<<std::fixed<<std::setprecision(8);
    // The coordinates are projected already. 'z' preserves both signs.
    for(auto& [layer,ring]:rings)writeDxfLoop(f,ring,'z',layer);
    f<<"0\nENDSEC\n0\nEOF\n";
    f.close();
}
Json examine(const fs::path& dir,const std::string& name,Group& g){
    const double limit=links::channels().at(name).maximum;
    const bool plan=name.find("door")!=std::string::npos;
    const double side=name.ends_with("-l")?-1.:1.;
    const int last=int(std::lround(limit*10.));
    if(g.tracks.empty()||last<=0||std::abs(last/10.-limit)>1e-8)
        throw std::runtime_error("Invalid opening "+name);
    const auto file=name+".dxf";
    Json study={{"file",file},{"plane",plan?"XY":"XZ"},{"limit_deg",limit},{"components",g.components},
                {"tracks",Json::array()},{"samples",Json::array()},{"guides",Json::array()}};
    size_t count=0;
    for(auto& [key,cloud]:g.tracks){
        study["tracks"].push_back(key);
        // Convex hull commutes with rigid motion and linear projection.
        // All material coordinates remain in the installed vehicle frame.
        auto support=Solid::Hull(cloud);
        if(support.Status()!=Solid::Error::NoError||support.IsEmpty())
            throw std::runtime_error("Could not form a support hull for "+key);
        cloud=vertices(support);
        count+=cloud.size();
    }
    Peak height,forward,aft,out;
    std::vector<std::pair<std::string,Poly>> rings;
    Poly combined;
    auto planar=[&](V v){return P{v.x,plan?v.y:v.z};};
    for(int tick=0;tick<=last;++tick){
        double angle=tick/10.;
        links::Settings setting{{name,angle}};
        V lo{1.e9},hi{-1.e9};
        Poly points;
        points.reserve(count);
        for(auto& [t,cloud]:g.tracks){
            auto motion=links::resolve(t,setting);
            for(auto v:cloud){
                V p=motion.apply(v);
                height.observe(p.z,angle,p,v,t);
                aft.observe(p.x,angle,p,v,t);
                forward.observe(-p.x,angle,p,v,t);
                out.observe(side*p.y,angle,p,v,t);
                for(int i=0;i<3;i++){
                    lo[i]=std::min(lo[i],p[i]);
                    hi[i]=std::max(hi[i],p[i]);
                }
                points.push_back(planar(p));
            }
        }
        auto ring=boundary(std::move(points));
        combined.insert(combined.end(),ring.begin(),ring.end());
        study["samples"].push_back({angle,lo.x,lo.y,lo.z,hi.x,hi.y,hi.z});
        if(tick%100==0||tick==last){
            std::string layer=tick==0?"CLOSED":(tick==last?"OPEN":"ANGLE_"+std::to_string(tick/10));
            study["guides"].push_back({{"degrees",angle},{"layer",layer},{"outline",xy(ring)}});
            rings.emplace_back(layer,std::move(ring));
        }
    }
    auto projection=boundary(std::move(combined));
    study["envelope"]=xy(projection);
    rings.emplace_back("SAMPLED_HULL",std::move(projection));
    study["highest"]=height.dump();
    study["rearward"]=aft.dump();
    auto nose=forward.dump();
    nose["mm"]=-forward.value;
    study["foremost"]=nose;
    if(plan)study["outboard"]=out.dump();
    writeDrawing(dir/file,name,plan,rings);
    return study;
}
} // namespace

Json openingReach(const fs::path& dir,const Model& model){
    fs::create_directories(dir);
    std::map<std::string,Group> openings;
    for(const auto name:{"hood","liftback","front-door-l","front-door-r","rear-door-l","rear-door-r"})
        openings.try_emplace(name);
    Catalogue catalogue;
    for(auto& part:model.parts){
        auto id=catalogue.next(part);
        std::string track=links::track(part);
        if(track.empty())continue;
        std::string owner=links::channel(track);
        while(!links::channels().at(owner).parent.empty())owner=links::channels().at(owner).parent;
        if(!openings.contains(owner))continue;
        auto& group=openings.at(owner);
        group.components.push_back(id);
        auto& points=group.tracks[track];
        auto cloud=vertices(exchangeMesh(part));
        points.insert(points.end(),cloud.begin(),cloud.end());
    }
    Json result={{"units","mm"},{"sample_interval_deg",.1},{"fit_verified",false},
                 {"frame","X rearward from nose, Y vehicle right from centre, Z up from nominal ground"},
                 {"projection","Convex outlines across moving parts with all windows up and mirrors extended. Voids filled. SAMPLED_HULL combines all samples. Estimated motions, no between-sample bound or vehicle clearance guarantee."},
                 {"columns",{"degrees","min_x","min_y","min_z","max_x","max_y","max_z"}},
                 {"nominal",{{"length",Car::length},{"width",Car::width},{"mirror_span",Car::span},{"height",Car::height}}}};
    for(auto& [name,group]:openings)result["openings"][name]=examine(dir,name,group);
    writeJson(dir/"index.json",result);
    return result;
}
} // namespace p2
