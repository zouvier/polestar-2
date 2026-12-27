// Regression on the model's separate upholstery, foam and return.
// These are reconstruction checks. They do not specify a vehicle fixture.
#include "p2/assembly.hpp"
#include "p2/clearance.hpp"
#include "p2/closures.hpp"
#include "p2/seat.hpp"
#include "p2/seat_tracks.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace p2;
using std::string;

void check(bool ok,const string& what){
    if(!ok)throw std::runtime_error(what);
}

bool onePiece(const Solid& part){
    return part.Status()==Solid::Error::NoError&&!part.IsEmpty()&&part.Volume()>0.&&
           part.Genus()==0&&part.Decompose().size()==1;
}

double common(const Solid& a,const Solid& b){
    auto overlap=a^b;
    check(overlap.Status()==Solid::Error::NoError,"Intersection failed");
    return overlap.IsEmpty()?0.:overlap.Volume();
}

void gap(const Solid& a,const Solid& b,double lower,double upper,const string& name){
    const double d=a.MinGap(b,upper);
    check(d>lower&&d<upper&&common(a,b)==0.,name);
}

double front(const Solid& part,double y,double z){
    auto h=part.RayCast({2520.,y,z},{2740.,y,z});
    check(!h.empty(),"Missing front section");
    return h.front().position.x;
}

bool covers(const Solid& cover,const Solid& base,double y){
    // Compare the rolled face with the leading foundation at the same lateral station.
    const double reach=front(base,y,476.)-front(cover,y,550.);
    return reach>18.&&reach<28.;
}

void inspect(const std::map<string,const Part*>& parts,int hand){
    const string side=hand<0?"-l":"-r";
    auto get=[&](const string& id)->const Solid&{return parts.at(id)->solid;};
    auto panel=[&](const string& name)->const Solid&{
        const Part& p=*parts.at("rear-seats-bench-"+name+side);
        check(p.op==Print::Skip&&links::track(p).empty()&&onePiece(p.solid),"Fixed trim "+name+side);
        return p.solid;
    };
    const auto& cover=panel("nose");
    const auto& foam=panel("nose-underpad");
    const auto& hem=panel("nose-apron");
    const auto& base=get("rear-seats-bench");
    const double y=335.*hand;

    check(std::abs(low(cover).x-2569.5)<.05,"Leading roll station"+side);
    check(std::abs(front(cover,y,580.)-2600.9)<.2,"Thigh section"+side);
    check(covers(cover,base,y),"Exposed foundation"+side);
    check(!covers(cover.Translate({32.,0.,0.}),base,y),"Short pad control");
    check(foam.Volume()>2.09e6&&foam.Volume()<2.13e6,"Foam fill"+side);
    for(double width:{245.,285.,335.,360.,420.,480.}){
        auto h=foam.RayCast({2601.,width*hand,640.},{2601.,width*hand,460.});
        check(h.size()==2&&h[0].position.z-h[1].position.z>74.,"Broken thigh support"+side);
    }
    gap(cover,foam,.4,2.,"Cover separation");
    gap(cover,hem,.4,2.,"Return to cover");
    gap(hem,foam,.4,2.,"Return to foam");
    gap(foam,base,3.,4.,"Foundation separation");
    gap(cover,panel("pad"),1.,2.,"Transverse join");
    check(common(hem.Translate({4.,0.,0.}),foam)>1.,"Penetrating return control");
    for(string edge:{"inner","outer"}){
        gap(cover,panel(edge+"-bolster"),.7,2.,"Side join "+edge);
        const auto& wrap=panel(edge+"-wrap");
        for(string bead:{"seam","stitch"}){
            const auto& line=panel(edge+"-"+bead);
            check(high(line).x-low(line).x>300.,"Truncated seam");
            gap(line,wrap,.08,2.,"Detached seam");
        }
    }

    const string back="backrest"+side,slide="front-seat"+side;
    const auto& face=get(back+"-rear-restraint-face"+side);
    double nearest=20.;
    for(int i=0;i<=108;++i){
        auto moved=face.Transform(links::transform(back,i).matrix());
        if(low(moved).z>high(cover).z+nearest||low(moved).x>high(cover).x+nearest)continue;
        nearest=std::min(nearest,moved.MinGap(cover,20.));
    }
    check(nearest>12.9&&nearest<13.2,"Folded roll clearance"+side);
    auto flat=face.Transform(links::transform(back,108.).matrix());
    check(common(flat,cover.Translate({0.,0.,18.}))>1.,"Raised crown control");
    links::validatePose({{back,108.},{slide,tracks::foldLimit}});
    bool rejected=false;
    try{links::validatePose({{back,1.},{slide,40.01}});}
    catch(const std::invalid_argument&){rejected=true;}
    check(rejected,"Fold and front travel interlock");
}
}

int main()try{
    using namespace p2;
    Model seats;
    addSeats(seats);
    Catalogue names;
    std::map<std::string,const Part*> parts;
    for(const auto& part:seats.parts)check(parts.emplace(names.next(part),&part).second,"Duplicate seat");
    for(int hand:{-1,1})inspect(parts,hand);
    std::cout<<"Rear cushion sections, seams, returns, fold and controls passed\n";
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
