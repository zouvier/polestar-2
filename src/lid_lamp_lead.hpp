#pragma once
#include "p2/model.hpp"

namespace p2::pod {
// The lamp drawing shows short inward tails at the two upper lights.
// Approximate their backs over the inner taper only. Keep the entire
// estimate under the lens, clear of the uncut liftback sheet.
inline void addLidLeads(Model& m){
    std::vector<std::vector<V>> rings;
    // Keep enough arc samples for separate bands in the simplified view.
    auto station=[&](double y,double depth,double width,double corner,double setback){
        double t=y-418.;
        double x=4496.34-.115*t-.00049*t*t-setback;
        double z=985.+9.*ease((408.-y)/28.);
        auto& ring=rings.emplace_back();
        for(auto p:rect(-depth,-width,depth,width,corner,13))
            ring.push_back({x+p.x,y,z+p.y});
    };
    // Broad flat collar faces the rear wall of the upper light.
    station(424.,.82,4.4,.55,1.55);
    station(423.4,1.26,5.1,.75,1.55);
    station(419.,1.26,5.1,.75,1.55);
    station(414.,1.26,5.1,.75,1.55);
    station(413.,1.2,4.7,.78,1.56);
    station(410.,1.,2.65,.85,1.6);
    for(int y=408;y>=382;y-=2)station(y,.95,2.,.87,1.64);
    // Twin bands mark the free cut before the inboard edge.
    for(double y:{381.,378.}){
        station(y,.95,2.,.87,1.64);
        station(y-.4,1.16,2.32,.95,1.64);
        station(y-1.2,1.16,2.32,.95,1.64);
        station(y-1.6,.95,2.,.87,1.64);
    }
    station(374.3,.95,2.,.87,1.64);
    station(374.,.8,1.85,.74,1.64);
    m.both("Tail lamps","Liftback upper lamp lead",Seal,loftRings(rings),Print::Skip,
           "Estimated upper liftback lamp lead and collar. Both ends unassigned. Twin bands mark the inboard stub.");
}
} // namespace p2::pod
