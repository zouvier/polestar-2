// Model-space checks on four estimated pickups. The file needs only p2core.
// The independent screw translation is a collision fixture, not a service path.
#include "../src/knuckles.hpp"
#include "../src/pickup_leads.hpp"
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include <cmath>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace {
using namespace p2;
using std::string;
using Parts=std::map<string,Solid>;

void expect(bool condition,const string& why){
    if(!condition)throw std::runtime_error(why);
}
double measure(const Solid& s){
    expect(s.Status()==Solid::Error::NoError,"Invalid solid");
    return s.IsEmpty()?0.:s.Volume();
}
void near(double observed,double target,const string& name,double tolerance=.003){
    expect(std::abs(observed-target)<tolerance,name+" measured "+std::to_string(observed));
}
double distance(const Solid& a,const Solid& b){
    expect(measure(a^b)<1.e-6,"Material overlap at rest");
    return clearance::surfaceSeparation(a,b);
}
void clearPath(const Solid& a,const Solid& b,V travel,const string& name){
    expect(!clearance::linearContact(a,b,travel).found,name+" blocked during travel");
    expect(distance(a.Translate(travel),b)>.09,name+" final gap");
}

// Use the published model datums independently of the pickup builder.
void check(const Parts& parts,bool front,bool left){
    string name=front?"front":"rear",side=left?"-l":"-r";
    auto part=[&](string item)->const Solid&{return parts.at("suspension-"+name+"-"+item+side);};
    auto& body=part("wheel-speed-sensor");
    auto& bolt=part("wheel-speed-sensor-screw");
    auto& plug=part("wheel-speed-plug-and-lead-section");
    auto& carrier=part("upright");
    double angle=front?.5*(std::atan2(39.,45.)+std::atan2(-22.5,55.)):-78.*deg;
    V z{std::sin(angle),0.,std::cos(angle)},x{z.z,0.,-z.x},y{0.,left?-1.:1.,0.};
    V o=V{front?860.:3595.,0.,345.}+z*(front?69.5:66.5)+y*(front?777.5:780.);
    V eye=o-12.*y;
    expect(body.Genus()==2&&body.Decompose().size()==1&&bolt.Genus()==0,"Guide or eye lost");
    near(distance(body,carrier),.24,"Tab");
    near(distance(body,bolt),.20,"Underside of head");
    near(distance(bolt,carrier),.244,"Pilot");
    // These are positive model gaps. The shoulder and tongue stop a
    // rigid push and pull respectively, without modelling elastic action.
    expect(plug.Genus()==0&&plug.Decompose().size()==1,"Plug topology");
    near(distance(plug,body),.26,"Register");
    expect(distance(plug,carrier)>1.&&distance(plug,bolt)>1.,"Plug clearance");
    auto stop=[&](V d,double gap){
        auto first=clearance::linearContact(plug,body,d);
        expect(first.found&&measure(plug.Translate(d)^body)>.01,"Missing plug stop");
        near(first.fraction*length(d),gap,"Plug stop");
    };
    stop(.95*z,.42);
    stop(-.75*z,.34);
    stop(.63*y,.26);
    stop(-.71*x,.26);
    // Check the jacket on both sides of the arc, including its two
    // witness bands and the explicit end of the estimate.
    V axis=front?z:-x,along=front?x*std::sin(10.*deg)-y*std::cos(10.*deg):-y;
    V start=o+(front?53.*z:31.5*z-23.*x);
    V normal=cross(axis,along);
    double bend=(front?68.:64.)*deg;
    auto centre=[&](double a){
        return start+(front?32.:36.)*(std::sin(a)*axis+(1.-std::cos(a))*along);
    };
    auto section=[&](V c,double radius){
        auto hits=plug.RayCast(c-3.2*normal,c+3.2*normal);
        expect(hits.size()==2,"Missing jacket");
        near((hits.back().distance-hits.front().distance)*6.4,2.*radius,"Jacket width");
    };
    for(int i=0;i<=32;++i)section(centre(bend*i/32.),2.56);
    auto tangent=axis*std::cos(bend)+along*std::sin(bend);
    for(double t:{7.12,9.31})section(centre(bend)+t*tangent,2.91);
    auto cap=plug.RayCast(centre(bend)+11.*tangent,centre(bend)+13.*tangent);
    expect(cap.size()==1,"Missing cut face");
    near(2.*cap.front().distance,1.,"Cut station");
    auto solidWall=[&](V centre,V size,const string& what){
        auto gauge=box(centre,size).Transform({x,y,z,o});
        expect(measure(gauge-body)<1.e-7,"Missing "+what);
    };
    for(double sign:{-1.,1.}){
        // Full-length material at the root of each return. Check a second
        // column at the bridge to catch narrow necks and clipped top ends.
        solidWall({3.4*sign,-6.42,19.},{1.06,1.70,10.72},"guide root");
        solidWall({3.4*sign,-7.50,22.6},{1.10,2.46,3.60},"bridge leg");
    }
    solidWall({0.,-8.56,22.6},{6.32,1.12,3.22},"transverse return");
    solidWall({0.,-5.21,20.8},{8.,1.29,10.4},"socket wall");
    auto channel=box({0.,-7.01,22.},{5.12,1.40,4.2}).Transform({x,y,z,o});
    expect(distance(channel,body)>.10,"Guide throat");
    auto pilot=Solid::Cylinder(12.,2.5,2.5,{96}).Transform({x,cross(z,x),z,eye-7.6*z});
    expect(distance(pilot,body)>.29&&distance(pilot,carrier)>.16,"Nominal shank");
    expect(measure(pilot.Translate(.25*x)^carrier)>.01,"Lost eccentric pilot control");
    expect(measure(bolt.Translate(-.8*z)^body)>.01,"Lost head control");
    expect(measure(body.Translate(1.65*x)^carrier)>.01,"Lost probe control");
    // The tip lies 7.60 below the land. The eye ends at +4.20. At +12.40
    // the tip clears both with 0.60 left above the eye. The upper bridge
    // still blocks a longer straight line, which must stay a positive test.
    auto contact=clearance::linearContact(bolt,body,40.*z);
    expect(contact.found,"Lost upper guide stop");
    double first=40.*contact.fraction;
    expect(first>12.65&&first<13.15,"Unexpected guide stop at "+std::to_string(first));
    auto keeper=clearance::linearContact(bolt,plug,40.*z);
    expect(keeper.found&&keeper.fraction>contact.fraction,"Plug precedes the guide stop");
    for(double t:{7.,7.5,8.,12.4})expect(distance(bolt.Translate(t*z),body)>.24,"Head envelope");
    expect(measure(bolt.Translate(16.*z)^body)>19.,"Long-stroke control");
    V lift=12.4*z,offset=-7.*y;
    for(const Solid* wall:{&body,&carrier,&plug}){
        clearPath(bolt,*wall,lift,"Eye");
        clearPath(bolt.Translate(lift),*wall,offset,"Return");
        clearPath(bolt.Translate(lift+offset),*wall,29.6*z,"Free head");
    }
    auto locked=z*(front?43.:46.);
    clearPath(body,carrier,locked,"Probe and carrier");
    clearPath(bolt,carrier,locked,"Screw and carrier");
    expect(measure(bolt.Translate(-1.29*z)^body)>1.,"Lost separated pair control");
    std::cout<<name<<side<<" first axial stop "<<first<<" mm, local path and paired controls passed\n";
}
}

int main()try{
    using namespace p2;
    Model m;
    for(bool front:{true,false}){
        addKnuckles(m,front);
        pickup::lead::addSections(m,{{front,{}}});
    }
    Catalogue ids;
    Parts selected;
    for(auto& p:m.parts){
        auto id=ids.next(p);
        if(id.ends_with("-wheel-speed-sensor-l")||id.ends_with("-wheel-speed-sensor-r")){
            auto note=component(p,id).at("evidence").get<string>();
            expect(note.find("separate plug and short lead section")!=string::npos&&
                   note.find("No encoder or onward harness modeled")!=string::npos&&
                   note.find("open socket")==string::npos,"Incorrect pickup evidence "+id);
        }
        if(id.find("-wheel-speed-")!=string::npos||id.ends_with("-upright-l")||id.ends_with("-upright-r"))
            expect(selected.emplace(id,exchangeMesh(p)).second,"Duplicate pickup component");
    }
    expect(selected.size()==16,"Expected four pickups, screws, carriers and plug sections");
    for(bool front:{true,false})for(bool left:{false,true})check(selected,front,left);
    return 0;
}catch(const std::exception& error){
    std::cerr<<error.what()<<"\n";
    return 1;
}
