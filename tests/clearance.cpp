#include "p2/clearance.hpp"
#include "p2/excursion.hpp"
#include "p2/assembly.hpp"
#include "p2/headlining.hpp"
#include <chrono>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
using namespace p2;
namespace {
using clearance::Request;
int done;
void expect(bool ok,const std::string& what){
    ++done;
    if(!ok)throw std::runtime_error(what);
}
void near(double x,double y,double tolerance=1.e-6){
    expect(std::abs(x-y)<=tolerance,"Expected "+std::to_string(y)+", measured "+std::to_string(x));
}
template<class Fn>void reject(Fn f){
    bool caught=false;try{f();}catch(const std::exception&){caught=true;}
    expect(caught,"Bad input accepted");
}
V point(const Json& a){return {a[0],a[1],a[2]};}
void motionBounds(){
    auto curves=links::keyframes()["tracks"];
    auto play=links::playback(curves);
    near(play.at("steps_per_unit").get<double>(),10.);
    int sampled=0;
    for(auto& [id,keys]:curves.items()){
        const auto& rows=play.at("tracks").at(id);
        expect(rows.size()==10*(keys.size()-1)+1,"Missing playback rows "+id);
        for(size_t i=0;i<rows.size();++i){
            const auto& row=rows[i];
            expect(row.size()==7,"Bad transform "+id);
            double norm=0.;
            for(int j=0;j<7;++j){
                const double v=row[j].get<double>();
                expect(std::isfinite(v),"Non-finite playback component "+id);
                if(j<4)norm+=v*v;
                if(i%10==0)near(v,keys[i/10][j<4?"q":"mm"][j<4?j:j-4].get<double>(),1.e-10);
            }
            near(norm,1.,1.e-9);
            ++sampled;
        }
    }
    std::cout<<sampled<<" playback poses checked\n";
    int tested=0;
    for(auto& [track,poses]:curves.items()){
        auto channel=links::channel(track);
        const auto& motion=links::channels().at(channel);
        for(auto sweep:{channel,motion.parent}){
            if(sweep.empty())continue;
            double end=links::channels().at(sweep).maximum;
            links::Settings initial;
            if(sweep!=channel)initial[channel]=.4*motion.maximum;
            if(sweep==channel&&!motion.parent.empty())initial[motion.parent]=.47*links::channels().at(motion.parent).maximum;
            if(channel=="passage")initial.clear();
            if(sweep=="cup-insert")initial["armrest"]=links::channels().at("armrest").maximum;
            V lo{1321.,track.ends_with("-l")?-861.:825.,685.},hi=lo+V{40.,55.,210.};
            auto cap=links::Excursion(track,sweep,initial,lo,hi);
            expect(cap.driver==(sweep==channel?track:sweep),"Incorrect channel dependency");
            for(int n:{1,7,53}){
                for(int i=0;i<n;++i){
                    auto start=end*i/n,finish=end*(i+1)/n,mid=.5*(start+finish);
                    double limit=cap.bound(mid,.5*(finish-start));
                    if(!std::isfinite(limit)){
                        expect(n<53,"Bound failed to contract for "+track);
                        continue;
                    }
                    auto moving=initial;
                    moving[sweep]=mid;
                    auto middle=links::resolve(track,moving);
                    for(double f:{0.,.013,.25,.71,.997,1.}){
                        moving[sweep]=start+(finish-start)*f;
                        auto pose=links::resolve(track,moving);
                        double worst=0.;
                        for(int k=0;k<8;++k){
                            V p{k&1?hi.x:lo.x,k&2?hi.y:lo.y,k&4?hi.z:lo.z};
                            worst=std::max(worst,length(pose.apply(p)-middle.apply(p)));
                        }
                        expect(worst<=limit+1.e-7,"Excursion exceeded for "+track+" at "+std::to_string(mid)+" bound "+std::to_string(limit)+" measured "+std::to_string(worst));
                        tested+=8;
                    }
                }
            }
        }
    }
    std::cout<<curves.size()<<" tracks, "<<tested<<" point excursions checked\n";
}
void sunVisors(){
    namespace shade=overhead::visor;
    for(std::string side:{"-l","-r"}){
        const auto visor="visor"+side,lid="vanity"+side,elbow=visor+"/elbow";
        auto hand=[&](V p){return side=="-l"?mirrorY(p):p;};
        for(double stop:{0.,.1,49.9,50.,50.1,87.,100.}){
            links::Settings state{{visor,stop}};
            links::validatePose(state);
            auto bracket=links::resolve(elbow,state),leaf=links::resolve(visor,state);
            for(double t:{-75.,0.,180.}){
                V p=hand(shade::roller+t*shade::across);
                near(length(leaf.apply(p)-bracket.apply(p)),0.);
                if(stop<=50.)near(length(p-bracket.apply(p)),0.);
                p=hand(shade::pivot+t*shade::normal);
                near(length(p-bracket.apply(p)),0.);
            }
            if(stop==50.){
                for(double angle:{0.,1.,43.2,shade::lid}){
                    state[lid]=angle;
                    links::validatePose(state);
                    for(double t:{-71.,57.}){
                        V p=hand(shade::vanity+t*shade::across);
                        near(length(leaf.apply(p)-links::resolve(lid,state).apply(p)),0.);
                    }
                }
            }else{
                state[lid]=1.;
                reject([&]{links::validatePose(state);});
            }
        }
        reject([&]{links::validatePose({{lid,1.}});});
        reject([&]{links::validatePose({{visor,50.},{lid,shade::lid+.1}});});
        reject([&]{links::validatePose({{visor,100.1}});});
    }
    links::validatePose({{"visor-l",100.},{"visor-r",50.},{"vanity-r",shade::lid}});
}
void run(const fs::path& dir){
    sunVisors();
    motionBounds();
    for(std::string side:{"-l","-r"}){
        auto seat="front-seat"+side, extension="thigh"+side;
        for(double fore:{0.,31.,100.})for(double pad:{0.,.5,74.,100.}){
            auto p=links::resolve(extension,{{seat,fore},{extension,pad}}).apply({1820.,330.,424.7});
            near(p.x,1820.+2.16*fore-.48*pad);
            near(p.y,330.);near(p.z,424.7);
        }
    }
    auto path=dir/"candidate.stl";
    auto part=box({100,100,100},V(10.));
    // The BVH reports boundary distance, even under full containment.
    near(clearance::surfaceSeparation(part,box({100,100,100},V(2.))),4.);
    near(clearance::surfaceSeparation(part,box({109,100,100},V(10.))),0.);
    near(clearance::surfaceSeparation(part,box({113,114,100},V(10.))),5.);
    near(clearance::surfaceSeparation(part,box({100,611,100},V(10.))),501.);
    reject([&]{clearance::surfaceSeparation(part,Solid{});});
    // Continuous linear motion. Both endpoints miss this 0.3 mm tab.
    const auto thin=box({137.125,100,100},{.3,5.,5.});
    auto pathHit=clearance::linearContact(part,thin,{1000,0,0});
    expect(pathHit.found,"Missed short crossing");
    near(pathHit.fraction,(137.125-.15-105.)/1000.,2.e-8);
    near(length(pathHit.moving-pathHit.fixed),0.,1.e-5);
    auto reverse=clearance::linearContact(thin,part,{-1000,0,0});
    near(pathHit.fraction,reverse.fraction);
    expect(!clearance::linearContact(part,thin,{-1000,0,0}).found,"Wrong direction");
    expect(!clearance::linearContact(part,thin,{31,0,0}).found,"Travel limit ignored");
    auto tangent=clearance::linearContact(part,box({130,110,100},V(10.)),{20,0,0});
    expect(tangent.found,"Endpoint touch missed");
    near(tangent.fraction,1.);
    expect(!clearance::linearContact(part,box({130,110.1,100},V(10.)),{200,0,0}).found,
           "False near contact");
    auto plate=box({100,100,150},{20.,20.,4.})-box({100,100,150},{11.,11.,12.});
    expect(!clearance::linearContact(part,plate,{0.,0.,100.}).found,"Failed a clear through-hole");
    auto clipped=clearance::linearContact(part,plate,{2.,0.,100.});
    expect(clipped.found,"Missed bore rim");
    near(clipped.fraction,.43);
    auto grazing=clearance::linearContact(plate,plate,V(0.));
    expect(grazing.found&&grazing.fraction==0.,"Lost initial contact");
    reject([&]{clearance::linearContact(part,Solid{},V(0.));});
    reject([&]{clearance::linearContact(part,part,V(std::numeric_limits<double>::infinity()));});
    writeStl(path,part);
    auto candidate=clearance::candidate(path);
    near(candidate.Volume(),1000.);
    auto damaged=[&](auto change){
        std::ifstream in(path,std::ios::binary);std::string data((std::istreambuf_iterator<char>(in)),{});
        change(data);auto bad=dir/"bad.stl";
        std::ofstream(bad,std::ios::binary).write(data.data(),data.size());
        reject([&]{clearance::candidate(bad);});
    };
    damaged([](auto& bytes){bytes.resize(73);});
    damaged([](auto& bytes){bytes.resize(bytes.size()-1);});
    damaged([](auto& bytes){bytes[80]=11;bytes.resize(bytes.size()-50);});
    damaged([](auto& bytes){bytes[98]=char(0xc0);bytes[99]=char(0x7f);});
    damaged([](auto& bytes){bytes.replace(96,12,bytes.substr(108,12));});
    damaged([](auto& bytes){for(size_t j=0;j<12;++j)std::swap(bytes[96+j],bytes[108+j]);});
    damaged([](auto& bytes){for(size_t i=96;i<bytes.size();i+=50)for(int j=0;j<12;++j)std::swap(bytes[i+j],bytes[i+j+12]);});
    // Turn one vertex through the opposite wall without changing topology.
    damaged([](auto& bytes){
        for(size_t i=96;i<bytes.size();i+=50)for(size_t j=i;j<i+36;j+=12){
            float p[3];std::memcpy(p,bytes.data()+j,12);
            if(p[0]==105&&p[1]==105&&p[2]==105){
                float q[]={100,100,86};std::memcpy(bytes.data()+j,q,12);
            }
        }
    });
    writeStl(dir/"two.stl",part+part.Translate({32,0,0}));
    reject([&]{clearance::candidate(dir/"two.stl");});
    Request req;req.file=path;req.wheel="factory20";req.within=2.;
    auto trial=[&](Solid vehicle){
        Model car;car.add("Panels","Front door L",Paint,vehicle);
        auto result=clearance::evaluate(req,candidate,car);
        expect(!result["fit_verified"].get<bool>()&&!result["continuous_sweep"].get<bool>(),"Incorrect assurance");
        auto row=result.at("critical_pair");
        near(length(point(row.at("on_candidate_mm"))-point(row.at("on_component_mm"))),row.at("surface_gap_mm"));
        return row;
    };
    auto apart=trial(part.Translate({20,0,0}));
    near(apart["material_gap_mm"],10.);
    expect(apart["state"]=="separate","Missing nearest neighbour beyond search band");
    auto contact=trial(part.Translate({10,0,0}));
    expect(contact["state"]=="contact","Face tangency misclassified");
    near(contact["common_volume_mm3"],0.);
    auto enclosed=trial(box({100,100,100},V(4.)));
    near(enclosed["surface_gap_mm"],3.);
    near(enclosed["material_gap_mm"],0.);
    near(enclosed["common_volume_mm3"],64.);
    auto crossed=trial(box({100,100,100},{80.,1.,1.}));
    near(crossed["surface_gap_mm"],0.);near(crossed["common_volume_mm3"],10.);
    near(trial(part.Translate({8.,0.,0.}))["common_volume_mm3"],200.);
    near(trial(part.Translate({13.,14.,22.}))["surface_gap_mm"],13.);
    // Compare oblique edge and face minima with an independent kernel.
    for(int k=1;k<=40;k++){
        auto oblique=box(V(0.),{17.,2.2,1.7}).Rotate(4.*k,17.*k,3.*k)
                     .Translate({115.+k*.3,97.+7.*std::sin(k),100.+std::cos(k)*12.});
        auto report=trial(oblique);
        near(report["material_gap_mm"],candidate.MinGap(oblique,100.),1.e-5);
    }
    // The continuous tool must see a thin middle obstacle even though
    // both endpoints and all whole-percent samples are disjoint.
    Request pathReq;
    pathReq.file=path;pathReq.wheel="factory20";pathReq.within=.01;
    auto pass=[&](Solid moving,Solid fixed,V d){
        Model assembly;assembly.add("Panels","Front door L",Paint,fixed);
        pathReq.travel=d;
        auto r=clearance::evaluate(pathReq,moving,assembly);
        expect(r["continuous_sweep"]==true&&r["fit_verified"]==false,"Incorrect travel scope");
        auto row=r.at("critical_pair");
        expect(row.at("fraction")>=0.&&row.at("fraction")<=1.,"Bad travel position");
        near(length(point(row.at("on_candidate_mm"))-point(row.at("on_component_mm"))),
             row.at("witness_separation_mm"));
        return row;
    };
    pathReq.output=dir/"pass";
    auto strike=pass(candidate,thin,{1000.,0.,0.});
    expect(strike["state"]=="encounter","Missed a short obstruction");
    near(strike["distance_along_path_mm"],31.975,1.e-5);
    for(auto filename:{"review.glb","clearance.json","pairs.csv"})
        expect(fs::file_size(pathReq.output/filename)>0,"Missing sweep file");
    reject([&]{pass(candidate,thin,{1000.,0.,0.});});
    pathReq.output.clear();
    auto hole=pass(candidate,plate,{0.,0.,100.});
    near(hole["minimum_material_gap_mm"],.5);
    near(hole["witness_separation_mm"],.5);
    expect(hole["state"]=="separate","Hole was filled");
    auto rim=pass(candidate,plate,{2.,0.,100.});
    near(rim["fraction"],.43);
    auto captured=pass(candidate,box(V(100.),V(4.)),{10.,0.,0.});
    near(captured["minimum_material_gap_mm"],0.);
    near(captured["witness_separation_mm"],3.);
    near(captured["initial_common_volume_mm3"],64.);
    expect(captured["state"]=="initial_overlap","Interior overlap missed");
    expect(pass(candidate,part.Translate({10.,0.,0.}),{-20.,0.,0.})["state"]=="initial_contact",
           "Start face touch missed");
    expect(pass(candidate,part.Translate({20.,0.,0.}),{10.,0.,0.})["state"]=="encounter",
           "End face touch missed");
    auto slot=box(V(100.),V(20.))-box(V(100.),{6.,6.,28.});
    auto finger=box({100.,100.,141.},V(2.));
    // In particular the moving solid must retain its own through-hole.
    near(pass(slot,finger,{0.,0.,90.})["minimum_material_gap_mm"],2.);
    reject([&]{pass(candidate,part,V(0.));});
    reject([&]{pass(candidate,part,V(std::numeric_limits<double>::quiet_NaN()));});
    pathReq.sweep="mirror-l";pathReq.intervals=1;
    reject([&]{pass(candidate,part,{22.,0.,0.});});
    pathReq.sweep.clear();pathReq.intervals=0;
    // For convex solids the convex hull of the two endpoints is exact.
    // Compare oblique minima to that independent kernel construction,
    // then remeasure the recovered time on the original candidate.
    for(int i=0;i<55;i++){
        auto moving=box(V(0.),{12.,4.,3.}).Rotate(i*5.5,i*8.,i*3.).Translate({64.,95.,97.});
        auto fixed=box(V(0.),{3.,3.,7.}).Rotate(i*4.,i*8.,i*10.).Translate({112.,118.,105.});
        V d{90.,3.+5.*std::sin(i),5.*std::cos(i)};
        auto row=pass(moving,fixed,d);
        auto gap=Solid::Hull({moving,moving.Translate(d)}).MinGap(fixed,100.);
        near(row["minimum_material_gap_mm"],gap,2.e-5);
        auto moved=moving.Translate(d*row["fraction"].get<double>());
        near(moved.MinGap(fixed,100.),gap,2.e-5);
        auto back=pass(fixed,moving,-d);
        near(back["minimum_material_gap_mm"],gap,2.e-5);
    }

    Model small;
    auto mounted=V{1820.,-893.,780.};
    auto door=box(mounted,V(8.));
    small.add("Panels","Front door L",Paint,door);
    auto target=links::transform("front-door-l",33.5).apply(mounted);
    small.add("Panels","Front fender L",Paint,box(target,V(12.)));
    auto obstacle=box(target,V(4.));
    req.sweep="front-door-l";req.intervals=4;req.output=dir/"result";
    auto study=clearance::evaluate(req,obstacle,small);
    expect(study["sample_count"]==5&&study["broad_phase_pairs"]==10,"Sweep skipped endpoint or component");
    expect(study["overlap_pairs"]==6,"Expected one moving and one static obstruction");
    expect(study["samples"][2]["reported"].size()==2,"Lost contact at mid travel");
    for(auto file:{"review.glb","clearance.json","pairs.csv","peak-overlap.stl"})
        expect(fs::file_size(req.output/file)>0,"No review output");
    reject([&]{clearance::evaluate(req,obstacle,small);});
    req.output.clear();
    req.attach="panels-front-door-l";
    auto carried=clearance::evaluate(req,box(mounted,V(4.)),small);
    expect(carried["overlap_pairs"]==6,"The attachment itself must remain in the comparisons");
    req.attach="not-a-component";
    reject([&]{clearance::evaluate(req,part,small);});
    req.attach.clear();req.settings={{"front-door-l",38.}};
    reject([&]{clearance::evaluate(req,part,small);});
    req.settings={{"cup-insert",15.}};
    reject([&]{clearance::evaluate(req,part,small);});
    req.settings.clear();req.sweep.clear();req.intervals=0;
    // The end poses and midpoint miss a 1 mm obstacle on the 7/16 arc.
    // Exercise both moving and stationary candidates. Keep the sampled
    // results separate so an interval witness cannot be mistaken for a knot.
    {
        Request q;
        q.sweep="front-door-l";q.intervals=1;q.within=.2;q.guard=0.;
        auto angle=67.*7./16.;
        auto mark=links::transform(q.sweep,angle).apply(mounted);
        auto target=box(mark,V(1.));
        Model moving;
        moving.add("Panels","Front door L",Paint,box(mounted,V(1.)));
        q.output=dir/"thin";
        auto study=clearance::evaluate(q,target,moving);
        auto report=study["guard"];
        expect(study["overlap_pairs"]==0&&report["status"]=="within_margin","Lost an inter-sample collision");
        expect(report["witness"]["sample"].is_null()&&report["witness"]["state"]=="overlap","Nonuniform witness");
        near(report["witness"]["settings"][q.sweep],angle);
        expect(fs::file_size(q.output/"guard/review.glb")>100&&
               fs::file_size(q.output/"guard/peak-overlap.stl")>84,"Missing new witness solids");
        q.output.clear();
        auto above=target.Translate({0.,0.,35.});
        q.guard=2.;
        auto clear=clearance::evaluate(q,above,moving)["guard"];
        expect(clear["status"]=="above_margin"&&clear["minimum_gap_lower_bound_mm"]>2.&&
               clear["unresolved_intervals"]==0,"Expected a separated arc");
        auto exact=clearance::evaluate(q,door,moving)["guard"];
        expect(exact["status"]=="within_margin"&&exact["witness"]["sample"]==0,"Sample conflict lost");
        Model carry;
        carry.add("Panels","Front door L",Paint,box(mounted+V{0.,0.,15.},V(1.)));
        carry.add("Panels","Front fender L",Paint,target);
        q.guard=0.;
        q.attach="panels-front-door-l";
        auto carried=clearance::evaluate(q,box(mounted,V(1.)),carry)["guard"];
        expect(carried["constant_relative_pairs"]==1&&carried["witness"]["component_id"]=="panels-front-fender-l",
               "Moving candidate missed a stationary obstruction");
        near(carried["witness"]["settings"][q.sweep],angle);
        q.guard=-1.;reject([&]{clearance::evaluate(q,door,carry);});
        q.guard=.1;q.sweep.clear();q.intervals=0;
        reject([&]{clearance::evaluate(q,door,carry);});
    }
    {
        // A moving runner passes a 0.1 mm block by 0.0002 mm. This is
        // larger than the numerical guard but smaller than the final
        // excursion bound. Never turn an exhaustion into a clearance.
        Request q;
        q.sweep="front-seat-l";q.guard=0.;q.intervals=1;
        Model runner;
        V base{1000.,0.,350.};
        runner.add("Front seats","Inner runner L",Alloy,box(base,V(.1)));
        V along{216.*7./16.,0.,0.};
        auto fence=box(base+along+V{0.,.1002,0.},V(.1));
        auto indeterminate=clearance::evaluate(q,fence,runner).at("guard");
        expect(indeterminate["status"]=="unresolved"&&indeterminate["unresolved_intervals"]>0&&
               indeterminate["first_unresolved"]["component_id"]=="front-seats-inner-runner-l"&&
               !indeterminate.contains("minimum_gap_lower_bound_mm"),"Inconclusive interval called clear");
        auto margin=clearance::evaluate(q,fence.Translate({0.,.2,0.}),runner)["guard"];
        expect(margin["status"]=="above_margin"&&margin["minimum_gap_lower_bound_mm"]>0.&&
               margin["minimum_gap_lower_bound_mm"]<=.2002,"Unsound clearance floor");
        q.guard=.3;
        auto nearMiss=clearance::evaluate(q,fence.Translate({0.,.2,0.}),runner)["guard"];
        expect(nearMiss["status"]=="within_margin"&&nearMiss["witness"]["state"]=="separate",
               "A missed target margin was treated as physical contact");
        near(nearMiss["witness"]["material_gap_mm"],.2002);
        q.guard=0.;
        auto trapped=clearance::evaluate(q,box(base+along,V(1.)),runner)["guard"];
        expect(trapped["status"]=="within_margin"&&trapped["witness"]["state"]=="overlap",
               "Interval test missed a fully enclosed solid");
        near(trapped["witness"]["common_volume_mm3"],.001);
        near(trapped["witness"]["surface_gap_mm"],.45);
        q.attach="front-seats-inner-runner-l";
        auto fixed=clearance::evaluate(q,fence,runner)["guard"];
        expect(fixed["status"]=="above_margin"&&fixed["constant_relative_pairs"]==1&&
               fixed["intervals_examined"]==0&&fixed["minimum_gap_lower_bound_mm"]>94.,
               "Co-moving candidate should stay at its initial gap");
    }
    auto bundle=dir/"bundle";fs::create_directories(bundle/"reports");
    Catalogue names;Json list=Json::array();fs::path last;
    for(auto& p:small.parts){
        auto id=names.next(p);auto row=component(p,id);
        auto file=fs::path("parts")/"stl"/row.at("assembly_id").get<std::string>()/(id+".stl");
        last=bundle/file;fs::create_directories(last.parent_path());
        row["stl"]=file.generic_string();
        row["finish"]=finish(p.mat).name;
        row["stl_crc32"]=writeStlChecked(last,p.solid);
        row["geometry"]=inspectMesh(p.solid);list.push_back(row);
    }
    writeJson(bundle/"reports"/"motion.json",links::keyframes());
    Json index={{"units","mm"},{"axes","+X rearward, +Y vehicle right, +Z up"},
        {"origin","Front plane, car center plane, nominal ground"},{"component_count",2},
        {"wheel","factory20"},{"components",list}};
    writeJson(bundle/"reports"/"parts.json",index);
    auto wheel=Json{{"id","factory20"},{"model_check",Json::object()}};
    auto wheelFile=bundle/"reports"/"wheels.json";
    writeJson(wheelFile,Json::array({wheel}));
    auto select=[&](const std::string& id,bool assembly=false){
        return clearance::bundleSelection(bundle,id,assembly);
    };
    auto chosen=select("panels-front-door-l");
    expect(chosen.members.size()==1&&chosen.description.at("wheel")==Json{{"id","factory20"}},
           "Wrong part or wheel in static inspection");
    expect(select("front-door-l",true).members.size()==1,"Unknown assembly in static inspection");
    auto all=select("all",true);
    expect(all.members.size()==2,"Incomplete installed selection");
    auto dest=dir/"section.dxf";
    contact::section(dest,all,'x',mounted.x);
    std::ifstream drawing(dest);
    std::string dxf{std::istreambuf_iterator<char>(drawing),{}};
    expect(dxf.find("panels-front-door-l")!=std::string::npos,"Missing component DXF layer");
    reject([&]{contact::section(dest,all,'z',3000.);});
    reject([&]{contact::section(dest,all,'q',0.);});
    reject([&]{select("panels-front-door-r");});
    reject([&]{select("all");});
    writeJson(wheelFile,Json::array({wheel,wheel}));
    reject([&]{select("all",true);});
    writeJson(wheelFile,Json::array());
    reject([&]{select("panels-front-door-l");});
    writeJson(wheelFile,Json::array({wheel}));
    auto changed=select("panels-front-fender-l");
    req.bundle=bundle;
    near(clearance::evaluate(req,door,{})["critical_pair"]["common_volume_mm3"],512.);
    std::ofstream(last,std::ios::in|std::ios::binary).put('Z');
    reject([&]{clearance::evaluate(req,door,{});});
    reject([&]{changed.members.at("panels-front-fender-l").solid();});
    reject([&]{select("all",true);});
    // Only the selected meshes should be loaded for a single-component query.
    near(select("panels-front-door-l").members.at("panels-front-door-l").solid().Volume(),512.);
    index["components"].erase(1);
    writeJson(bundle/"reports"/"parts.json",index);
    reject([&]{clearance::evaluate(req,door,{});});
    reject([&]{select("panels-front-door-l");});
}
}
int main()try{
    auto dir=fs::current_path()/("clearance-test-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(dir))throw std::runtime_error("Could not create scratch directory");
    run(dir);
    fs::remove_all(dir);
    std::cout<<done<<" clearance assertions passed.\n";
}catch(const std::exception& e){std::cerr<<"After "<<done<<" checks: "<<e.what()<<'\n';return 1;}
