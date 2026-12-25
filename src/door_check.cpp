#include "p2/door_check.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2::stays {
Layout locate(bool rear){
    auto ref=posts::mount(rear,false);
    const auto& hinge=rear?links::rearPin:links::frontPin;
    return {hinge.at(rear?575.:624.),ref.u,ref.v,ref.n,rear?-43.:-49.,rear?-77.2:-61.95,
       rear?P{-16.,-53.}:P{-16.,-43.},rear?P{53.,-29.}:P{53.,-21.}};
}
namespace {
bool host(const std::string& name){
    return name=="Hinge post R"||name=="Hinge post L"||name=="B pillar R"||name=="B pillar L";
}
bool inner(const std::string& name){
    return name.starts_with("Front door inner pressing ")||name.starts_with("Rear door inner pressing ");
}
}
void holes(const std::string& name,std::vector<openings::Hole>& all){
    if(!host(name)&&!inner(name))return;
    auto a=locate(name.starts_with("B ")||name.starts_with("Rear"));
    auto hand=[&](V p){return name.ends_with(" L")?mirrorY(p):p;};
    if(inner(name)){
        for(double h:{-25.,25.})all.push_back({hand(a.at(32.,a.guide.y,h)),hand(a.u),4.5,11.,40});
    }else{
        all.push_back({hand(a.at(a.heel,a.wall)),hand(a.v),5.6,13.,44});
    }
}
void slots(const std::string& name,std::vector<openings::Slot>& all){
    if(!inner(name))return;
    auto a=locate(name.starts_with("Rear"));
    auto hand=[&](V p){return name.ends_with(" L")?mirrorY(p):p;};
    // The arm swings through a larger opening in the door pressing
    // than in the rotating guide. Cut both skins along their common axis.
    openings::Plane f{hand(a.at(32.,a.guide.y-1.8)),hand(a.u)};
    f.u=hand(a.v);f.v=hand(a.n);
    all.push_back({f,rect(-15.,-11.,15.,11.,2.8,5),-11.,11.});
}
void hardware(std::vector<posts::Fitting>& kit,bool rear){
    using profile::axis;
    auto g=locate(rear);
    V a=g.anchor(),b=g.throat(),e=normalize(b-a),s=cross(g.n,e);
    // The metal check arm swings about the eye while two shoulders on
    // the door retain a guide. The flexible detents are visual only.
    using Frame=manifold::mat3x4;
    auto frame=[&](V base){return Frame{g.u,g.v,g.n,base};};
    auto bar=[&](V base){return Frame{e,s,g.n,base};};
    auto make=[&](std::string name,bool moving,Mat finish,Frame basis)->posts::Fitting&{
        std::string root=rear?"Rear ":"Front ";
        return kit.emplace_back(posts::Fitting{root+(moving?"door ":"")+"check "+name,
                                moving,finish,basis,{},{},{}});
    };
    // Anchor plate and eye. The hardware is a fit-study reconstruction.
    double dx=g.eye.x-g.heel,dy=g.eye.y-g.wall;
    auto foot=frame(g.at(g.heel,g.wall));
    auto& mount=make("anchor",false,Graphite,foot);
    mount.y.extrude(rect(-13.,-18.,14.,18.,3.6,4),0.,5.);
    mount.y.bore(axis(5.15,-2.,8.),{},44);
    for(double z:{-15.2,10.6}){
        auto cheek=roundCorners({{-7.,-3.7},{12.,-3.7},{dx+4.,-dy+7.},
                        {dx+6.,-dy-4.},{dx-4.,-dy-7.},{dx-8.,-dy-6.}},2.7,5);
        mount.z.extrude(cheek,z,z+4.6);
        mount.z.pin(8.3,z,z+4.6,{dx,-dy},48);
    }
    mount.z.bore(axis(4.25,-18.,18.),{dx,-dy},40);
    auto& anchor=make("anchor screw",false,Brake,foot).y;
    anchor.turn({{0.,-14.},{3.1,-14.},{4.1,-13.},{4.1,5.5},{7.4,5.5},{7.4,6.6},
                        {6.4,7.3},{6.4,10.4},{5.9,11.},{0.,11.}},44);
    anchor.cut.push_back({profile::Feature::Extrusion,ellipse({},{3.2,3.2},6),{},8.,12.});
    auto& female=make("anchor seat",false,Alloy,foot).y;
    female.extrude(rect(-10.,-10.,10.,10.,4.),-11.,-5.6);
    female.bore(axis(4.65,-13.,-4.),{},44);
    make("pivot",false,Brake,frame(a)).z.turn({{0.,-16.9},{3.,-16.9},{3.66,-16.1},
                {3.66,15.65},{5.7,15.65},{5.7,17.},{4.7,17.9},{0.,17.9}},44);

    // Independent cushion lands just beyond each trial door stop.
    const double stopFace=rear?122.70:113.5,tip=stopFace+8.;
    auto& link=make("strap",true,Graphite,bar(a)).z;
    link.pin(8.55,-9.2,9.2,{},48);
    link.extrude(roundCorners({{4.,-5.8},{13.,-5.8},{22.,-3.7},{28.,-3.7},
        {38.,-4.5},{53.,-4.5},{69.,-2.8},{79.,-2.8},{87.,-3.9},{95.,-3.4},
        {105.,-3.4},{111.,-4.1},{tip,-4.1},{tip,4.1},{111.,4.1},{102.,3.3},
        {94.,3.3},{85.,4.1},{76.,2.9},{69.,2.9},{51.,4.4},{37.,4.4},{29.,3.4},
        {18.,3.4},{12.,5.9},{4.,5.9}},2.7,4),-7.5,7.5);
    link.bore(axis(4.25,-11.,11.),{},40);
    auto& stop=make("strap buffer",true,Seal,bar(a)).x;
    stop.extrude(rect(-10.,-11.,10.,11.,3.2,5),stopFace,stopFace+10.);
    stop.cut.push_back({profile::Feature::Extrusion,rect(-4.6,-8.,4.6,8.,.46,4),{},stopFace-2.,tip+.8});
    auto& guide=make("swivel",true,Black,bar(b));
    guide.z.pin(12.2,-14.1,14.1,{},64);
    guide.z.pin(5.8,-20.8,20.8,{},48);
    guide.x.cut.push_back({profile::Feature::Extrusion,rect(-5.45,-8.4,5.45,8.4,1.24,6),{},-16.,16.});

    auto hand=frame(b);
    auto& framePlate=make("carrier",true,Graphite,hand);
    framePlate.x.extrude(rect(-17.7,-33.,19.6,33.,4.8,5),-17.,-13.5);
    framePlate.x.cut.push_back({profile::Feature::Extrusion,rect(-12.,-10.,14.7,10.,2.3,4),{},-20.,-12.});
    for(double z:{-19.6,14.9}){
        auto ear=roundCorners({{-15.,-16.},{3.,-16.},{10.,-10.},{11.,-6.},{11.,6.},
                            {10.,10.},{5.,15.},{-15.,15.}},4.,5);
        framePlate.z.extrude(ear,z,z+4.7);
    }
    framePlate.z.bore(axis(6.35,-22.,22.),{},48);
    for(double z:{-25.,25.})framePlate.x.bore(axis(4.18,-22.,-11.),{0.,z},40);
    for(int d:{-1,1}){
        auto at=frame(b+g.n*(25.*d));
        std::string pos=d<0?"lower ":"upper ";
        auto& stud=make(pos+"stud",true,Brake,at).x;
        stud.turn({{0.,-32.},{2.7,-32.},{3.55,-31.1},{3.55,-13.05},{5.,-13.05},
             {5.,-10.4},{4.,-9.92},{0.,-9.92}},40);
        auto& nut=make(pos+"nut",true,Alloy,at).x;
        nut.extrude(ellipse({},{6.6,6.6},6),-28.6,-22.7);
        nut.bore(axis(4.,-31.,-21.),{},40);
    }
}
} // namespace p2::stays
