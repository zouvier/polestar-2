// Standalone regression against a generated GLB containing the four speed
// sensors, screws and local plug sections. Inspect the exported paths.
#include "pickup_glb.hpp"
#include "p2/rolling.hpp"
#include "p2/clearance.hpp"
#include <cmath>
#include <iostream>
#include <set>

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
    require(sensor.at("assembly_id")==string(front?"front":"rear")+"-suspension"+side,
            "Wrong pickup assembly "+key);
    auto check=[&](size_t j,double progress,double inboard,double travel){
        require(stops[j][0]==progress&&length(knot(j)-V{bend,-inboard,travel})<1.e-9,
                "Changed pickup stage "+key);
    };
    if(front){
        check(2,25.,24.,43.);check(3,44.,44.,55.);check(4,70.,70.,162.);check(5,137.,0.,183.);
    }else{
        check(2,15.,15.,46.);check(3,35.,35.,135.);check(4,75.,75.,157.);check(5,160.,0.,157.);
    }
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
// Check both display sliders on the mated front connector. Its local
// hooks withdraw through two existing holes on the extension underside.
size_t checkFrontParking(Glb& glb){
    const string bumper="front-bumper-parking-transfer-";
    const string body="end-supports-front-extension-parking-";
    const std::vector<string> ids={bumper+"takeoff",bumper+"lead",bumper+"shell",
        body+"socket-l",body+"holder-l",body+"guide-l",body+"lead-l"};
    const Json expected={{"rate",{100.,100.}},{"knots",Json::array({
        {0.,0.,0.,0.},{.35,2.9,-1.3,0.},{.95,3.25,-1.4,-9.},
        {4.5,12.,2.,-37.},{14.,29.,4.,-60.},{30.,38.,0.,-64.},{200.,38.,0.,-64.}
    })}};
    for(const auto& id:ids){
        auto& row=glb.info(id);
        require(row.at("assembly_id")== (id.starts_with(bumper)?"front-bumper":"front-crash-box-l")&&
                row.at("motion_track")==""&&row.at("fit_verified")==false&&
                row.at("explode_mm")==Json{-570.,0.,-83.}&&row.at("stack_mm")==Json{-15.,0.,0.}&&
                row.at("spread_path_mm")==expected,"Front joint placement "+id);
    }
    auto rail=glb.solid("end-supports-front-extension-box-l");
    auto loom=glb.solid("front-bumper-parking-loom-crossover");
    auto tap=glb.solid(ids[0],true),plug=glb.solid(ids[2],true),socket=glb.solid(ids[3],true);
    auto volume=[](const Solid& a,const Solid& b){
        auto q=a^b;
        require(q.Status()==Solid::Error::NoError,"Front joint Boolean");
        return q.IsEmpty()?0.:q.Volume();
    };
    require(volume(plug,socket)==0.&&std::abs(plug.MinGap(socket,1.)-.46)<.001&&
            volume(plug.Translate({-2.07,3.1,-1.19}),socket)>500.&&
            volume(plug.Translate({1.72,0.,0.}),socket)>500.,"Front joint controls");
    require(volume(tap,loom)==0.&&tap.MinGap(loom,1.)>.5&&
            volume(tap.Translate({0.,0.,2.}),loom)>1.,"Front takeoff control");
    for(int index:{4,5}){
        auto hook=glb.solid(ids[index],true);
        require(volume(hook,rail)==0.&&std::abs(hook.MinGap(rail,1.)-.5)<.001&&
                volume(hook.Translate({0.,0.,-2.}),rail)>1.,"Retaining hook "+ids[index]);
        for(auto relative:{V{-92.,310.,-119.},V{-15.,0.,0.}}){
            V at{0.};
            for(size_t j=1;j<=2;++j){
                auto& k=expected.at("knots").at(j);
                V next=V{k[1],k[2],k[3]}+(k[0].get<double>()/100.)*relative;
                require(!clearance::linearContact(hook.Translate(at),rail,next-at).found,
                        "Blocked hook release "+ids[index]);
                at=next;
            }
        }
    }
    return ids.size();
}

void rearJunction(Glb& glb){
    const string base="rear-bumper-rear-parking-harness-";
    auto& panel=glb.info("aperture-supports-cargo-back-tie-panel");
    require(panel.at("stack_mm")==Json{0.,0.,82.}&&panel.at("explode_mm")==Json{0.,0.,0.}&&
            !panel.contains("spread_path_mm")&&panel.at("motion_track")=="","Changed tie panel");
    for(auto name:{"socket","branch","grommet","edge-clip"}){
        auto& r=glb.info(string("cargo-rear-floor-loom-")+name);
        require(r.at("stack_mm")==panel.at("stack_mm")&&r.at("explode_mm")==panel.at("explode_mm")&&
                r.at("assembly_id")=="cargo"&&r.at("motion_track")==""&&
                !r.contains("spread_path_mm")&&!r.at("fit_verified").get<bool>(),"Rear floor carrier");
    }
    auto& tap=glb.info(base+"takeoff");
    const V stack{-173.,0.,-31.},apart{693.,0.,-82.},axis=normalize(apart);
    require(tap.at("assembly_id")=="rear-bumper"&&tap.at("motion_track")==""&&tap.at("fit_verified")==false&&
            !tap.contains("spread_path_mm")&&length(vector(tap.at("stack_mm"))-stack)==0.&&
            length(vector(tap.at("explode_mm"))-apart)==0.,"Changed takeoff carrier");
    auto& tail=glb.info(base+"tail");
    auto& cap=glb.info(base+"tail-cap");
    require(tail.at("spread_path_mm")==cap.at("spread_path_mm"),"Separated rear jacket");
    for(auto* row:{&tail,&cap})
        require(row->at("assembly_id")=="rear-bumper"&&row->at("motion_track")==""&&
                row->at("fit_verified")==false&&row->at("stack_mm")==tap.at("stack_mm")&&
                row->at("explode_mm")==tap.at("explode_mm"),"Rear loom carrier");
    auto& path=tail.at("spread_path_mm");
    auto& keys=path.at("knots");
    require(path.at("rate")==Json{0.,100.}&&keys.size()==4,"Rear release path");
    auto at=[&](size_t i,double w,V expected){
        auto& k=keys.at(i);
        V d{k.at(1),k.at(2),k.at(3)};
        require(k.size()==4&&k[0]==w&&length(stack*(w/100.)+d-expected)<1.e-8,"Rear release knot");
    };
    at(0,0.,V(0.));
    at(1,7.,V{0.,0.,5.74}+3.22*axis);
    at(2,10.,V{0.,0.,8.2}+12.*axis);
    at(3,100.,{30.,0.,-18.});
}

// Account for the four new fork paths independently. No staged
// corrections on the pins, the box, or either extension side tab.
std::set<string> extensionPaths(Glb& glb){
    std::set<string> ids;
    for(string side:{"l","r"})for(string pos:{"forward","aft"}){
        auto key="end-supports-front-extension-"+pos;
        double s=side=="l"?-1.:1.;
        bool first=pos=="forward";
        double x=first?14.:-38.,y=s*(first?-116.:-105.);
        auto id=key+"-keeper-"+side;
        auto& row=glb.info(id);
        auto& pin=glb.info(key+"-pin-"+side);
        const Json path={{"rate",{0.,100.}},{"knots",Json::array({
            {0.,0.,0.,0.},{.25,0.,0.,10.25},{first?2.:5.,0.,0.,20.4},
            {first?4.:8.,x,0.,20.4},{first?14.:18.,x,y,20.4},
            {24.,0.,y,20.4},{100.,0.,y,20.4}
        })}};
        require(row.at("assembly_id")=="front-crash-box-"+side&&row.at("motion_track")==""&&
                row.at("fit_verified")==false&&row.at("explode_mm")==Json{-478.,310.*s,36.}&&
                row.at("stack_mm")==Json{0.,0.,0.}&&row.at("spread_path_mm")==path&&
                pin.at("stack_mm")==Json{0.,277.*s,0.}&&pin.at("explode_mm")==row.at("explode_mm")&&
                !pin.contains("spread_path_mm"),"Front extension path "+id);
        ids.insert(id);
    }
    return ids;
}

// Validate the exported records independently of the generator. Check
// the actual offset of every knot after adding its linear motion at both
// ends of each constant-advance line in the slider square.
void checkShelfMotion(const string& id,const Json& row){
    bool right=id.ends_with("-r"),post=id.find("-centre-post-")!=string::npos;
    bool tank=id.starts_with("cooling-");
    double s=right?1.:-1.,y=right?232.:216.;
    auto& path=row.at("spread_path_mm");
    auto& knots=path.at("knots");
    require(row.at("motion_track")==""&&row.at("fit_verified")==false&&
            row.at("assembly_id")==(tank?"coolant-reservoir-r":"front-subframe")&&
            path.at("rate")==Json{30.,100.},"Shelf metadata "+id);
    V apart=vector(row.at("explode_mm")),within=vector(row.at("stack_mm"));
    auto sample=[&](size_t index,double t,V base,V e,V w){
        auto& k=knots.at(index);
        require(k.size()==4&&k.at(0)==t,"Shelf advance "+id);
        for(double u:{std::max(0.,(t-100.)/30.),std::min(1.,t/30.)}){
            double v=(t-30.*u)/100.;
            V actual=V{k[1],k[2],k[3]}+u*apart+v*within;
            require(length(actual-(base+u*e+v*w))<1.e-7,"Shelf pose "+id);
        }
    };
    if(tank){
        double z=id=="cooling-expansion-tank-r"?16.:id.ends_with("-cap-r")?31.:48.;
        auto check=[&](size_t i,double t,double dy,double dz){
            sample(i,t,{0.,dy,dz},{0.,66.,0.},{0.,31.,z});
        };
        require(knots.size()==9,"Tank stage count");
        check(0,0.,0.,0.);check(1,.6,0.,36.);check(2,2.5,-12.,36.);
        check(3,5.5,-12.,94.);check(4,8.,-12.,94.);check(5,11.,-12.,36.);
        check(6,13.5,0.,36.);check(7,16.,0.,0.);check(8,130.,0.,0.);
    }else if(post){
        const V down{0.,0.,-286.},tray{0.,211.*s,35.},end{0.,-63.3*s,-286.};
        const double rise=right?119.:130.;
        require(knots.size()==7&&row.at("role")=="fastener","Post stages");
        sample(0,0.,V(0.),down,tray);sample(1,.6,{0.,0.,45.},down,tray);
        sample(2,2.5,{0.,0.,47.},down,tray);sample(3,5.5,{0.,0.,rise},down,tray);
        sample(4,6.2,{0.,s*(195.-y),rise},end,{0.,0.,35.});
        V park{835.-(right?905.:918.),s*(177.-y),rise};
        sample(5,8.,park,end,{0.,0.,35.});sample(6,130.,park,end,{0.,0.,35.});
    }else{
        const V arm{-148.,0.,-293.},zero(0.),side{0.,s*(380.-y),-43.};
        require(knots.size()==6&&row.at("role")=="support","Seat stages");
        sample(0,0.,zero,arm,zero);sample(1,.08,{0.,0.,-9.},arm,zero);
        sample(2,5.,{0.,0.,-43.},arm,zero);sample(3,11.,side,arm,zero);
        for(size_t i:{4,5})sample(i,i==4?15.:130.,side+V{70.,0.,0.},arm,zero);
    }
}

// Count only the eight named shelf and tank paths in the new set.
// Keep the earlier sets and all their membership checks independent.
size_t checkStaged(Glb& glb){
    rearJunction(glb);
    const auto forks=extensionPaths(glb);
    // The eight front door members have ordinary linear travel. Do not let
    // a missing member or a hand swap hide behind an unchanged staged count.
    for(string side:{"l","r"})for(string item:{"jacket","saddle-1","saddle-2","saddle-3"}){
        auto id="door-hardware-front-door-carrier-"+item+"-"+side;
        auto& row=glb.info(id);
        double hand=side=="l"?-1.:1.;
        require(row.at("assembly_id")=="front-door-"+side&&row.at("motion_track")==row.at("assembly_id")&&
                row.at("fit_verified")==false&&row.at("stack_mm")==Json{9.,-242.*hand,148.}&&
                row.at("explode_mm")==Json{-103.,890.*hand,25.},"Front carrier "+id);
    }
    const string prefix="drivetrain-front-drive-coolant-pump-";
    const std::map<string,V> expected{
        {"50-w-l",{0.,-4.,0.}},{"50-w-brace-l",{0.,-18.,0.}},
        {"50-w-closure-screw-l",{0.,-45.,0.}},{"bracket-l",{0.,0.,0.}},
        {"mount-screw-1-l",{0.,-6.,0.}},{"mount-screw-2-l",{0.,-6.,0.}},
        {"cover-screw-1-l",{-16.,-4.,0.}},{"cover-screw-2-l",{-16.,-4.,0.}},
        {"cover-screw-3-l",{-16.,-4.,0.}}};
    const Json path={{"rate",{0.,100.}},{"knots",Json::array({
        {0.,0.,0.,0.},{10.,0.,-25.,0.},{100.,-7.,-99.,-49.}})}};
    // Partition the complete rear carrier set by exact identity. An
    // unrelated staged motion must still fail the original count.
    std::map<string,double> carrier;
    for(string side:{"l","r"})for(string item:{"jacket","saddle-1","saddle-2","saddle-3"})
        carrier.emplace("door-hardware-rear-door-carrier-"+item+"-"+side,side=="l"?-1.:1.);
    std::set<string> shelf={"cooling-expansion-tank-r","cooling-expansion-tank-cap-r",
        "cooling-expansion-tank-front-ear-screw-r","cooling-expansion-tank-rear-ear-screw-r"};
    for(string side:{"l","r"})for(string item:{"post","seat"})
        shelf.insert("subframes-front-drive-shelf-centre-"+item+"-"+side);
    size_t count=0,pumps=0,sockets=0,staged=0,members=0;
    for(auto& [id,_]:glb.rows){
        auto& row=glb.info(id);
        bool wired=id.starts_with("door-hardware-front-door-carrier-")||
                   id.starts_with("door-hardware-rear-door-carrier-")||
                   id.starts_with("front-bumper-parking-transfer-")||
                   id.starts_with("end-supports-front-extension-parking-")||
                   id.starts_with("cargo-rear-floor-loom-")||
                   id.starts_with("rear-bumper-rear-parking-harness-tail")||
                   id.starts_with("rear-bumper-rear-parking-harness-takeoff");
        members+=wired;
        staged+=row.contains("spread_path_mm");
        if(wired||row.contains("spread_path_mm"))
            require(fileId(row.at("class").get<string>()+" "+row.at("component").get<string>())==id,
                    "Changed identity "+id);
        if(shelf.erase(id)){
            checkShelfMotion(id,row);
            continue;
        }
        if(forks.contains(id)||id=="rear-bumper-rear-parking-harness-tail"||
           id=="rear-bumper-rear-parking-harness-tail-cap")continue;
        if(id=="rear-bumper-plate-carrier-socket-l"||id=="rear-bumper-plate-carrier-socket-r"){
            const Json withdrawal={{"rate",{0.,100.}},{"knots",Json::array({
                {0.,0.,0.,0.},{6.,0.,0.,0.},{100.,51.,0.,190.}})}};
            require(row.at("assembly_id")=="rear-bumper"&&row.at("motion_track")==""&&
                    row.at("fit_verified")==false&&row.at("spread_path_mm")==withdrawal,
                    "Rear plate socket path "+id);
            require(row.at("explode_mm")==Json{693.,0.,-82.}&&
                    length(vector(row.at("stack_mm"))-V{-51.871057586,0.,-123.869166052})<1.e-6,
                    "Rear plate socket travel "+id);
            ++sockets;
            continue;
        }
        if(auto it=carrier.find(id);it!=carrier.end()){
            double hand=it->second;
            auto& route=row.at("spread_path_mm");
            auto& k=route.at("knots");
            V stack=vector(row.at("stack_mm"));
            require(route.at("rate")==Json{0.,100.}&&k.size()==6&&
                    row.at("motion_track")==string("rear-door-")+id.back()&&
                    row.at("assembly_id")==row.at("motion_track")&&row.at("fit_verified")==false&&
                    length(stack-V{-6.,-240.*hand,358.})<1.e-9&&
                    length(vector(row.at("explode_mm"))-V{135.,890.*hand,25.})<1.e-9,"Rear carrier "+id);
            auto check=[&](size_t i,double w,double x,double y,double z){
                auto& knot=k.at(i);
                require(knot.size()==4&&knot[0]==w&&
                        length(stack*(w/100.)+V{knot[1],knot[2],knot[3]}-V{x,y*hand,z})<1.e-9,
                        "Rear carrier stage "+id);
            };
            check(0,0.,0.,0.,0.);check(1,36.,5.,-89.,50.);check(2,43.5,19.,-107.,183.);
            check(3,48.,-10.,-114.,224.);check(4,54.,-6.,-130.,358.);check(5,100.,-6.,-240.,358.);
            carrier.erase(it);
            continue;
        }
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
    require(shelf.empty(),"Missing shelf or tank paths");
    require(carrier.empty(),"Missing rear carrier paths");
    require(pumps==expected.size(),"Incomplete drive pump set");
    require(sockets==2&&glb.rows.contains("rear-bumper-plate-carrier"),"Rear plate socket pair");
    const auto joint=checkFrontParking(glb);
    require(count==18+joint,"Expected four pickup sets, four fan screws, two charge port parts and seven front parking parts");
    for(auto id:{"charging-flap-catch-socket","charging-flap-latch-plunger"}){
        auto& row=glb.info(id);
        auto& route=row.at("spread_path_mm");
        require(route.at("rate")==Json{0.,100.},"Missing charge port path");
        bool plunger=string(id).ends_with("plunger");
        auto& knots=route.at("knots");
        require(row.at("assembly_id")=="charge-port-l"&&row.at("motion_track")==""&&
                row.at("stack_mm")==Json{68.,0.,0.}&&row.at("explode_mm")==Json{37.,-365.,53.}&&
                row.at("fit_verified")==false&&knots.size()==6,"Charge port carrier");
        auto at=[&](size_t i,double w,V expected){
            auto& k=knots.at(i);
            require(k.size()==4&&k[0]==w&&length(V{k[1],k[2],k[3]}+V{.68*w,0.,0.}-expected)<1.e-9,
                    "Charge port stage");
        };
        at(0,0.,V(0.));at(1,3.,{-5.,-1.,-8.5});at(2,12.,{-15.,2.,-14.});at(3,55.,{-25.,25.,-10.});
        at(4,70.,plunger?V{12.,24.,-28.}:V{-22.,28.,-30.});
        at(5,100.,plunger?V{50.,29.,-65.}:V{25.,-5.,-15.});
    }
    for(auto end:{"lower-l","lower-r","upper-l","upper-r"}){
        auto& row=glb.info(string("cooling-fan-tab-screw-")+end);
        require(row.at("spread_path_mm").at("rate")==Json{100.,0.},"Missing fan path");
        double out=string(end).ends_with("-l")?-160.:160.;
        require(row.at("assembly_id")=="cooling-module"&&row.at("motion_track")==""&&
                row.at("fit_verified")==false&&row.at("explode_mm")==Json{-289.,0.,-458.}&&
                row.at("stack_mm")==Json{129.,0.,0.}&&row.at("spread_path_mm").at("knots")==Json::array({
                {0.,0.,0.,0.},{6.,27.,0.,0.},{38.,-12.,out,140.},{100.,25.,out,64.}}),"Fan stage");
    }
    for(bool front:{true,false})for(bool left:{true,false})corner(glb,front,left);
    require(members==16+7+7,"Unexpected parking or door carrier membership");
    require(joint==7&&forks.size()==4&&staged==27+sockets+8+joint+2+forks.size()+8,"Incomplete staged records");
    return staged;
}
}
int main(int argc,char** argv)try{
    require(argc==2,"pickup_motion vehicle.glb");
    Glb glb(argv[1]);
    auto total=checkStaged(glb);
    std::cout<<"PASS "<<total<<" staged records (4 three-part pickup sets, 4 fan screws, "
             <<"2 charge port parts, 9 drive pump parts, 2 rear plate sockets, "
             <<"8 rear carrier paths, 7 front parking parts, 2 rear loom parts, 4 extension forks and 8 shelf and tank parts)\n";
    return 0;
}catch(std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
