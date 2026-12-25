#include "p2/model.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2 {
namespace {
Json xyz(V p) {return {p.x,p.y,p.z};}
Json boxInfo(V a,V b) {return {{"min_mm",xyz(a)},{"max_mm",xyz(b)},{"spans_mm",xyz(b-a)}};}
// Height at a named shield and minimum clearance over a ramp are distinct
// quantities. Plane margin is affine on each triangle. A vertex therefore
// attains its exact minimum on this mesh, including the tyre footprint.
struct Support {
    V at;
    const Part* part;
};
struct Contact {
    double intercept;
    Support point;
};
Json ramp(const Model& model,bool front){
    using List=std::vector<Support>;
    double x=front?Car::front:Car::rear;
    double hand=front?-1.:1., reference=front?14.7:21.7;
    std::string tyre=front?"Front tyre ":"Rear tyre ";
    List rubber,body;
    double ceiling=std::tan(30.*deg);
    for(const auto& part:model.parts){
        bool wheel=part.group=="Front wheels"||part.group=="Rear wheels";
        if(wheel&&!part.name.starts_with(tyre))continue;
        auto a=low(part.solid),b=high(part.solid);
        if(!wheel&&a.z>ceiling*hand*((front?a.x:b.x)-x)+50.)continue;
        auto mesh=part.solid.GetMeshGL64();
        auto& points=wheel?rubber:body;
        for(size_t i=0;i<mesh.vertProperties.size();i+=mesh.numProp){
            V q(&mesh.vertProperties[i]);
            if(wheel||q.z<=ceiling*hand*(q.x-x)+50.)points.push_back({q,&part});
        }
    }
    auto tangent=[&](const List& points,double angle){
        if(points.empty())throw std::logic_error("Missing ramp surfaces");
        double m=hand*std::tan(angle*deg);
        auto height=[&](const Support& p){return p.at.z-m*(p.at.x-x);};
        Contact best{height(points.front()),points.front()};
        for(const auto& q:points){
            double d=height(q);
            if(d<best.intercept)best={d,q};
        }
        return best;
    };
    auto record=[](const Contact& c){
        return Json{{"part",c.point.part->name},{"position_mm",xyz(c.point.at)},
                    {"intercept_at_axle_mm",c.intercept}};
    };
    double lo=0.,hi=30.;
    auto margin=[&](double theta){
        return tangent(body,theta).intercept-tangent(rubber,theta).intercept;
    };
    bool established=margin(lo)>0.&&margin(hi)<0.;
    if(established)for(int i=0;i<32;++i){
        double theta=.5*(lo+hi);
        if(margin(theta)>0.)lo=theta;
        else hi=theta;
    }
    return {{"drawing_deg",reference},{"vertical_difference_mm",margin(reference)},
        {"body",record(tangent(body,reference))},{"tyre",record(tangent(rubber,reference))},
        {"tangent_contact_deg",established?Json(hi):Json(nullptr)},
        {"contact",established?record(tangent(body,hi)):Json(nullptr)}};
}
Json road(const Model& model,const Setup& setup,double f,double r){
    std::map<std::string,const Part*> lowest;
    auto point=[](const Part& p){return low(p.solid).z;};
    for(const auto& p:model.parts){
        if(p.group=="Front wheels"||p.group=="Rear wheels")continue;
        auto& item=lowest[p.group];
        if(!item||point(p)<point(*item))item=&p;
    }
    Json groups=Json::array();
    for(auto& [name,p]:lowest)groups.push_back({{"class",name},{"lowest_part",p->name},{"z_mm",point(*p)}});
    std::sort(groups.begin(),groups.end(),[](const auto& a,const auto& b){return a.at("z_mm")<b.at("z_mm");});
    return {{"setup",setup.id},{"hub_z_mm_assumed",Car::centerZ},
        {"shield_samples_mm",{{"front",f},{"rear",r}}},{"nonwheel_minima",groups},
        {"front",ramp(model,true)},{"rear",ramp(model,false)},
        {"assumptions","Level ground. One occupant reference. The 146 and 161 mm shield samples use assumed points on the centreline. Flexible aero parts can sit lower. Front and rear planes support the model tyres at fixed ride height."},
        {"basis","MY24 EU fleet guide p. 57, Performance elevation. Angles are comparison data. US applicability, load, pitch, ramp procedure and part positions remain unverified."},
        {"fit_verified",false}};
}
}
Json inspectMesh(const Solid& s) {
    checked(s,"Inspection");
    auto r=boxInfo(low(s),high(s));
    r["triangles"]=s.NumTri();
    r["vertices"]=s.NumVert();
    r["surface_mm2"]=s.SurfaceArea();
    r["volume_mm3"]=s.Volume();
    r["shells"]=s.Decompose().size();
    r["genus"]=s.Genus();
    r["degenerate_triangles"]=s.NumDegenerateTris();
    return r;
}

Json measure(const Skin& skin,const Model& model,const Setup& setup) {
    auto [min,max]=model.bounds();
    Model outside;
    for(auto& part:model.parts) {
        if(part.group!="Mirrors"&&part.op!=Print::Wheel&&part.group!="Brakes")
            outside.parts.push_back(part);
    }
    auto [l,h]=outside.bounds();
    auto solid=[&](const std::string& name)->const Solid&{
        auto it=std::find_if(model.parts.begin(),model.parts.end(),
                             [&](const Part& p){return p.name==name;});
        if(it==model.parts.end())throw std::logic_error("Missing "+name);
        return it->solid;
    };
    auto center=[&](const std::string& name){
        const auto& item=solid(name);
        return (high(item)+low(item))*.5;
    };
    V f=center("Front tyre R"),r=center("Rear tyre R");
    V fl=center("Front tyre L"),rl=center("Rear tyre L");
    double underFront=surfacePoint(solid("Front service shield"),{Car::front,0,-100},{Car::front,0,800}).z;
    double underRear=surfacePoint(solid("Rear axle shield"),{Car::rear,0,-100},{Car::rear,0,800}).z;
    Json audit=Json::array();
    auto check=[&](std::string name,double actual,double target,std::string grade) {
        double error=actual-target;
        if(std::abs(error)>.01) throw std::runtime_error("Geometry constraint failed for "+name+": "+std::to_string(error)+" mm");
        audit.push_back({{"dimension",name},{"target_mm",target},{"result_mm",actual},{"delta_mm",error},{"basis",grade}});
    };
    check("Body length",h.x-l.x,4606,"US manual");
    check("Body width over flares",h.y-l.y,1859,"US manual");
    check("Deployed mirror span",max.y-min.y,1985,"US manual");
    check("Antenna elevation from stock ground",max.z,1473,"US manual, Performance");
    check("Front overhang",f.x-l.x,860,"MY24 drawing");
    check("Wheelbase",r.x-f.x,2735,"US manual and MY24 drawing");
    check("Rear overhang",h.x-r.x,1011,"MY24 drawing");
    check("Front track",f.y-fl.y,setup.isStock()?1602:2*setup.front.center(),setup.isStock()?"US manual":"Fixed inferred hub faces");
    check("Rear track",r.y-rl.y,setup.isStock()?1601:2*setup.rear.center(),setup.isStock()?"US manual":"Fixed inferred hub faces");
    check("Front service shield at axle centre",underFront,146,"Clearance callout at an assumed location on the fitted shield. Lower aero blades excluded");
    check("Rear axle shield at axle centre",underRear,161,"Clearance callout at an assumed location on the fitted shield. Lower aero blades excluded");
    return {{"id","Polestar 2 MY24 LRDM | Pilot Plus Performance | reference"},
            {"units","millimetres"},{"market_assumed","US, LHD"},
            {"axes",{{"x","0 at front, increasing rearwards"},{"y","0 at centre, positive to vehicle right"},
                     {"z","0 stock ground, positive up"}}},
            {"road_reference",road(model,setup,underFront,underRear)},{"geometry_checks",audit},{"exterior_including_wheels",boxInfo(min,max)},
            {"without_mirrors_or_wheels",boxInfo(l,h)},{"wheels",setup.report()},
            {"body_without_trim",inspectMesh(skin.cut)},{"visual_objects",model.parts.size()},
            {"hub_center_z_mm_assumed",Car::centerZ},{"physical_fit_verified",false},
            {"warning","All errors above are model minus numerical constraints. Physical surface and mounting errors remain unknown."}};
}
} // namespace p2
