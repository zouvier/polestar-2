#include "p2/contact.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace p2 {
namespace {
Json xyz(V v){return {v.x,v.y,v.z};}
using contact::Axes;
constexpr int cuts=3;
using Samples=std::vector<std::array<double,cuts>>;

void bodySamples(const Solid& skin,const Axes& ax,const Gauge& g,double step,Samples& out) {
    for(size_t i=0;i<out.size();i++)for(int j=0;j<cuts;j++){
        V origin=ax.station*(g.station+(j-1)*g.thickness/2)+ax.travel*(g.start+i*step);
        for(auto& hit:skin.RayCast(origin+ax.out*6500.,origin-ax.out*6500.))
            out[i][j]=std::max(out[i][j],dot(hit.position,ax.out));
    }
}
} // namespace

static Json gaugeImpl(const fs::path& dir,const Gauge& g,const Solid& skin,const fs::path& scan,
                      const contact::Selection* selected) {
    const auto ax=contact::axes(g.view);
    const double lengthMM=g.end-g.start;
    if(!(g.thickness>=1&&g.thickness<=15&&g.spacing>=.1&&g.spacing<=5&&
        lengthMM>=15&&lengthMM<=1000&&std::abs(g.station)<5000&&std::abs(g.start)<5000&&std::abs(g.end)<5000))
        throw std::invalid_argument("Gauge range must increase by 15 to 1000 mm. Check thickness and spacing");
    int n=int(std::ceil(lengthMM/g.spacing));
    double step=lengthMM/n;
    if(!std::isfinite(g.standOff)||g.standOff<0.)throw std::invalid_argument("Invalid gauge stand-off");
    contact::Trace trace;
    trace.lift=g.standOff;
    contact::Selection raw;
    const bool adaptive=selected||!scan.empty();
    const auto& source=selected?*selected:raw;
    Samples samples(n+1);
    for(auto& row:samples)row.fill(-std::numeric_limits<double>::infinity());
    if(selected){
        if(fs::exists(dir)&&(!fs::is_directory(dir)||!fs::is_empty(dir)))
            throw std::invalid_argument("Use a new or empty output directory for a selected gauge");
        trace=contact::trace(source,g,n);
        samples=std::move(trace.planes);
    }else if(scan.empty())bodySamples(skin,ax,g,step,samples);
    else{
        for(auto name:{"gauge.3mf","gauge.stl","gauge.dxf","gauge-in-place.step","gauge-in-place-mm.stl","profile.json"})
            if(fs::exists(dir/name)&&fs::equivalent(dir/name,scan))
                throw std::invalid_argument("Output would overwrite scan");
        trace=contact::trace(source,g,n,scan);
        samples=std::move(trace.planes);
    }
    double lo=1.e9,hi=-1.e9,variation=trace.variation;
    Poly profile; Json values=Json::array();
    for(size_t i=0;i<samples.size();i++){
        if(adaptive) {
            auto [travel,depth]=trace.edge[i];
            lo=std::min(lo,depth);hi=std::max(hi,depth);
            profile.push_back({travel-g.start,depth});
            values.push_back({{"travel_mm",travel},{"depths_mm",samples[i]},
                              {"outermost_mm",depth},{"edge_mm",depth+trace.lift}});
            continue;
        }
        auto [a,b]=std::minmax_element(samples[i].begin(),samples[i].end());
        if(!std::isfinite(*a)||!std::isfinite(*b))
            throw std::invalid_argument("No surface at travel "+std::to_string(g.start+i*step)+" mm. Shorten the gauge or complete the scan");
        if((i&&std::abs(*b-profile.back().y)>step*4)||*b-*a>4*g.thickness)
            throw std::invalid_argument("Abrupt edge or discontinuity. Use a smaller region or a different view");
        lo=std::min(lo,*b);hi=std::max(hi,*b);variation=std::max(variation,*b-*a);
        profile.push_back({i*step,*b});
        values.push_back({{"travel_mm",g.start+i*step},{"depths_mm",samples[i]},{"outermost_mm",*b},{"edge_mm",*b+trace.lift}});
    }
    for(auto& p:profile)p.y-=lo;
    // Leave a 14 mm minimum web behind the profile. The clipped back
    // corner identifies the high travel end after removal from the bed.
    double back=hi-lo+14;
    profile.insert(profile.end(),{{lengthMM,back-5},{lengthMM-5,back},{0,back}});
    auto plate=adaptive?contact::strip(profile,g.thickness):
                        checked(prism(profile,0,g.thickness).WithPrecision(2e-7).RemoveDegenerates(),"Contour gauge");
    if(plate.Genus()!=0||plate.Decompose().size()!=1)throw std::runtime_error("Invalid gauge topology");
    V normal=cross(ax.travel,ax.out);
    V origin=ax.station*g.station+ax.travel*g.start+ax.out*(lo+trace.lift)-normal*(g.thickness/2);
    Json report={{"source",scan.empty()?"Reconstructed base envelope, no trim":"Input registered STL in mm"},
        {"fit_verified",false},{"units","mm"},{"view",g.view},{"station_mm",g.station},
        {"placement",{{"stand_off_mm",g.standOff},{"direction",xyz(ax.out)},
          {"effect","Outward translation in the installed files only. The flat profile is unchanged. No physical clearance inferred."}}},
        {"station_axis",xyz(ax.station)},{"start_mm",g.start},{"end_mm",g.end},{"sample_step_mm",step},
        {"max_variation_across_thickness_mm",variation},{"thickness_mm",g.thickness},
        {"local_to_vehicle",{{"origin_mm",xyz(origin)},{"x",xyz(ax.travel)},{"y",xyz(ax.out)},{"z",xyz(normal)}}},
        {"orientation","Bevel at high travel end. Curved edge faces the car. The straight back points outward."},
        {"construction","Outer ray at station minus half thickness, centre and plus half thickness. Maximum depth at each step with any requested stand-off added to placement."},
        {"limits","Discrete profile only. Unknown on-car errors. Check the printed dimensions separately. No installation or clearance approval."},
        {"mesh",inspectMesh(plate)},{"samples",std::move(values)}};
    if(adaptive){
        report.update(trace.details);
        report["edge"]["verification"]=contact::checkStrip(source,plate,origin,ax,trace);
    }
    fs::create_directories(dir);
    writeDXF(dir/"gauge.dxf",{profile},'z',0,"Local contour gauge");
    write3mf(dir/"gauge.3mf",plate,1,true);
    writeStl(dir/"gauge.stl",plate);
    auto installed=plate.Warp([&](V& p){p=origin+ax.travel*p.x+ax.out*p.y+normal*p.z;});
    writeStl(dir/"gauge-in-place-mm.stl",installed);
#ifdef P2_HAS_STEP
    report["cad"]=writeGaugeCad(dir/"gauge-in-place.step",profile,origin,ax.travel,ax.out,g.thickness);
#endif
    writeJson(dir/"profile.json",report);
    report.erase("samples");
    return report;
}
Json writeGauge(const fs::path& dir,const Gauge& g,const Solid& skin,const fs::path& scan) {
    return gaugeImpl(dir,g,skin,scan,nullptr);
}
Json contact::gauge(const fs::path& dir,const Gauge& g,const Selection& target) {
    return gaugeImpl(dir,g,{}, {},&target);
}
} // namespace p2
