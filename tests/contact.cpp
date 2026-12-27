// Small, synthetic regression cases. Run in an empty scratch folder.
#include "p2/contact.hpp"
#include <fstream>
#include <iostream>
#include <cmath>
#include <chrono>
using namespace p2;
namespace {
int n=0;
void expect(bool ok,const std::string& reason){++n;if(!ok)throw std::runtime_error(reason);}
void near(double a,double b,double tol=1.e-6){expect(std::abs(a-b)<tol,"Unexpected distance "+std::to_string(a)+" vs "+std::to_string(b));}
template<class F>void reject(F test,const std::string& reason){
    try{test();}
    catch(const std::exception& e){
        std::cout<<"Rejected "<<reason<<" — "<<e.what()<<"\n";
        ++n;return;
    }
    throw std::runtime_error("Unexpected acceptance of "+reason);
}
const std::string key="panels-front-door-l";
Setup setup(){Setup s;s.id="synthetic";s.design="performance";return s;}
Model sample(const Solid& plate) {
    Model m;m.add("Panels","Front door L",Paint,plate,Print::Skip,"Synthetic test geometry");
    return m;
}
auto picked(const Solid& p){return contact::select(sample(p),setup(),key,false);}
auto all(const Model& m){return contact::select(m,setup(),"all",true);}
void shallowCoupon(){
    // A low square pyramid on a plate. The tip is two binary32 steps
    // above 50 mm. Losing it changes the integral by area * rise / 3.
    constexpr double rise=0x1p-17,area=180.*180.;
    V a{0,0,50},tip{90,90,50+rise},down{0,0,10};
    Net plate;
    for(V b:{V{180,0,50},V{180,180,50},V{0,180,50},V{0,0,50}}){
        plate.quad(a,b,tip,a);
        plate.quad(b,a,a-down,b-down);
        a=b;
    }
    plate.quad({0,0,40},{0,180,40},{180,180,40},{180,0,40});
    writeStl("shallow.stl",plate.solid("Shallow peak"));
    Json region={{"units","mm"},{"plane","xy"},{"minimum_mm",{0,0,45}},
                 {"maximum_mm",{180,180,55}},{"spacing_mm",2},{"max_error_mm",.1}};
    auto pair=contact::coupons("shallow",{},"shallow.stl","top",region,3.);
    double pip=.6*16.*1.8*1.8*std::sin(pi/16.);
    near(pair["positive"]["volume_mm3"],area*(3.+rise/3.)-pip);
    near(pair["negative"]["volume_mm3"],area*(3.+2.*rise/3.)-2.*pip);
}
void fixture(){
    shallowCoupon();
    const auto large=box({50,0,50},{100,80,100});
    auto t=picked(large);
    auto crop=[](int axis){
        Json lo={40,-10,40},hi={60,10,60};
        lo[axis]=-50;hi[axis]=110;
        return Json{{"units","mm"},{"plane",axis==0?"yz":axis==1?"xz":"xy"},
                    {"minimum_mm",lo},{"maximum_mm",hi},{"spacing_mm",10},{"max_error_mm",.01}};
    };
    reject([&]{contact::panelPatch(t,"right",crop(2),"bad");},"inconsistent outward direction");
    reject([&]{contact::panelPatch(all(sample(large)),"right",crop(1),"bad");},"assembly patch");
    auto twin=box({50,0,90},{80,60,6})+box({50,0,50},{80,60,6});
    reject([&]{contact::panelPatch(picked(twin),"top",crop(2),"bad");},"two outward faces");
    auto pinhole=large-box({46,5,50},{.2,.2,130});
    reject([&]{contact::panelPatch(picked(pinhole),"top",crop(2),"bad");},"hole between knots");
    auto failPiece=[&](auto target,const Json& region,double base,const std::string& why){
        reject([&]{contact::coupons("bad-piece",target,{},"top",region,base);},why);
        expect(!fs::exists("bad-piece"),"Partial coupon export after invalid input");
    };
    failPiece(t,crop(1),3.,"non-normal coupon direction");
    failPiece(t,crop(2),1.9,"insufficient backing");
    failPiece(t,crop(2),30.1,"oversize backing");
    failPiece(all(sample(large)),crop(2),3.,"assembly coupon");
    failPiece(picked(twin),crop(2),3.,"ambiguous sheets");
    failPiece(picked(pinhole),crop(2),3.,"pinhole under pad");
    auto band=crop(2);band["maximum_mm"][0]=59.;
    failPiece(t,band,3.,"small coupon");
    band=crop(2);band["maximum_mm"][2]=99.;
    failPiece(t,band,3.,"surface outside requested depth");
    writeStl("prism.stl",large);
    reject([&]{contact::coupons("bad-piece",t,"prism.stl","top",crop(2),3.);},"conflicting sources");
    for(auto s:{"left","right","top","bottom","front","rear"}){
        auto ax=contact::axes(s);
        bool z=ax.out.z!=0;
        Gauge g{s,ax.out.x?0.:50.,z?-15.:35.,z?15.:65.,4.,2.};
        int axis=ax.out.x?0:ax.out.y?1:2;
        for(bool fromScan:{false,true}){
            auto dir=fs::path(std::string(s)+(fromScan?"-scan-pair":"-pair"));
            auto data=fromScan?contact::coupons(dir,{},"prism.stl",s,crop(axis),3.):
                               contact::coupons(dir,t,{},s,crop(axis),3.);
            expect(data.at("source").at("kind")==(fromScan?"scan":"part")&&
                   data["fit_verified"]==false&&data==readJson(dir/"coupon.json"),"Coupon provenance");
            near(data["mated_height_mm"],6.);
            auto asVector=[](const Json& a){return V{a[0],a[1],a[2]};};
            V paired{};
            for(int side:{1,-1}){
                std::string id=side>0?"positive":"negative";
                auto& part=data[id];auto& transform=part["bed_to_vehicle"];
                auto x=asVector(transform["x"]),y=asVector(transform["y"]),z=asVector(transform["z"]);
                auto corner=asVector(transform["origin_mm"]);
                near(dot(cross(x,y),z),1.);
                near(dot(z,ax.out),side);
                near(dot(x,ax.station),1.);
                auto pip=part["first_pip_xy_mm"];
                V p=corner+x*pip[0].get<double>()+y*pip[1].get<double>()+z*3.;
                if(side==1)paired=p;
                near(dot(p-paired,p-paired),0.);
                near(p[axis],ax.out[axis]>0?high(large)[axis]:low(large)[axis]);
                near(part["volume_before_marking_mm3"],1200.);
                expect(part["index_pips"]==(side>0?1:2),"Identification marks");
                for(auto ext:{".3mf",".stl","-in-place-mm.stl"})
                    expect(fs::file_size(dir/(id+ext))>84,"Missing coupon solid");
            }
            double removed=1200.-data["positive"]["volume_mm3"].get<double>();
            near(removed,.6*16.*1.8*1.8*std::sin(std::acos(-1.)/16.));
            near(1200.-data["negative"]["volume_mm3"].get<double>(),2.*removed);
            reject([&]{contact::coupons(dir,t,{},s,crop(axis),3.);},"overwrite");
        }
        auto patch=fs::path(std::string(s)+"-patch");
        auto study=contact::panelPatch(t,s,crop(axis),patch);
        auto& detail=study["deviation"];
        expect(detail["panel"]["member"]["component_id"]==key&&detail["panel"]["view"]==s&&
               detail["grid_points"]==9&&detail["opposite_faces_omitted"]==2,"Panel patch source");
        near(detail["max_absolute_depth_error_mm"],0.);
        std::ifstream xyz(patch/"sampled-grid.csv");
        std::string row;std::getline(xyz,row);
        int knots=0;
        while(std::getline(xyz,row)){
            for(int j=0;j<3+axis;j++)row.erase(0,row.find(',')+1);
            near(std::stod(row),ax.out[axis]>0?high(large)[axis]:low(large)[axis]);
            ++knots;
        }
        expect(knots==9,"Missing projected knots");
        auto report=contact::gauge(s,g,t);
        auto info=readJson(fs::path(s)/"profile.json");
        auto pos=info["local_to_vehicle"]["origin_mm"];
        V center(50,0,50);
        double d=dot(center,ax.out)+(ax.out.y?40.:50.);
        near(dot(V{pos[0],pos[1],pos[2]},ax.out),d+.0015);
        near(info["samples"][3]["outermost_mm"],d);
        near(info["samples"][3]["edge_mm"],d+.0015);
        Gauge offset=g;
        offset.standOff=.063;
        auto placed=fs::path("off-"+std::string(s));
        auto copy=contact::gauge(placed,offset,t);
        auto shifted=readJson(placed/"profile.json");
        auto world=shifted["local_to_vehicle"]["origin_mm"];
        near(dot(V{world[0],world[1],world[2]},ax.out),d+.0645);
        near(copy["placement"]["stand_off_mm"],.063);
        near(copy["edge"]["verification"]["min_edge_minus_outermost_mm"],.0645);
        near(shifted["samples"][3]["outermost_mm"],d);
        near(shifted["samples"][3]["edge_mm"],d+.0645);
        expect(copy["mesh"]==report["mesh"],"Changed local plate for stand-off");
        offset.standOff=-.5;
        reject([&]{contact::gauge("negative-offset",offset,t);},"negative gauge stand-off");
        expect(!fs::exists("negative-offset"),"Bad stand-off wrote output");
        near(info["mesh"]["volume_mm3"],(30*14-12.5)*4);
        expect(report["contact_surface"]["component_id"]==key&&!report["fit_verified"].get<bool>(),"Wrong source");
        auto hit=contact::probe(t,center+ax.out*(d-dot(center,ax.out)+.125),ax.out,"");
        near(hit["delta_mm"],.125);
        near(contact::probe(t,center+ax.out*(d-dot(center,ax.out)-.5),ax.out,key)["delta_mm"],-.5);
        expect(contact::probe(t,{500,500,500},ax.out,"")["delta_mm"].is_null(),"Miss should remain null");
    }
    Gauge g{"top",50,-8,8,4,4};
    auto base=box({50,0,49.6},{20,30,.8});
    auto lower=box({50,0,47.5},{20,30,.5});
    auto back=all([&]{auto a=sample(base);a.add("Door structure","Front door inner pressing L",Paint,lower);return a;}());
    auto step=box({50.76,.34,50.01},{.24,.18,.08});
    auto hole=box({50.76,.34,50.0},{.24,.18,2.5});
    auto ridge=Solid::Hull(std::vector<V>{{50.45,.05,49.99},{51.05,.05,49.99},{51.05,.65,49.99},
                                           {50.45,.65,49.99},{50.75,.35,50.14}});
    auto peak=picked(base+ridge);
    auto detail=contact::gauge("peak",g,peak);
    auto log=readJson("peak/profile.json");
    double hi=0;
    for(const auto& row:log["samples"]){
        hi=std::max(hi,row["outermost_mm"].get<double>());
        for(auto val:row["depths_mm"])near(val,50.);
    }
    near(hi,50.14);
    expect(log["edge"]["additional_knots"]>0,"A narrow feature was lost");
    // Repeat through the registered scan path. The peak is both between
    // the three diagnostic lines and between regular Y stations.
    writeStl("ridge.stl",base+ridge);
    auto scan=writeGauge("from-scan",g,{},"ridge.stl");
    auto scanLog=readJson("from-scan/profile.json");
    double peakDepth=0;
    for(auto& row:scanLog["samples"]){
        peakDepth=std::max(peakDepth,row["outermost_mm"].get<double>());
        for(auto& v:row["depths_mm"])near(v,50.);
    }
    near(peakDepth,50.14,1e-5);
    expect(scan["edge"]["additional_knots"]>0&&scan["selection"]["kind"]=="scan","Missing adaptive scan edge");
    expect(scan["edge"]["verification"]["boolean_pairs_after_bounds"]==0,"Invented scan solid");
    writeStl("disjoint.stl",(base-hole)+lower);
    reject([&]{writeGauge("hidden",g,{},"disjoint.stl");},"different scan layer behind pinhole");
    writeStl("small-step.stl",base+step);
    reject([&]{writeGauge("raised",g,{},"small-step.stl");},"abrupt scan step");
    auto triangles=[](const fs::path& file,bool obstruction){
        std::ofstream out(file,std::ios::binary);
        char header[80]{};uint32_t size=obstruction?3u:2u;
        out.write(header,80);out.write(reinterpret_cast<char*>(&size),4);
        auto face=[&](V a,V b,V c){
            float row[12]{};int idx=3;uint16_t flags=0;
            for(auto p:{a,b,c})for(int j=0;j<3;++j)row[idx++]=float(p[j]);
            out.write(reinterpret_cast<char*>(row),48);out.write(reinterpret_cast<char*>(&flags),2);
        };
        // Open sheet including mixed winding and zero header normals.
        face({45,-12,50},{55,-12,50},{55,12,50});
        face({45,-12,50},{45,12,50},{55,12,50});
        if(obstruction)face({50.7,.18,49.9},{50.7,.24,50.2},{50.7,.32,49.9});
    };
    triangles("flat.stl",false);
    auto measured=writeGauge("open-scan",g,{},"flat.stl");
    near(measured["mesh"]["spans_mm"][1],14.);
    triangles("fin.stl",true);
    reject([&]{writeGauge("fin",g,{},"fin.stl");},"vertical scan fin between planes");
    auto original=writeGauge("old",g,base+ridge);
    near(original["mesh"]["spans_mm"][1],14.);
    expect(log["edge"]["verification"]["min_edge_minus_outermost_mm"]>=0,"Profile crossed the peak");
    std::cout<<"Peak depth "<<hi<<", three legacy planes all 50, "<<log["edge"]["additional_knots"]<<" extra travel knots\n";
    auto check=[&](const contact::Selection& target,std::string reason){
        auto dir=fs::path("fail")/reason;
        reject([&]{contact::gauge(dir,g,target);},reason);
        expect(!fs::exists(dir),"Unexpected files after rejection");
    };
    check(picked(base+step),"small vertical step between samples");
    check(picked(base-hole),"through hole between samples");
    check(picked((base-hole)+lower),"hole hidden by disconnected backing");
    Model split=sample(base-hole);split.add("Door structure","Front door inner pressing L",Paint,lower);
    check(all(split),"hole hidden by another component");
    Model obstructed=sample(base+ridge);
    obstructed.add("Handles","Front door pull L",Paint,step.Translate({-1.4,0,0}));
    check(all(obstructed),"partially overlapping lower peak");
    Model tied=sample(base);tied.add("Handles","Front door pull L",Paint,base);
    check(all(tied),"coincident skins");
    check(picked((base-box({50,0,50},{.0002,20,4}))+lower),"hairline gap over backing");
    auto bad=g;bad.station=85;
    reject([&]{contact::gauge("no-hit",bad,picked(base));},"no band");
    bad=g;bad.station=41.5;
    reject([&]{contact::gauge("half-hit",bad,picked(base));},"partial width");
    bad=g;bad.end=16;
    reject([&]{contact::gauge("short",bad,picked(base));},"out of travel");
    reject([&]{contact::gauge("peak",g,peak);},"nonempty selected output");
    reject([&]{contact::select(sample(base),setup(),"all",false);},"all is not a part");
    reject([&]{contact::select(sample(base),setup(),"missing",true);},"missing assembly");
    auto selectedDoor=contact::select(sample(base),setup(),"front-door-l",true);
    expect(selectedDoor.members.size()==1,"Assembly selection");
    auto layer=contact::gauge("stack",g,back);
    expect(layer["contact_surface"]["component_id"]==key,"Backing displaced the contact");
    const V top{0,0,1};
    auto item=contact::probe(back,{50,0,48},top,"door-structure-front-door-inner-pressing-l");
    near(item["delta_mm"],.25);
    expect(item["in_front_or_coincident_in_selection"].size()==1,"Hidden surface not identified");
    reject([&]{contact::probe(back,{50,0,48},top,"");},"ambiguous probe");
    reject([&]{contact::probe(selectedDoor,{50,0,48},top,"door-structure-front-door-inner-pressing-l");},"label outside selection");
    Model repeat=sample(base);repeat.add("Panels","Front door L",Paint,lower);
    auto second=contact::select(repeat,setup(),key+"-2",false);
    near(contact::probe(second,{50,0,48},top,"")["delta_mm"],.25);
    auto csv=[](std::string rows,bool label) {
        std::ofstream("data.csv")<<"id,view,x_mm,y_mm,z_mm"<<(label?",component_id":"")<<"\n"<<rows;
    };
    csv("a,top,50,0,51,"+key+"\nb,top,50,0,47,door-structure-front-door-inner-pressing-l\nc,top,80,0,50,"+key+"\n",true);
    auto probes=contact::compare("data.csv","out.json",back);
    expect(probes["hits"]==2&&probes["misses"]==1,"Miss count");
    near(probes["statistics_mm"]["mean_signed"],.125);
    expect(probes["by_component_mm"].size()==2,"Missing group");
    auto previous=readJson("out.json");
    for(const auto& text:{"a,top,50,0,50,","a,top,50,0,50,missing","a,top,50,0,50","a,top,50,0,nan,panels-front-door-l",
                         "a,top,50,0,50,panels-front-door-l\na,top,50,0,50,panels-front-door-l"}) {
        csv(text,true);reject([&]{contact::compare("data.csv","out.json",back);},"invalid labelled CSV");
        expect(previous==readJson("out.json"),"Invalid probe changed output");
    }
    csv("a,top,50,0,51",false);
    reject([&]{contact::compare("data.csv","out.json",back);},"unlabelled ambiguous CSV");
    auto one=contact::compare("data.csv","one.json",selectedDoor);
    near(one["statistics_mm"]["mean_signed"],1.);
    csv("a,top,500,0,50",false);
    auto none=contact::compare("data.csv","miss.json",back);
    expect(none["hits"]==0&&none["statistics_mm"].is_null(),"All missed probes");
    auto surface=contact::trace(picked(base),g,4);
    auto flat=box({8,7,2},{16,14,4});
    reject([&]{contact::checkStrip(picked(base),flat,{48,-8,49.99},contact::axes("top"),surface);},"forced inward contour");
}
} // namespace
int main()try{
    auto original=fs::current_path();
    auto output=original/("contact-tests-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    if(!fs::create_directory(output))throw std::runtime_error("Could not reserve a fresh scratch directory");
    fs::current_path(output);
    fixture();
    fs::current_path(original);
    fs::remove_all(output);
    std::cout<<n<<" assertions passed.\n";
}catch(const std::exception& e){std::cerr<<"After "<<n<<" checks: "<<e.what()<<"\n";return 1;}
