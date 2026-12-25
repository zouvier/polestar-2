// Independent STEP-only test for common material in the installed assembly.
// Run p2_neighbours separately when actual nearest distances are required.
#include "step-check.hpp"
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

namespace {
using namespace verification;
using Clock=std::chrono::steady_clock;
struct Pair {size_t i,j;int classes=0;double guard=0.;};
} // namespace

int main(int argc,char** argv)try{
    if(argc<2||argc>5)throw std::invalid_argument("Usage: p2_interference root [output.json] [jobs] [--screen]");
    fs::path root=argv[1],out=argc>2?fs::path(argv[2]):root/"reports"/"native-static.json";
    unsigned jobs=argc>=4?std::stoul(argv[3]):4u;
    bool screen=argc==5;
    if(!jobs||jobs>24||(screen&&std::string(argv[4])!="--screen"))throw std::invalid_argument("Bad job count or switch");
    const auto start=Clock::now();
    auto elapsed=[&]{return std::chrono::duration<double>(Clock::now()-start).count();};
    Vehicle car(root);
    size_t n=car.parts.size(),spans=0,unbounded=0;
    std::vector<Surface> data;
    data.reserve(n);
    for(auto& part:car.parts){
        auto& tree=data.emplace_back(part).tree;
        spans+=tree.cells.size();
        if(tree.nodes.empty())unbounded++;
    }
    std::cerr<<elapsed()<<"s "<<spans<<" Bezier cells. "<<unbounded<<" products need kernel fallback\n";
    std::vector<Pair> candidates;
    for(size_t i=0;i<n;++i)for(size_t j=0;j<i;++j){
        double guard=clearance+data[i].tolerance+data[j].tolerance;
        if(car.parts[i].bounds.Distance(car.parts[j].bounds)<=guard)candidates.push_back({j,i,0,guard});
    }
    std::vector<Json> rows(candidates.size());
    std::atomic<size_t> next{};
    std::mutex io;
    auto work=[&]{
        for(;;){
            size_t k=next++;
            if(k>=candidates.size())return;
            auto& pair=candidates[k];
            const auto& [i,j,classes,h]=pair;
            const auto& a=car.parts[i];const auto& b=car.parts[j];
            Json record{{"ids",{a.id,b.id}},{"guard_mm",h}};
            auto begin=elapsed();
            try{
                bool apart=false;
                bool distinct=separate(a,b,data[i],data[j],h,pair.classes,apart);
                record["separate_enclosures"]=apart;
                if(distinct)
                    record["test"]="bounds and containment";
                else if(screen)record["test"]="pending";
                else{
                    record["test"]="solid common";
                    commonTest(a,b,record);
                }
            }catch(const Standard_Failure& e){record["error"]=e.GetMessageString();}
             catch(const std::exception& e){record["error"]=e.what();}
            record["classifications"]=classes;
            {
                std::lock_guard lock(io);
                if(!record.contains("test")||record.at("test")!="bounds and containment")
                    std::cerr<<k<<" "<<elapsed()-begin<<"s "<<record.dump()<<std::endl;
            }
            rows[k]=std::move(record);
        }
    };
    std::vector<std::thread> workers;
    for(unsigned j=1;j<jobs;j++)workers.emplace_back(work);
    work();
    for(auto& w:workers)w.join();
    size_t pending=0,failed=0,shared=0,warnings=0,commons=0,classifications=0;
    for(auto& r:rows){
        if(r.contains("error"))failed++;
        if(r.value("test","")=="pending")pending++;
        if(r.value("warnings",false))warnings++;
        if(r.value("common_solids",0)>0)shared++;
        if(r.contains("common_solids"))commons++;
        classifications+=r.value("classifications",0);
    }
    size_t pairs=n*(n-1)/2;
    Json result{{"source","cad/vehicle.step"},{"products",n},{"pairs",pairs},
                {"scope","Static STEP pair comparisons only, no motion or physical fit claim"},
                {"fit_verified",false},{"screen_only",screen},{"guard_mm",clearance},
                {"box_separated",pairs-candidates.size()},{"cells",spans},{"fallback_products",unbounded},
                {"shell_classifications",classifications},{"solid_commons",commons},{"common_bodies",shared},
                {"errors",failed},{"warnings",warnings},{"unchecked",pending},{"candidates",std::move(rows)}};
    save(out,result);
    std::cerr<<elapsed()<<"s "<<pairs<<" pairs, "<<candidates.size()<<" close boxes, "<<commons
             <<" solid tests, "<<pending<<" pending, "<<shared<<" overlaps, "<<warnings
             <<" warnings, "<<failed<<" failures\n";
    return failed||shared||pending?1:0;
}catch(const Standard_Failure& e){std::cerr<<e.GetMessageString()<<'\n';return 2;}
catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 2;}
