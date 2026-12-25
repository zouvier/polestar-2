#pragma once
#include "p2/model.hpp"

namespace p2::contact {
// Selected exchange solids remain separate. IDs always come from the complete
// installed catalogue, including any disambiguating numerical suffixes.
struct Member {
    mutable Solid mesh;
    V low,high;
    Json identity;
    // Bundle members have checked bounds before pruning. Re-read and
    // verify their STL only when a ray or cutting plane needs the mesh.
    mutable std::function<Solid()> reader{};
    const Solid& solid()const{
        if(reader){mesh=reader();reader={};}
        return mesh;
    }
};
struct Selection {
    std::map<std::string,Member> members;
    Json description;
};
Selection select(const Model&,const Setup&,const std::string& id,bool assembly);

void section(const fs::path&,const Selection&,char axis,double station);

// Vertical section through both of the supplied 3D surface points. A
// tangency that cannot produce two closed loops returns null.
Json pairSection(const fs::path&,const std::string& componentId,const Solid& block,
                 const Solid& host,V onBlock,V onHost,std::size_t maxPoints=0);
struct Axes { V station,travel,out; };
Axes axes(const std::string& view);
Json probe(const Selection&,V observed,V outward,const std::string& componentId);
Json compare(const fs::path& points,const fs::path& report,const Selection&,const fs::path& frame={});
Json gauge(const fs::path& folder,const Gauge&,const Selection&);
// Opposed flat-backed test pieces from a single outward sheet. Use
// exactly one selected part or a registered binary STL in vehicle mm.
Json coupons(const fs::path& dir,const Selection&,const fs::path& scan,const std::string& view,
             const Json& spec,double base);
// Reconstruct one outward-facing surface of a closed, oriented installed
// part. Raw scans keep their separate, orientation-independent checks.
Json panelPatch(const Selection&,const std::string& view,const Json& region,const fs::path& dir);

// Absolute travel/depth in model mm. Three plane depths are diagnostic only.
struct Trace {
    Poly edge,outer,inner;
    std::vector<std::array<double,3>> planes;
    double lift=0,variation=0,standOff=0;
    Json details;
};
// A registered scan can be an open triangle sheet. Ignore its winding,
// require a single covering surface, and never construct a fictitious solid.
Trace trace(const Selection&,const Gauge&,int intervals,const fs::path& scan={});
Solid strip(const Poly& localProfile,double thickness);
Json checkStrip(const Selection&,const Solid& flat,V origin,Axes,const Trace&);
} // namespace p2::contact
