// Audit interfaces in the installed STEP, independent of the GLB checks.
// Use broad bounds to discard disjoint solids, then paired face bounds
// for proximity. A wholly nested body may have no nearby face. In that
// case the solid test is still necessary. Numeric settings are search
// parameters for this model only.
#include "step-read.hpp"
#include "step-common.hpp"
#include <BRepExtrema_DistShapeShape.hxx>
#include <BRep_Builder.hxx>
#include <TopoDS_Compound.hxx>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <mutex>
#include <thread>

namespace {
using namespace verification;
using Clock=std::chrono::steady_clock;
using Shape=TopoDS_Shape;
constexpr double radius=.80, reach=radius+.05, contact=.0001;
struct Face {Shape face;Bnd_Box box;};
using Faces=std::vector<Face>;
using FaceGroups=std::vector<Faces>;
struct Pair {
    size_t i,j;
    double bound;
    size_t work;
};
struct Subset {
    TopoDS_Compound group;
    int n{};
    Subset(const Faces& a,const Faces& b){
        BRep_Builder builder;
        builder.MakeCompound(group);
        for(auto& x:a){
            for(auto& y:b)if(x.box.Distance(y.box)<=reach){
                builder.Add(group,x.face);
                ++n;
                break;
            }
        }
    }
};
bool encloses(const Bnd_Box& a,const Bnd_Box& b){
    auto lo=a.CornerMin(),hi=a.CornerMax(),p=b.CornerMin(),q=b.CornerMax();
    for(int k=1;k<=3;k++)if(lo.Coord(k)>p.Coord(k)+.01||hi.Coord(k)<q.Coord(k)-.01)return false;
    return true;
}
Json compare(const Vehicle& car,const FaceGroups& faces,Pair p,bool allCommons){
    const auto& a=car.parts[p.i];
    const auto& b=car.parts[p.j];
    Json result={{"ids",{a.id,b.id}},{"products",{a.name,b.name}},{"box_gap_mm",p.bound}};
    try{
        const auto& x=faces[p.i];
        const auto& y=faces[p.j];
        Subset f(x,y),g(y,x);
        bool nested=encloses(a.bounds,b.bounds)||encloses(b.bounds,a.bounds);
        bool touching=false;
        if((f.n>0)!=(g.n>0))throw std::runtime_error("Asymmetric face bounds");
        if(f.n){
            BRepExtrema_DistShapeShape distance(f.group,g.group,1.e-5);
            if(!distance.IsDone()||!distance.NbSolution())throw std::runtime_error("No distance result");
            double gap=distance.Value();
            if(!std::isfinite(gap)||gap<0)throw std::runtime_error("Invalid distance");
            if(gap<=radius){
                auto u=distance.PointOnShape1(1),v=distance.PointOnShape2(1);
                result["gap_mm"]=gap;
                result["a_mm"]={u.X(),u.Y(),u.Z()};
                result["b_mm"]={v.X(),v.Y(),v.Z()};
                touching=gap<=contact;
            }
        }
        result["face_subset"]={f.n,g.n};
        result["nested_bounds"]=nested;
        if(touching||nested||(allCommons&&f.n&&p.bound<.001))commonTest(a,b,result);
    }catch(const Standard_Failure& failure){
        result["error"]=failure.GetMessageString();
    }catch(const std::exception& e){result["error"]=e.what();}
    return result;
}
} // namespace

int main(int argc,char**argv)try{
    using namespace verification;
    if(argc<2||argc>5)throw std::invalid_argument("Usage: p2_neighbours root [output.json] [jobs] [--common]");
    fs::path root=argv[1],out=argc>2?fs::path(argv[2]):root/"reports"/"native-gaps.json";
    unsigned jobs=argc>=4?std::stoul(argv[3]):3u;
    if(!jobs||jobs>32)throw std::invalid_argument("Expected 1-32 jobs");
    bool allCommons=argc>4;
    if(allCommons&&std::string(argv[4])!="--common")throw std::invalid_argument("Unexpected switch");
    auto start=Clock::now();
    auto seconds=[&]{return std::chrono::duration<double>(Clock::now()-start).count();};
    Vehicle car(root);
    FaceGroups faces(car.parts.size());
    std::vector<Pair> candidates;
    for(size_t i=0;i<car.parts.size();++i){
        auto& p=car.parts[i];
        for(TopExp_Explorer it(p.shape,TopAbs_FACE);it.More();it.Next()){
            auto face=it.Current();
            Bnd_Box box;
            BRepBndLib::AddOptimal(face,box,false,true);
            faces[i].push_back({face,box});
        }
        for(size_t j=0;j<i;j++){
            double gap=p.bounds.Distance(car.parts[j].bounds);
            if(gap<=reach)candidates.push_back({j,i,gap,faces[i].size()*faces[j].size()});
        }
    }
    // Schedule expensive intersections first. Store findings in a
    // deterministic order irrespective of the number of worker threads.
    std::stable_sort(candidates.begin(),candidates.end(),[](auto& l,auto& r){return l.work>r.work;});
    std::vector<Json> found(candidates.size());
    std::atomic<size_t> next=0;
    std::mutex io;
    std::cerr<<seconds()<<"s "<<candidates.size()<<" pairs pass the box screen\n";
    auto run=[&]{
        while(true){
            auto k=next++;
            if(k>=candidates.size())return;
            auto& rec=found[k];
            auto begin=seconds();
            rec=compare(car,faces,candidates[k],allCommons);
            std::lock_guard lock(io);
            std::cout<<k<<' '<<seconds()-begin<<"s "<<rec.dump()<<std::endl;
        }
    };
    std::vector<std::thread> workers;
    for(unsigned i=1;i<jobs;i++)workers.emplace_back(run);
    run();
    for(auto& w:workers)w.join();
    size_t n=car.parts.size(),total=n*(n-1)/2;
    Json report={{"source","cad/vehicle.step"},{"units","mm"},{"products",n},{"pairs",total},
                 {"radius_mm",radius},{"box_guard_mm",reach-radius},{"touch_threshold_mm",contact},
                 {"separated_boxes",total-candidates.size()},{"test_all_candidates",allCommons},
                 {"scope","Static digital boundary proximity only. No physical clearances or tolerance data."}};
    size_t near=0,zero=0,commons=0,fail=0,warn=0,clashes=0;
    for(auto& rec:found){
        if(rec.contains("error"))++fail;
        if(rec.contains("gap_mm")){
            ++near;
            if(rec["gap_mm"].get<double>()<=contact)++zero;
        }
        if(rec.contains("common_solids")){
            ++commons;
            if(rec.at("warnings").get<bool>())++warn;
            if(rec.at("common_solids").get<int>())++clashes;
        }
    }
    report["candidates"]=std::move(found);
    report["within_radius"]=near;
    report["touching"]=zero;
    report["solid_tests"]=commons;
    report["failures"]=fail;
    report["warnings"]=warn;
    report["common_bodies"]=clashes;
    save(out,report);
    std::cerr<<seconds()<<"s "<<total<<" pairs, "<<near<<" close, "<<zero<<" contacts, "<<commons
             <<" solid tests, "<<clashes<<" overlaps, "<<warn<<" warnings, "<<fail<<" failures\n";
    return (fail||clashes)?1:0;
}catch(const Standard_Failure& e){std::cerr<<e.GetMessageString()<<'\n';return 2;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
