#include "rear_valance.hpp"
#include "footwell.hpp"
#include "gate_hardware.hpp"
#include "hood_hardware.hpp"
#include "shield_fittings.hpp"
#include "parking.hpp"
#include "liner_clips.hpp"
#include "chin.hpp"
#include "fascia_retention.hpp"
#include "roof_return.hpp"
#include "door_latch.hpp"
#include "sash_hardware.hpp"
#include "steering_column.hpp"
#include "rear_retention.hpp"
#include "lamp_retention.hpp"
#include "window_lift.hpp"
#include "p2/door_check.hpp"
#include "p2/uprights.hpp"
#include "p2/sills.hpp"
#include "front_axle.hpp"
#include "rear_axle.hpp"
#include "p2/scuttle.hpp"
#include "p2/smartzone.hpp"
#include "p2/floor.hpp"
#include "p2/seat_tracks.hpp"
#include "p2/rear_wall.hpp"
#include "p2/wheelhouses.hpp"
#include "p2/entry.hpp"
#include "p2/arch_trim.hpp"
#include "p2/rockers.hpp"
#include "p2/door_blades.hpp"
#include "p2/headlining.hpp"
#include "p2/mirrors.hpp"
#include "p2/pulls.hpp"
#include "p2/openings.hpp"
#include "p2/restraints.hpp"
#include "p2/impact.hpp"
#include "p2/carrier.hpp"
#include "p2/front_floor.hpp"
#include "p2/surface.hpp"
#include <cmath>
#include <stdexcept>

namespace p2::openings {
Plane::Plane(V center,V direction):origin(center),normal(normalize(direction)){
    u=std::abs(normal.z)>.9999?V{1.,0.,0.}:normalize(cross(V{0,0,1},normal));
    v=normalize(cross(normal,u));
    // Keep increasing U in the vehicle-right direction on both ends.
    if(normal.x<0.)u=-u;
}
std::vector<Access> lids(const std::string& part){
    if(part=="Front bumper cover"){
        // Two loose examples of 39795011 on a perspective grid suggest a
        // face near 67 by 50. Ear and fin spacing is approximate. No claim
        // for engagement, wall, clearance or installed X/Y/Z location.
        Access lid{"Front tow eye cap R",{{53.,494.,534.},{-.927,.32,.166}},
            rect(-33.5,-25.,33.5,25.,6.,8),rect(-34.8,-26.3,34.8,26.3,7.3,8),{}};
        auto feature=[&](Poly q,double a,double b){lid.returns.push_back({std::move(q),a,b});};
        for(double side:{-1.,1.}){
            double z=22.1*side;
            feature(rect(-7.,z-.96,7.,z+.96),-10.7,-2.42);
            feature(rect(-5.6,z-1.87,3.3,z+1.87),-11.5,-9.5);
            z=16.5*side;
            feature(rect(9.1,z-1.18,11.35,z+1.18),-11.3,-1.65);
            z=9.*side;
            feature(rect(26.3,z-4.1,28.5,z+4.1),-12.2,-2.1);
            feature(rect(27.,z-3.1,30.2,z+3.1),-12.9,-10.3);
        }
        feature(rect(-31.8,-4.7,-29.6,4.7),-10.8,-2.15);
        feature(rect(-41.,-4.3,-30.3,4.3),-11.4,-9.4);
        return {std::move(lid)};
    }
    if(part=="Lower rear valance"){
        // The matched lower cover has a centred lower pry relief.
        // No rear-clip positions or receiver threads have been inferred.
        auto outline=rect(-31.5,-29.,31.5,29.,6.75,8);
        outline.insert(outline.begin()+27,{{-9.2,-29.},{-7.6,-26.2},{7.6,-26.2},{9.2,-29.}});
        return {{"Rear tow eye cap R",{{4560.,479.,441.},{.952,.303,.05}},
            std::move(outline),rect(-32.85,-30.35,32.85,30.35,8.1,8),{}}};
    }
    return {};
}
std::vector<Sensor> locations(const std::string& part){
    std::vector<Sensor> result;
    auto pair=[&](std::string name,V centre,V direction){
        result.push_back({name+" R",{centre,direction}});
        result.push_back({name+" L",{mirrorY(centre),mirrorY(direction)}});
    };
    // Positions from the cover photographs and approximate relative spans.
    // Local front registration from independent L/R image projections.
    // Aim along the reconstructed skin normal at the annular seat.
    if(part=="Front bumper cover")pair("Front flank",{421.,889.,510.},{-.167,1.,-.086});
    if(part=="Rear bumper cover")pair("Rear flank",{4084.,849.,488.+valance::cornerRise},{.366,.927,-.07});
    if(part=="Lower rear valance"){
        pair("Rear inboard",{4571.,312.,330.+valance::beltRise},V{.998,.072,-.02});
        pair("Rear outboard",{4536.,573.,326.+valance::beltRise},V{.903,.43,-.05});
    }
    return result;
}
namespace {
Solid extrude(const Plane& plane,const Poly& loop,double a=-25.,double b=25.){
    return prism(loop,a,b-a).Transform(plane.matrix());
}
} // namespace
std::vector<Hole> holes(const std::string& part){
    std::vector<Hole> all;
    if(part=="Front bulkhead")all.push_back(column::passage());
    if(part=="Carpet")for(double s:{-1.,1.})for(double y:mats::centres)
        all.push_back({{mats::x,s*y,mats::height-3.},{0.,0.,1.},4.86,9.,64});
    lift::apertures(part,all);
    restraints::holes(part,all);
    foreAxle::holes(part,all);
    aft::holes(part,all);
    foredeck::addHoles(part,all);
    rear::drill(part,all);
    aftTrim::holes(part,all);
    impact::drill(part,all);
    housing::apertures(part,all);
    pulls::holes(part,all);
    mirrors::holes(part,all);
    rockers::holes(part,all);
    sills::drain(part,all);
    posts::holes(part,all);
    latch::piercings(part,all);
    stays::holes(part,all);
    gate::holes(part,all);
    bonnet::holes(part,all);
    archTrim::holes(part,all);
    linerTrim::cut(part,all);
    fascia::holes(part,all);
    roofside::holes(part,all);
    if(part.starts_with("Rear deflector shelf "))
        all.push_back({{3204.,part.ends_with(" R")?729.:-729.,204.},{1,0,0},4.14});
    if(part.starts_with("Rear air deflector ")||part.starts_with("Rear liner ")){
        double hand=part.ends_with(" R")?1.:-1.;
        all.push_back({{3206.,hand*729.,204.},{1,0,0},4.05});
        all.push_back({{3203.,hand*822.,225.},{1,0,0},4.05});
    }
    if(part.starts_with("Front air deflector ")||part.starts_with("Front liner ")){
        double hand=part.ends_with(" R")?1.:-1.;
        all.push_back({{471.,hand*665.,208.},{1,0,0},3.75});
        all.push_back({{465.,hand*800.,215.},{1,0,0},3.75});
    }
    // Paired mounts seen on the rear cover and 31694426. The central
    // opening in each group is wider and is left unoccupied. Y spacings
    // are approximate from the donor grid, X and Z are local design choices.
    if(part=="Lower rear valance"||part=="Rear aerodynamic shield"){
        for(double hand:{-1.,1.})for(double d:{-27.,0.,27.})
            all.push_back({{4342.,hand*(270.+d),295.},{0,0,1},d==0.?9.4:4.1});
    }
    if(part=="Lower rear valance"){
        for(double side:{-1.,1.}){
            all.push_back({{4070.,side*694.,245.+valance::tip},{0,0,1},5.});
            all.push_back({plate().at({88.9*side,0},0.),plate().normal,4.8});
        }
    }
    if(part=="Rear guard support"){
        for(double y:{-274.,-92.,92.,274.})
            all.push_back({{4067.,y,247.},{0,0,1},4.55});
        for(double y:{-473.,473.})all.push_back({{4105.,y,286.},{0,0,1},8.75});
    }
    if(part=="Rear axle shield"){
        for(double y:{-431.,-211.,0.,211.,431.})
            all.push_back({{3214.,y,169.},{0,0,1},4.25});
        for(double y:{-492.,492.})all.push_back({{3307.,y,169.},{0,0,1},5.65});
        for(double y:{-187.,187.})all.push_back({{3583.,y,174.},{0,0,1},4.85});
    }
    if(part.starts_with("Rear service panel"))
        all.push_back({{3583.,part.ends_with(" R")?187.:-187.,169.},{0,0,1},4.85});
    if(part=="Rear aerodynamic shield"){
        for(double y:{-274.,-92.,92.,274.})
            all.push_back({{4067.,y,244.},{0,0,1},5.25});
        for(double side:{-1.,1.}){
            all.push_back({{4066.,side*667.,215.+valance::tip},{0,0,1},4.15});
            all.push_back({{4070.,side*694.,237.+valance::tip},{0,0,1},4.55});
        }
        all.push_back({{4092.,-132.,246.},{0,0,1},4.4});
        all.push_back({{4092.,153.,246.},{0,0,1},4.4});
    }
    return all;
}
std::vector<Slot> slots(const std::string& part){
    std::vector<Slot> list;
    bonnet::slots(part,list);
    sash::slots(part,list);
    aft::slots(part,list);
    foreAxle::slots(part,list);
    posts::slots(part,list);
    latch::window(part,list);
    stays::slots(part,list);
    foredeck::addSlots(part,list);
    cabin::floorPorts(part,list);
    tracks::slots(part,list);
    rear::piercings(part,list);
    aftTrim::slots(part,list);
    pod::slots(part,list);
    impact::windows(part,list);
    carrier::slots(part,list);
    fascia::slots(part,list);
    scuttle::ports(part,list);
    housing::ports(part,list);
    housing::apronPorts(part,list);
    pulls::slots(part,list);
    mirrors::slots(part,list);
    overhead::slots(part,list);
    blades::slots(part,list);
    if(part.starts_with("Lower sill ")){
        // Two open cutbacks on the underside of 31672591. The installed
        // profile and all stations are estimates. No lift datum implied.
        double s=part.ends_with(" R")?1.:-1.;
        // Clear the returning lower hem at the last ten degrees of
        // the front door's travel. Retain one full land on each side.
        list.push_back({{{0.,s*815.,0.},{0.,-1.,0.}},
            {{1330.2,291.},{1330.2,285.},{1333.5,280.},{1352.9,280.},
             {1355.4,284.5},{1355.4,291.}},-5.,5.});
        for(double x:{1462.,3004.}){
            Poly outline{{x-92.,785.},{x+95.,785.},{x+79.,852.},{x+68.,864.},
                         {x-75.,864.},{x-81.,859.},{x-92.,825.}};
            for(auto& v:outline)v.y*=s;
            list.push_back({{{0,0,0},{0,0,1}},outline,176.,214.});
        }
    }
    archTrim::slots(part,list);
    entry::slots(part,list);
    smart::slots(part,list);
    restraints::slots(part,list);
    if(part=="Lower rear valance"){
        list.push_back({reversing(),rect(-106.,-12.,170.,12.,4.)});
        // Elongated retainer windows in the thin land behind the
        // reflectors. Position each in a local projection of the curved wing.
        for(double hand:{-1.,1.})for(auto q:Loop{{4519,532,437},{4514,532,475},
                  {4483,611,468},{4449,663,441},{4392,719,470},{4318,763,439}}){
            q.y*=hand;
            q.z+=valance::cornerRise;
            q.x+=valance::draw(q.y);
            list.push_back({{q,{.70,.715*hand,0.}},rect(-18.,-3.7,18.,3.7,1.55,3),-29.,29.});
        }
        for(P xy:valance::clips){
            Plane seat(valance::locate(xy),valance::up());
            seat.u=valance::along();
            seat.v={0.,1.,0.};
            list.push_back({seat,rect(-8.,-16.,8.,16.,2.1,4)});
        }
    }
    nose::chinProfile(part,list,true);
    if(part=="Lower front lip"){
        // Open at the crown, with a short rolled shoulder on either end.
        // The frame axes are Y and Z. The insert carries the centre vanes.
        Poly q{{-594.,319.},{-541.,272.},{-529.,262.},{-519.,256.},
               {-508.,252.},{-496.,250.},{-480.,249.4}};
        for(int i=int(q.size())-1;i>=0;--i)q.push_back({-q[i].x,q[i].y});
        list.push_back({{{0,0,0},{1,0,0}},q,-4.,159.});
    }
    if(part=="Chin inset")
        list.push_back({{{0,0,0},{1,0,0}},rect(-338.,258.,338.,296.,3.7,4),-5.,140.});
    if(part=="Chin inlet"){
        for(int i=-2;i<=2;i++){
            double y=132.6*i;
            list.push_back({{{0,0,0},{1,0,0}},rect(y-64.7,262.,y+64.7,292.2,2.2,3),-6.,137.});
        }
    }
    if(part=="Rear aerodynamic shield"){
        for(int i=-2;i<=2;i++){
            double half=29.-std::abs(i)*4.;
            list.push_back({{{4127.+i*11.,-202.,249.+i*2.4},{0,0,1}},
                    rect(-3.2,-half,3.2,half,1.9,3),-15.,15.});
        }
    }
    return list;
}
Solid pierce(const Solid& host,const std::string& part){
    std::vector<Solid> bits;
    for(auto& h:holes(part)){
        Plane f(h.origin,h.axis);
        bits.push_back(Solid::Cylinder(2.*h.halfLength,h.radius,h.radius,{h.segments})
                            .Translate({0,0,-h.halfLength}).Transform(f.matrix()));
    }
    for(auto& s:slots(part))bits.push_back(extrude(s.frame,s.loop,s.start,s.end));
    if(bits.empty())return host;
    std::vector<Slot> hooks;
    aftTrim::returns(part,hooks);
    pod::returns(part,hooks);
    nose::chinProfile(part,hooks,false);
    fascia::returns(part,hooks);
    foredeck::bosses(part,hooks);
    posts::strikerReturn(part,hooks);
    gate::returns(part,hooks);
    Solid blank=host;
    if(!hooks.empty()){
        std::vector<Solid> pieces{host};
        for(auto& h:hooks)pieces.push_back(extrude(h.frame,h.loop,h.start,h.end));
        blank=unite(pieces);
    }
    auto opened=blank-unite(bits);
    if(!hooks.empty()&&opened.Decompose().size()!=1)
        throw std::logic_error("Disconnected edge retainers on "+part);
    // Limit slivers where radial holes trim a curved liner, and around
    // the moulded lips. Keep access covers on their original path.
    if(part=="Front liner R"||part=="Front liner L"||part=="Rear liner R"||part=="Rear liner L"||
       part.starts_with("Front air deflector ")||part.starts_with("Rear air deflector ")||
       part.starts_with("Rear deflector shelf "))
        return opened.WithPrecision(part.starts_with("Front")?2.85e-6:8.e-7)
                     .RemoveDegenerates().WithPrecision(opened.GetPrecision());
    // Keep the drawn slot and tilted bolt trims resolvable in both the
    // float metre and float millimetre meshes at the ends of the pressing.
    if(part=="Hood inner pressing")
        return opened.Simplify(.006).WithPrecision(4.2e-6).RemoveDegenerates().WithPrecision(opened.GetPrecision());
    // A drive bore intersects a web subdivision almost at a corner.
    // Collapse the edge sliver before quantising to STL millimetres.
    if(part=="Liftback inner pressing")
        return opened.WithPrecision(1.75e-6).RemoveDegenerates().WithPrecision(opened.GetPrecision());
    // Keep the tilted pin bores clean at the returned edge of the header.
    if(part=="Nose header")
        return opened.WithPrecision(1.2e-6).RemoveDegenerates().WithPrecision(opened.GetPrecision());
    // Resolve the fine slivers where the steering port trims the curved panel.
    if(part=="Front bulkhead")
        return opened.WithPrecision(1.13e-6).RemoveDegenerates().WithPrecision(opened.GetPrecision());
    return opened;
}
Solid finish(Model& m,const std::string& part,const Solid& sheet){
    Solid result=smart::mould(part,sheet);
    for(auto& c:lids(part)){
        bool front=c.title.starts_with("Front");
        result=result-extrude(c.frame,c.aperture);
        Solid panel=sheet^extrude(c.frame,c.outline);
        for(const auto& rib:c.returns)panel=panel+extrude(c.frame,rib.loop,rib.lo,rib.hi);
        if(panel.Decompose().size()!=1)throw std::logic_error("Disconnected return on "+c.title);
        m.add(front?"Front bumper":"Rear bumper",c.title,front?Paint:Sill,panel,Print::Skip,
              "Separate moulded cap cut from reconstructed skin. No receiver, snap fit or hole dimensions verified");
    }
    for(const auto& sensor:locations(part)){
        assist::parking(m,sensor,sheet);
        auto bore=Solid::Cylinder(64.,sensorRadius,sensorRadius,{64})
                   .Translate({0,0,-32.}).Transform(sensor.frame.matrix());
        result=result-bore;
    }
    return pierce(result,part);
}
} // namespace p2::openings
