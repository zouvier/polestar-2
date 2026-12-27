// Standalone p2core test. Arguments: generated model directory and
// config/wheels.json. Uses existing GLBs, writes no model assets.
#include "pickup_glb.hpp"
#include "p2/clearance.hpp"
#include "p2/inflation.hpp"
#include <cmath>
#include <iostream>
namespace {
using namespace wheelSpeedTest;
using std::string;
double intersection(const Solid& a,const Solid& b){
    auto shape=a^b;
    require(shape.Status()==Solid::Error::NoError,"Boolean error");
    return shape.IsEmpty()?0.:shape.Volume();
}
Part part(Glb& file,const string& id){
    const auto& row=file.info(id);
    return {row.at("class"),row.at("component"),Black,file.solid(id),Print::Skip,row.at("evidence")};
}
void registration(const Assignment& a,V apart,V stack,const string& id){
    require(length(a.apart-apart)<1.e-8&&length(a.stack-stack)<1.e-8,"Wrong offset "+id);
}
void corner(Glb& car,Glb& wheels,const Setup& setup,const Axle& axle,const string& end){
    bool front=axle.isFront;
    string row=front?"front":"rear",prefix=row+"-wheels-"+row+"-";
    V out{0.,end=="-r"?1.:-1.,0.};
    auto tyre=part(wheels,prefix+"tyre"+end);
    auto rim=part(wheels,prefix+(setup.isStock()?"performance-rim":"study-rim")+end);
    auto disc=part(car,"brakes-"+row+"-replacement-disc"+end);
    auto t=classify(tyre),r=classify(rim),d=classify(disc);
    require(fileId(t.title)==row+"-wheel"+end&&t.role=="tyre"&&t.title==r.title&&r.role=="rim",
            "Lost wheel assembly "+end);
    registration(t,r.apart,r.stack,tyre.name);
    require(dot(r.apart-d.apart,out)>0.&&dot(r.stack-d.stack,out)>0.&&
            intersection(disc.solid,rim.solid)==0.&&clearance::surfaceSeparation(disc.solid,rim.solid)<1.e-6,
            "Rim mounting contact "+rim.name);
    auto port=inflation::Port(axle.wheel,setup.design);
    V axis=end=="-l"?mirrorY(port.v):port.v;
    auto check=[&](const string& name,V delta){
        auto piece=part(wheels,prefix+fileId(name)+end);
        auto a=classify(piece);
        require(a.title==r.title,"Moved to another assembly "+name);
        registration(a,r.apart,r.stack+delta,piece.name);
    };
    if(setup.isStock())check("acoustic strip",{});
    check("valve stem",{});check("valve sleeve",38.*axis);
    check("valve core",62.*axis);check("valve pin",62.*axis);check("valve",96.*axis);
    check("centre cap",240.*out);
    for(int i=1;i<=5;i++){
        check("lug bolt "+std::to_string(i),160.*out);
        check("lug collar "+std::to_string(i),90.*out);
    }
    auto door=[&](const string& key,double angle,P uv,V control,bool challenge){
        auto item=part(car,key+end);
        auto track=links::track(item);
        require(track==row+"-door"+end,"Missing door track "+track);
        auto pose=links::resolve(track,{{track,angle}});
        auto motion=classify(item);
        auto other=item.solid.Transform(pose.matrix()).Translate(uv.x*motion.apart+uv.y*motion.stack);
        if(challenge)require(intersection(tyre.solid.Translate(control),other)>.01,"Weak door control "+item.name);
        auto moved=tyre.solid.Translate(uv.x*t.apart+uv.y*t.stack);
        require(intersection(moved,other)==0.&&clearance::surfaceSeparation(moved,other)>.001,
                "Tyre crosses "+item.name+" in "+setup.id);
    };
    if(front){
        door("door-hardware-front-door-lower-hinge-leaf",0.,{1.,.98},
             (676.+.98*255.)*out+V{0.,0.,-29.},setup.isStock());
    }else{
        auto shortTravel=.98*(1250.*out+V{0.,0.,-29.});
        bool challenge=setup.isStock()||setup.id=="study21";
        door("cladding-rear-door-cladding",13.,{.98,0.},shortTravel,challenge);
        door("panels-rear-door",14.,{.98,0.},shortTravel,challenge);
        door("panels-rear-door",65.,{1.,1.},{},false);
    }
}
}
int main(int argc,char** argv)try{
    require(argc==3,"wheel_motion MODEL_DIR config/wheels.json");
    fs::path folder=argv[1];
    Glb car(folder/"vehicle.glb");
    size_t corners=0;
    for(auto& setup:readSetups(argv[2])){
        Glb layer(folder/"layers"/(setup.id+".glb"));
        for(string end:{"-l","-r"})for(auto& a:{setup.front,setup.rear}){
            corner(car,layer,setup,a,end);++corners;
        }
    }
    require(corners==16,"Missing study corner");
    std::cout<<"PASS 16 wheel seats and corner assignments, 32 door poses, 10 positive controls\n";
    return 0;
}catch(const std::exception& e){
    std::cerr<<"FAIL "<<e.what()<<'\n';return 1;
}
