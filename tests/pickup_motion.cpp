// Standalone regression against a generated GLB containing the four speed
// sensors, screws and local plug sections. Inspect the exported paths.
#include "pickup_glb.hpp"
#include "p2/rolling.hpp"
#include "p2/clearance.hpp"
#include <cmath>
#include <iostream>

namespace {
using namespace wheelSpeedTest;
using std::string;
V vector(const Json& v){
    require(v.size()==3,"Expected vehicle xyz");
    return {v.at(0),v.at(1),v.at(2)};
}
void corner(Glb& glb,bool front,bool left){
    const string prefix=front?"suspension-front-wheel-speed-":"suspension-rear-wheel-speed-";
    const string side=left?"-l":"-r";
    const double hand=left?-1.:1.;
    const string key=prefix+"sensor"+side,screw=prefix+"sensor-screw"+side;
    auto& sensor=glb.info(key);
    auto& fastener=glb.info(screw);
    auto mate=prefix+"plug-and-lead-section"+side;
    auto& plug=glb.info(mate);
    for(auto k:{"assembly_id","explode_mm","stack_mm","motion_track","spread_path_mm"})
        require(sensor.at(k)==fastener.at(k)&&sensor.at(k)==plug.at(k),"Unlocked pickup "+key);
    for(auto* row:{&sensor,&fastener,&plug}){
        require(row->at("motion_track")==""&&row->at("fit_verified")==false&&
                length(vector(row->at("explode_mm"))-V{0.,287.*hand,-29.})==0.&&
                length(vector(row->at("stack_mm")))==0.,"Changed carrier "+key);
    }
    auto& path=sensor.at("spread_path_mm");
    auto& stops=path.at("knots");
    require(path.at("rate")==Json{137.,275.}&&stops.size()==7&&stops.front()==Json{0.,0.,0.,0.}&&
            stops.back().at(0)==412.,"Incomplete spread "+key);
    auto bisector=normalize(rolling::registerPoint(0))+normalize(rolling::registerPoint(1));
    auto u=front?normalize(bisector):P{std::sin(-78.*deg),std::cos(-78.*deg)};
    const V guide{u.x,0.,u.y},tangent{u.y,0.,-u.x};
    const double pull=front?43.:46.,bend=front?65.:36.;
    auto knot=[&](size_t j){
        auto& k=stops.at(j);
        require(k.size()==4&&k[0].get<double>()>stops.at(j-1)[0].get<double>(),"Knot order");
        V offset{k[1],k[2],k[3]};
        require(std::isfinite(length(offset)),"Non-finite travel");
        return V{dot(offset,tangent),hand*offset.y,dot(offset,guide)};
    };
    require(stops[1][0]==2.75&&length(knot(1)-V{0.,0.,pull})<1.e-9,"Early turn "+key);
    for(size_t j=2;j<stops.size();++j){
        auto local=knot(j);
        require(std::abs(local.x-bend)<1.e-9&&local.y<=0.&&local.z>=pull-1.e-9,"Wrong side of shield");
    }
    require(length(knot(6)-V{bend,0.,front?185.:157.})<1.e-9,"Terminal position "+key);
    // The recessed entries pass the short independent fixture. The keeper
    // bridge still stops a long stroke. Leaving the screw behind on the
    // first leg must fail, even at 0.03 percent Within assemblies.
    auto a=glb.solid(key,true),b=glb.solid(screw,true);
    auto local=glb.solid(mate,true);
    auto seat=a^local,lost=a^local.Translate(-.03*pull*guide);
    require(seat.Status()==Solid::Error::NoError&&seat.IsEmpty()&&
            lost.Status()==Solid::Error::NoError&&lost.Volume()>1.,"Lost plug control "+mate);
    // The previous axial rear boot crossed the rim at 10% Within.
    // At this setting the carrier travels 27.5 mm along the path rate.
    if(!front){
        const auto& p=stops.at(2);
        const auto& q=stops.at(3);
        double f=(27.5-p[0].get<double>())/(q[0].get<double>()-p[0].get<double>());
        require(f>0.&&f<1.,"Missing rim witness");
        auto shift=[&](int j){return mix(p[j],q[j],f);};
        V move{shift(1),shift(2),shift(3)};
        auto rim="rear-wheels-rear-performance-rim"+side;
        if(!glb.rows.contains(rim))rim="rear-wheels-rear-study-rim"+side;
        auto relative=move-.1*vector(glb.info(rim).at("stack_mm"));
        auto wheel=glb.solid(rim),moved=local.Translate(relative);
        auto crossing=moved^wheel;
        require(crossing.Status()==Solid::Error::NoError&&crossing.IsEmpty()&&
                clearance::surfaceSeparation(moved,wheel)>1.,"Rear rim overlap "+mate);
    }
    auto installed=a^b,shortLift=a^b.Translate(7.*guide);
    require(installed.Status()==Solid::Error::NoError&&installed.IsEmpty()&&
            shortLift.Status()==Solid::Error::NoError&&shortLift.IsEmpty(),"Rail obstruction "+key);
    auto stop=clearance::linearContact(b,a,40.*guide);
    require(stop.found&&40.*stop.fraction>12.65&&40.*stop.fraction<13.15,"Guide stop "+key);
    auto bridge=a^b.Translate(16.*guide),lag=a^b.Translate(-.03*pull*guide);
    require(bridge.Status()==Solid::Error::NoError&&bridge.Volume()>19.&&
            lag.Status()==Solid::Error::NoError&&lag.Volume()>50.,"Screw control "+key);
}
// The stock GLB has 27 staged records. Check the nine drive pump paths
// separately from the other 18. They share the charge
// slider rate but have their own offsets, knots and membership.
size_t checkStaged(Glb& glb){
    const string prefix="drivetrain-front-drive-coolant-pump-";
    const std::map<string,V> expected{
        {"50-w-l",{0.,-4.,0.}},{"50-w-brace-l",{0.,-18.,0.}},
        {"50-w-closure-screw-l",{0.,-45.,0.}},{"bracket-l",{0.,0.,0.}},
        {"mount-screw-1-l",{0.,-6.,0.}},{"mount-screw-2-l",{0.,-6.,0.}},
        {"cover-screw-1-l",{-16.,-4.,0.}},{"cover-screw-2-l",{-16.,-4.,0.}},
        {"cover-screw-3-l",{-16.,-4.,0.}}};
    const Json path={{"rate",{0.,100.}},{"knots",Json::array({
        {0.,0.,0.,0.},{10.,0.,-25.,0.},{100.,-7.,-99.,-49.}})}};
    size_t count=0,pumps=0;
    for(auto& [id,_]:glb.rows){
        auto& row=glb.info(id);
        if(!id.starts_with(prefix)){
            count+=row.contains("spread_path_mm");
            continue;
        }
        auto key=id.substr(prefix.size());
        require(expected.contains(key)&&row.at("assembly_id")=="front-drive"&&
                row.at("motion_track")==""&&row.at("fit_verified")==false&&
                row.at("explode_mm")==Json{-148.,0.,-293.}&&
                length(vector(row.at("stack_mm"))-expected.at(key))==0.&&
                row.at("spread_path_mm")==path,"Drive pump display "+id);
        ++pumps;
    }
    require(pumps==expected.size(),"Incomplete drive pump set");
    require(count==18,"Expected four pickup sets, four fan screws and two charge port parts");
    for(auto id:{"charging-flap-catch-socket","charging-flap-latch-plunger"})
        require(glb.info(id).at("spread_path_mm").at("rate")==Json{0.,100.},"Missing charge port path");
    for(auto end:{"lower-l","lower-r","upper-l","upper-r"}){
        auto& row=glb.info(string("cooling-fan-tab-screw-")+end);
        require(row.at("spread_path_mm").at("rate")==Json{100.,0.},"Missing fan path");
    }
    for(bool front:{true,false})for(bool left:{true,false})corner(glb,front,left);
    return pumps;
}
}
int main(int argc,char** argv)try{
    require(argc==2,"pickup_motion vehicle.glb");
    Glb glb(argv[1]);
    auto pumps=checkStaged(glb);
    std::cout<<"PASS "<<18+pumps<<" staged records (4 three-part pickup sets, 4 fan screws, "
             <<"2 charge port parts and "<<pumps<<" drive pump parts)\n";
    return 0;
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
