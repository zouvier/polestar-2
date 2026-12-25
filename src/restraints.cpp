#include "p2/restraints.hpp"
#include "p2/seat.hpp"
#include <cmath>

namespace p2::restraints {
namespace {
constexpr auto sketch="Parked belt study. MY22 diagram and MY24 appearance. Inferred locations and sections, no safety or fastening data";
constexpr V axis{2419.,716.,408.};
constexpr V crown{2516.,559.,1160.};
constexpr P highPivot{2516.,1185.};
constexpr P reelTop{2425.,533.},reelFoot{2416.,346.},heel{2468.,355.};
constexpr P middle{2467.,930.};
constexpr double slope=.195;
constexpr double drop=.303;
Solid across(double x0,double x1,double y,double z,double radius,int count=52){
    return Solid::Cylinder(x1-x0,radius,radius,{count}).Rotate(0.,90.,0.).Translate({x0,y,z});
}
Solid stamping(const Poly& outline,double y0,double y1,double roll=.65){
    return roundedPlate(outline,-y1,-y0,roll,4).Rotate(90);
}
Solid pin(P p,double front,double end,double r,double head){
    auto shaft=cylinderY(r,front-.24,end,p.x,p.y,40);
    auto lip=cylinderY(head,front-1.3,front,p.x,p.y,44);
    auto cap=cylinderY(.83*head,front-5.,front-.8,p.x,p.y,6);
    return shaft+lip+cap;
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
    void add(const std::string& name,Mat finish,const Solid& shape)const{
        pair("Post belt "+name,finish,shape);
    }
    void hardware()const;
    void supports()const;
    void cage()const;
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

// The earlier workshop drawing shows a partly recessed box with two
// fixing ears. Keep the visible frame, shell and winding separate. The
// remaining internal mechanisms are deliberately absent.
void BeltAssembly::cage()const{
    auto xy=[](double a,double b,double r){
        return across(axis.x+a,axis.x+b,axis.y,axis.z,r);
    };
    auto drum=xy(-24.,24.,15.4)+xy(-32.,32.,8.25);
    for(int sign:{-1,1}){
        auto end=xy(24.62,26.1,32.7);
        auto flange=end+xy(25.,31.3,14.);
        if(sign<0)flange=flange.Mirror({1,0,0}).Translate({2.*axis.x,0,0});
        drum+=flange;
    }
    add("spindle",Alloy,drum);
    add("winding",Belt,xy(-22.,22.,30.9)-xy(-23.,23.,15.96));
    auto rim=roundCorners({{672.,378.},{678.,370.},{731.,370.},{751.,394.},{751.,439.},
                           {737.,484.},{677.,496.},{667.,489.},{667.,462.},{673.,444.}},5.,5);
    auto ear=prism(rim,27.1,2.7).Transform({{0.,1.,0.},{0.,0.,1.},{1.,0.,0.},{axis.x,0.,0.}});
    ear-=xy(25.,35.,15.);
    auto stud=across(axis.x+24.,axis.x+33.,683.,465.,4.7);
    ear-=stud;
    // Both cheeks are part of the formed support. Turn the base behind
    // the panel and retain a small offset under each external foot.
    auto cup=ear+ear.Mirror({1,0,0}).Translate({2.*axis.x,0.,0.});
    cup+=box({2419.,713.,372.},{58.,67.,2.5});
    cup+=box({2419.,751.,409.},{58.,2.45,43.});
    cup+=box({2419.,724.,481.},{58.,19.,2.65});
    auto wing=sectionPrism(roundCorners({{2387.,488.},{2387.,496.},{2417.,501.},
        {2417.,541.},{2432.,541.},{2432.,536.},{2440.,536.},{2440.,541.},
        {2444.,541.},{2444.,532.},{2433.,532.},{2433.,501.},{2451.,497.},{2451.,488.}},1.6,4),657.,659.9);
    auto foot=sectionPrism(rect(2403.,336.5,2429.,376.,4.),656.1,659.);
    wing-=cylinderY(4.2,653.,670.,reelTop.x,reelTop.y,40);
    foot-=cylinderY(6.4,653.,670.,reelFoot.x,reelFoot.y,48);
    auto roof=box({2419.,679.5,491.5},{62.,42.,2.6});
    auto shoe=box({2416.,673.,372.},{23.,30.,2.6});
    add("reel carrier",Brake,cup+roof+shoe+wing+foot);
    auto shaft=across(2387.,2451.,683.,465.,4.08)+across(2393.,2445.,683.,465.,8.);
    add("exit spindle",Alloy,shaft);
    // Smooth shell on one side, returned cover on the other.
    auto drumEnd=xy(31.95,38.5,27.5)-xy(29.,34.,10.);
    drumEnd+=xy(38.,39.25,15.);
    add("reel cap",Seal,drumEnd);
    auto side=prism(roundCorners({{683.,382.},{729.,382.},{742.,396.},
                        {743.,439.},{730.,469.},{700.,471.},{683.,430.}},8.,4),2381.,7.7)
                    .Transform({{0.,1.,0.},{0.,0.,1.},{1.,0.,0.},{0.,0.,0.}});
    side-=xy(-34.,-29.,14.79);
    side-=across(2384.,2392.,683.,465.,6.);
    add("reel flank",Graphite,side);
    auto shield=stamping(roundCorners({{2384.,376.},{2450.,376.},{2454.,407.},
                         {2454.,446.},{2384.,446.}},5.,5),666.,672.,1.8);
    for(int i=0;i<4;++i)shield+=ovalBox({2419.,665.85,385.+i*5.5},{47.,2.7,2.7},1.);
    add("reel shield",Graphite,shield);
    add("upper reel bolt",Alloy,pin(reelTop,656.55,695.,3.58,7.));
    add("lower reel bolt",Alloy,pin(reelFoot,655.65,696.,5.77,9.));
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
    auto way=sectionPrism(rect(-15.,9.,15.,113.,4.),31.,34.8);
    for(double a:{-1.,1.}){
        way+=box({13.5*a,27.5,60.},{3.,8.5,99.});
        way+=box({11.5*a,23.9,60.},{6.,2.2,99.});
    }
    for(int j=0;j<4;++j)
        way-=cylinderY(3.3,27.,37.,0.,42.+j*13.,36);
    way-=cylinderY(5.6,27.,37.,0.,103.,42);
    way-=cylinderY(5.6,27.,37.,0.,25.,42);
    add("upper runner",Brake,tilt(way));
    auto slide=sectionPrism(rect(-11.5,12.,11.5,39.,2.),25.6,30.4);
    slide-=cylinderY(5.5,20.,35.,0.,25.,42);
    add("upper carriage",Alloy,tilt(slide));
    auto dropArm=roundCorners({{-37.,-14.},{-37.,-4.},{-12.,34.},{-8.,36.},{8.,36.},
                              {12.,34.},{37.,-4.},{37.,-14.},{27.,-14.},{26.,3.},
                              {19.,10.},{-19.,10.},{-26.,3.},{-27.,-14.}},1.94,5);
    auto lead=stamping(dropArm,12.8,21.7,.72);
    lead-=cylinderY(5.6,9.,25.,0.,25.,42);
    lead=tilt(lead);
    lead-=cylinderY(10.2,551.,567.7,highPivot.x,highPivot.y,56);
    lead-=across(2478.,2553.,577.8,1152.6,3.);
    add("guide yoke",Seal,lead);
    add("guide roller",Graphite,across(2481.,2551.,577.8,1152.6,2.46)
                   +across(2490.8,2541.2,577.8,1152.6,5.67));
    add("guide pivot",Alloy,pin(highPivot,567.38,600.,4.82,8.7));
    auto upper=P{2516.,1263.};
    add("runner bolt",Brake,pin(upper,555.15,604.,5.,7.85));
    // The second web guide sits below the shoulder anchorage behind the trim.
    auto loop=stamping(rect(-33.,-16.,33.,19.,5.5),652.5,655.6,.8);
    loop+=ovalBox({0.,640.25,-7.},{61.,3.8,7.},1.15);
    for(double sign:{-1.,1.}){
        loop+=box({sign*30.,646.5,-5.},{5.,14.,15.});
        loop-=cylinderY(4.,650.,661.,sign*15.,10.,36);
        add(sign<0?"middle guide front bolt":"middle guide aft bolt",Alloy,
              pin({middle.x+sign*15.,middle.y+10.},652.,685.,3.22,6.));
    }
    add("middle guide",Graphite,loop.Translate({middle.x,0.,middle.y}));
}

// Seating lands follow the local slope of each skin. The distances
// are picked from sections of these two model pressings. Spacers and
// captive collars stand in for unseen hardware. No thread specification.
void BeltAssembly::supports()const{
    auto spacer=[&](const char* name,P p,double lo,double hi,double r,double bore,
                    double begin=0.,double end=0.){
        auto shell=cylinderY(r,lo,hi,0.,0.,52)-cylinderY(bore,lo-1.,hi+1.,0.,0.,48);
        auto shape=shell.Warp([&](V& v){v.y+=v.z*mix(begin,end,(v.y-lo)/(hi-lo));});
        add(name,Brake,shape.Translate({p.x,0.,p.y}));
    };
    spacer("reel upper land",reelTop,660.27,663.17,7.,4.2,0.,.019);
    spacer("reel upper bush",reelTop,666.54,684.53,8.,4.2,.019,.013);
    spacer("reel lower bush",reelFoot,662.46,682.08,9.5,6.35,.038,.013);
    spacer("heel bush",heel,662.92,677.53,8.1,5.8,.011,.011);
    for(bool aft:{false,true}){
        P seat{middle.x+(aft?15.:-15.),middle.y+10.};
        spacer(aft?"middle aft bush":"middle front bush",seat,659.42,674.82,7.1,3.96,-.106,-.111);
    }
    spacer("runner support",P{2516.,1263.},563.,569.68,9.8,5.65,-drop,-.296);
    spacer("runner bush",P{2516.,1263.},573.,593.44,8.76,5.65,-.296,-.28);
    spacer("runner washer",P{2516.,1263.},555.52,558.32,7.82,5.65,0.,-drop);
    spacer("lower track boss",highPivot,586.67,593.73,10.,5.65,-drop,-.316);
    spacer("guide collar",highPivot,573.45,576.62,7.55,5.42,-drop,-drop);
}

void BeltAssembly::hardware()const{
    // The lower end folds around the eye. A separate shroud covers the
    // fold on both sides. No tensioner, sensing or internal load path.
    P bottom{2472.,376.};
    auto plate=stamping(roundCorners({{2439.,384.},{2439.,370.},{2453.,344.},
                     {2483.,344.},{2505.,370.},{2505.,384.}},4.,6),601.1,610.9);
    plate-=sectionPrism(rect(2445.,364.,2499.,388.,3.),598.,617.);
    plate-=cylinderY(5.9,600.,612.,heel.x,heel.y,48);
    plate-=across(2436.,2510.,606.,bottom.y,3.36);
    add("lower eye",Brake,plate);
    add("end cross pin",Alloy,across(2437.,2507.,606.,bottom.y,2.9)+across(2446.,2498.,606.,bottom.y,5.78));
    auto boot=ovalBox({2472.,602.8,392.},{65.,28.4,32.},7.);
    boot-=ovalBox({2472.,603.,391.},{60.,24.,41.},5.);
    boot-=box({2472.,606.,378.},{77.,13.,16.});
    pair("Belt end",Sill,boot);
    add("heel spacer",Graphite,cylinderY(8.1,611.5,659.46,heel.x,heel.y,44)-
                                  cylinderY(5.9,606.,662.,heel.x,heel.y,44));
    add("heel bolt",Alloy,pin(heel,600.7,694.,5.2,9.));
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
    set.cage();set.guide();set.hardware();set.supports();set.slidingTongue();set.ribbon();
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
    bore({2516.,1263.},586.,5.68);
    if(jamb)bore(highPivot,598.,5.7);
}
} // namespace p2::restraints
