#include "p2/restraints.hpp"
#include "p2/seat.hpp"
#include "belt_post.hpp"
#include "belt_mesh.hpp"
#include <cmath>

namespace p2::restraints {
namespace {
constexpr auto sketch="Parked belt study. MY22 diagram and MY24 appearance. Inferred locations and sections, no safety or fastening data";
using belt::axis;
using belt::crown;
using belt::drop;
using belt::heel;
using belt::highPivot;
using belt::middle;
using belt::reelFoot;
using belt::reelTop;
using belt::runnerTop;
using belt::slope;
Solid stamping(const Poly& outline,double y0,double y1,double roll=.65){
    return roundedPlate(outline,-y1,-y0,roll,4).Rotate(90);
}
Poly trimWindow(double extra){
    auto outline=rect(-42.-extra,-105.-extra,42.+extra,54.+extra,8.+extra,8);
    for(auto& p:outline)p.x+=slope*p.y;
    return outline;
}
struct BeltAssembly {
    Model& m;
    void pair(const std::string& name,Mat finish,const Solid& shape)const{
        m.both("Front seats",name,finish,shape,Print::Skip,sketch);
    }
    void boot()const;
    void guide()const;
    void ribbon()const;
    void slidingTongue()const;
};

void BeltAssembly::slidingTongue()const{
    // Parked belt. A slotted slider and a separate stamped tongue.
    // Approximate proportions from the MY24 buckle close-up, no latch internals.
    V rest{2487.,632.,714.};
    auto head=roundedPlate(rect(-32.,-14.,32.,12.,6.,8),-4.6,4.6,2.4,6).Rotate(90);
    head-=sectionPrism(rect(-24.5,-6.,24.5,6.,1.66,6),-7.,7.);
    head-=sectionPrism(rect(-19.,-16.,19.,-8.1,1.,4),-2.25,2.25);
    pair("Latch sleeve",Graphite,head.Translate(rest));
    auto tab=roundedPlate(roundCorners({{-18.4,-8.65},{-18.4,-14.7},{-10.,-17.5},
        {-9.25,-45.7},{9.25,-45.7},{10.,-17.5},{18.4,-14.7},{18.4,-8.65}},2.25,6),-1.69,1.69,.47,4).Rotate(90);
    tab-=sectionPrism(rect(-6.15,-41.35,6.15,-33.8,.97,6),-3.,3.);
    tab-=sectionPrism(rect(-7.97,-30.51,7.97,-17.94,1.05,6),-2.4,-1.25);
    for(bool left:{false,true}){
        auto stamped=(tab+seat::dateStamp(left)).Translate(rest);
        m.add("Front seats",left?"Latch plate L":"Latch plate R",Chrome,
              left?mirror(stamped):stamped,Print::Skip,sketch);
    }
}

void BeltAssembly::guide()const{
    // Upper moulding, indexed track behind it and loose shoulder loop.
    // Use a swept side profile so the bezel follows the narrowing post.
    auto bezel=stamping(trimWindow(0.),-1.45,3.1,1.45);
    Poly opening=rect(-34.1,-28.,34.1,44.,9.,8);
    for(auto& p:opening)if(p.y<0.)p.y-=10.*(1.-sqr(p.x/34.1));
    bezel-=sectionPrism(opening,-9.,11.);
    auto tilt=[](const Solid& s){
        return s.Transform({{1.,0.,0.},{0.,1.,0.},{0.,-drop,1.},crown});
    };
    auto cover=stamping(rect(-31.,12.,31.,41.,6.,6),-4.,7.,2.4);
    for(double x:{-18.,18.}){
        bezel-=box({x,.85,46.2},{4.6,2.4,9.});
        cover+=box({x,.85,44.1},{3.62,1.54,12.2});
    }
    // Rear lips hook behind the trim at the long edges. A second pair
    // of tabs enters blind pockets at the top of the guide.
    for(double sign:{-1.,1.}){
        auto clips=[&](double z,double depth){
            double x=sign*39.7;
            auto leg=box({x,depth*.5+.6,z},{2.8,depth,15.});
            auto lip=ovalBox({x+4.6*sign,depth-.3,z},{11.2,2.1,14.7},.7);
            auto shear=[](V& p){p.x+=slope*p.z;};
            bezel+=leg.Warp(shear)+lip.Warp(shear);
        };
        clips(-79.,8.9);clips(37.8,9.5);
    }
    pair("Belt guide",Sill,tilt(bezel));
    pair("Belt adjuster",Graphite,tilt(cover));
    pair("Shoulder slot",Seal,tilt(stamping(rect(-24.,17.,24.,33.,4.,6),-6.81,-4.4,.93)));
}

void BeltAssembly::boot()const{
    auto boot=ovalBox({2472.,602.8,392.},{65.,28.4,32.},7.);
    boot-=ovalBox({2472.,603.,391.},{60.,24.,41.},5.);
    boot-=box({2472.,606.,378.},{77.,13.,16.});
    pair("Belt end",Sill,boot);
}

void BeltAssembly::ribbon()const{
    // One rolled ribbon from the coil, over the shoulder roller, through
    // the tongue and back around the lower cross pin.
    pair("Gold webbing",Belt,seat::web({
        {2419,683.4,405},{2419,683.4,422},{2419,682,437},{2419,673,458},
        {2419,672,465},{2419,669,470},{2419,655,482},{2419,649,491},
        {2420,648,516},{2423,650,580},{2434,656,716},{2447,656,811},
        {2462,647,904},{2467,644,928},{2468,641,943},{2470,639,953},{2481,628,1012},
        {2496,605,1089},{2514,587,1130},{2516,585,1148},
        {2516,584.4,1154},{2516,582.5,1157.7},{2516,578,1159.9},
        {2516,574,1159.5},{2516,568,1158},{2516,550,1148},
        {2514,542,1137},{2511,543,1111},{2507,570,1031},
        {2494,605,946},{2489,624,814},{2487.5,625,745},
        {2487,625,722},{2487,625,720},{2487,627,717},{2487,637,711},
        {2487,639,708},{2487,639,704},{2486.5,639,680},{2485,630,608},
        {2475,602,452},{2473,598,425},{2472,598,390},{2472,599,378},
        {2472,599.7,373},{2472,603,369},{2472,609,369},{2472,613,373},
        {2472,613,381},{2472,606,396},{2472,603,416},{2474,605,445}
    },{1,0,0},44.,1.52));
}
} // namespace
void install(Model& m){
    BeltAssembly set{m};
    auto add=[&](const std::string& name,Mat finish,const Solid& shape){
        set.pair("Post belt "+name,finish,shape);
    };
    belt::Post<belt::MeshTools,decltype(add)> post(add);
    post.cage();set.guide();post.guide();
    post.eye();set.boot();post.anchor();post.supports();
    set.slidingTongue();set.ribbon();
}
void slots(const std::string& part,std::vector<openings::Slot>& list){
    double s=part.ends_with(" R")?1.:-1.;
    auto rectSlot=[&](V p,Poly profile,double depth){
        p.y*=s;
        list.push_back({{p,{0.,-1.,0.}},std::move(profile),-depth,depth});
    };
    if(part.starts_with("Upper B post trim "))rectSlot(crown,trimWindow(1.4),60.);
    if(part.starts_with("Lower B post trim "))rectSlot({heel.x,620.,heel.y},
                                                         ellipse({0.,0.},{9.,9.},48),23.);
    if(part.starts_with("B pillar inner ")||part.starts_with("B jamb facing "))
        rectSlot({axis.x,672.,axis.z},rect(-40.,-43.,40.,98.,7.,8),35.);
}
void holes(const std::string& part,std::vector<openings::Hole>& list){
    bool jamb=part.starts_with("B jamb facing ");
    if(!jamb&&!part.starts_with("B pillar inner "))return;
    double s=part.ends_with(" R")?1.:-1.;
    auto bore=[&](P p,double y,double radius){
        list.push_back({{p.x,s*y,p.y},{0.,1.,0.},radius,32.,48});
    };
    bore(reelTop,675.,4.3);bore(reelFoot,675.,6.46);
    bore(heel,675.,5.95);
    for(double sign:{-1.,1.})bore({middle.x+sign*15.,middle.y+10.},664.,4.04);
    bore(runnerTop,586.,5.68);
    if(jamb)bore(highPivot,598.,5.7);
}
} // namespace p2::restraints
