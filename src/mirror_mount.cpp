#include "p2/mirrors.hpp"
#include <algorithm>
#include <cmath>

namespace p2::mirrors {
namespace {
// A loose Pilot mirror shows a wire exit, two pilots, three tapped lugs
// and a release catch. The MY22 removal sheet shows the fasteners through
// a round opening and an oblong one. Their axes are not the skin normal.
// Everything below describes a study, not a measured vehicle interface.
Plane datum(V centre,V direction){
    Plane f{centre,direction};
    f.u=normalize(V{1.,-f.normal.x/f.normal.y,0.});
    f.v=cross(f.u,f.normal);
    return f;
}
Plane hand(Plane f,bool right){
    if(!right)for(auto p:{&f.u,&f.v,&f.origin,&f.normal})*p=mirrorY(*p);
    return f;
}
Plane shaft(){return datum({1667.,859.,947.},{0.,1.,.270});}
struct Access {Plane axis;double radius,reach;};
Access service(bool pair){
    if(pair)return {datum({1640.,752.8,918.1},{-.042,1.,.157}),12.45,7.8};
    return {datum({1694.,755.4,926.35},{-.033,1.,.156}),12.65,0.};
}
Plane grommet(){return datum({1503.,749.15,855.},{.053,1.,-.154});}
bool metal(const std::string& name){return name=="Front door R"||name=="Front door L";}
bool inner(const std::string& name){return name.starts_with("Front door inner pressing ");}
Poly socket(){
    return roundCorners({{-45.7,11.2},{-36.8,17.8},{-25.3,19.7},{36.4,19.7},
                         {45.7,11.8},{42.8,-6.3},{35.2,-18.95},{-34.8,-18.95},{-43.1,-6.3}},4.,5);
}
Poly port(Access cap,double margin){
    double r=cap.radius+margin;
    if(!cap.reach)return ellipse({0,0},{r,r},68);
    return rect(-r,-r-cap.reach,r,r+cap.reach,r-.04,14);
}
Poly key(P c,double r){
    Poly p;
    for(int i=0;i<12;++i)p.push_back(c+polar(i%2?r*.736:r,i*pi/6.));
    return roundCorners(p,.29,4);
}
constexpr P eyes[]={{-12.4,-23.88},{12.4,-23.88}};
constexpr P seats[]={{-27.,7.62},{-27.,-7.62},{27.,7.62}};
constexpr P pilots[]={{-38.,6.1},{38.,5.6}};
constexpr P latch{.2,7.3}, cable{-5.9,-6.55};
} // namespace

Plane seat(bool right){
    Plane f{{1667.,859.,947.},{-.013,.646,.763}};
    f.u=normalize(V{1.,0.,.013/.763});
    f.v=cross(f.u,f.normal);
    return hand(f,right);
}
void slots(const std::string& part,std::vector<Slot>& list){
    bool right=part.ends_with(" R");
    if(metal(part))list.push_back({seat(right),socket()});
    if(inner(part)){
        auto cap=service(true);
        list.push_back({hand(cap.axis,right),port(cap,0.),-14.,14.});
    }
}
void holes(const std::string& part,std::vector<openings::Hole>& list){
    bool right=part.ends_with(" R");
    if(metal(part)){
        auto f=seat(right);
        for(P p:eyes)list.push_back({f.at(p,0.),f.normal,2.19,9.,52});
    }
    if(!inner(part))return;
    auto through=[&](Plane f,double r){
        auto p=hand(f,right);
        list.push_back({p.origin,p.normal,r,16.,72});
    };
    through(service(false).axis,service(false).radius);
    through(grommet(),14.15);
}
namespace {
Bands sleeve(const Loop& path,double r){
    V a{0.,0.,1.};
    Bands result;
    for(size_t i=0;i<path.size();++i){
        V n=normalize(path[std::min(i+1,path.size()-1)]-path[i?i-1:0]);
        V b=normalize(cross(n,a));a=cross(b,n);
        auto& ring=result.emplace_back();
        for(int j=0;j<12;j++){
            P p=polar(r*1.046,j*pi/6.);
            ring.push_back(path[i]+a*p.x+b*p.y);
        }
    }
    return result;
}
}
void mount(std::vector<Piece>& parts){
    auto f=seat(),q=shaft();
    auto put=[&](std::string name,Mat finish,Form solid)->Piece&{
        return parts.emplace_back(Piece{"Mirror "+name,finish,std::move(solid),{},{},{}});
    };
    auto pin=[&](P p,double a,double b,double r){return Pin{q.at(p,a),q.normal,b-a,r};};
    auto large=rect(-111.,-115.,111.,115.);
    auto oval=ellipse({0,0},{54.5,31.1},72);
    // A continuous gasket around a single large pressing aperture.
    auto& pad=put("pad",Seal,Slot{f,oval,.26,2.44});
    pad.subtract={Slot{f,socket(),-4.,6.}};
    for(P p:eyes)pad.subtract.emplace_back(Pin{f.at(p,-1.),f.normal,2.41,3.78});
    // Box return. Its back supports the screw heads, while the curved
    // door skin meets an oblique rim. The drop glass goes behind both.
    auto& plate=put("mounting plate",Graphite,
                    Slot{q,rect(-49.,-18.7,49.,18.7,8.6,7),-27.,26.});
    // A short return below the opening carries the two lower marks on
    // the outer donor. Treating them as eyelets is a modelling assumption.
    plate.join={Slot{f,rect(-28.,-28.,28.,-19.54,2.7,6),-3.64,-.54}};
    plate.intersect={Slot{f,large,-80.,-1.056}};
    plate.subtract={Slot{q,rect(-45.9,-16.96,45.9,16.1,6.7,7),-24.,30.},
                    pin(latch,-32.,-19.,4.24),pin(cable,-32.,-19.,7.22)};
    for(P p:eyes)plate.subtract.emplace_back(Pin{f.at(p,-8.),f.normal,10.,2.16});
    for(P p:seats)plate.subtract.emplace_back(pin(p,-32.,-19.,3.6));
    for(int i=0;i<2;i++){
        auto p=pilots[i];
        if(i)plate.subtract.emplace_back(Slot{q,rect(p.x-4.35,p.y-3.42,p.x+4.35,p.y+3.42,3.4,9),-32.,-19.});
        else plate.subtract.emplace_back(pin(p,-32.,-19.,3.42));
    }

    for(P p:eyes){
        auto axis=f;axis.origin=f.at(p,0.);
        profile::Recipe rivet;
        rivet.turn({{1.04,-4.96},{2.4,-4.96},{2.99,-4.41},{2.99,-3.84},{1.955,-3.84},
                    {1.955,.16},{3.35,.16},{3.35,.55},{2.96,.91},{1.31,1.07},{1.04,.79}},52);
        put(p.x<0?"front retainer":"rear retainer",Alloy,Machined{axis,rivet});
    }
    // The end of each metal spigot is blind. The screw stops before
    // its bottom, even on the shortest upper lug. No helical threads.
    auto flange=socket();
    for(auto& p:flange)p*=.955;
    auto& core=put("cast carrier",Alloy,Slot{f,flange,-2.14,2.85});
    core.subtract={pin(latch,-45.,32.,4.02),pin(cable,-45.,32.,6.12)};
    for(auto p:seats){
        core.join.emplace_back(pin(p,-23.72,19.,5.95));
        core.subtract.emplace_back(pin(p,-28.,-11.47,3.09));
    }
    for(auto p:pilots){
        auto pose=q;pose.origin=q.at(p,0.);
        profile::Recipe loc;
        loc.turn({{0.,-35.65},{1.8,-35.65},{2.94,-33.46},{2.94,-10.},
                  {3.76,-8.7},{3.76,19.},{0.,19.}},48);
        core.join.emplace_back(Machined{pose,loc});
    }
    core.intersect={Slot{f,large,-68.,2.38}};
    for(int i=0;i<3;i++){
        auto pose=q;pose.origin=q.at(seats[i],0.);
        profile::Recipe screw;
        screw.turn({{0.,-32.4},{4.55,-32.4},{5.05,-31.9},{5.05,-29.2},{6.36,-28.43},
                    {6.36,-27.26},{2.91,-27.26},{2.91,-14.14},{2.38,-13.47},{0.,-13.47}},60);
        screw.cut.push_back({profile::Feature::Extrusion,key({},2.8),{},-34.,-29.45});
        put(i==0?"front upper screw":i==1?"front lower screw":"rear screw",Graphite,Machined{pose,screw});
    }

    auto pose=q;pose.origin=q.at(latch,0.);
    profile::Recipe catchPin;
    catchPin.turn({{0.,-39.2},{1.4,-39.2},{3.43,-35.2},{4.9,-27.56},{3.5,-27.56},
                  {3.5,-23.64},{5.52,-23.64},{5.52,-21.3},{3.61,-20.42},
                  {3.61,-5.71},{0.,-5.71}},52);
    catchPin.cut.push_back({profile::Feature::Extrusion,rect(-.88,-7.,.88,7.),{},-41.,-24.9});
    put("spring catch",PlaqueWhite,Machined{pose,catchPin});

    for(bool pair:{true,false}){
        auto c=service(pair);
        profile::Recipe blank;
        blank.extrude(port(c,2.7),-4.45,-2.95);
        blank.extrude(port(c,-.41),-3.28,3.67);
        blank.cut.push_back({profile::Feature::Extrusion,port(c,-1.97),{},-2.74,6.71});
        put(pair?"paired access plug":"round access plug",Seal,Machined{c.axis,blank});
    }
    auto g=grommet();
    profile::Recipe boot;
    boot.turn({{4.84,-10.4},{7.4,-10.4},{8.46,-6.4},{15.7,-3.67},{16.6,-2.89},{16.6,-1.31},
               {13.64,-1.31},{13.64,5.73},{15.22,5.73},{14.6,6.97},{8.7,9.2},{4.84,9.2}},76);
    put("loom grommet",Seal,Machined{g,boot});
    auto wire=[&](double s){return q.at(cable,s);};
    auto out=[&](double s){return g.at({},s);};
    // Keep the cable ahead of the leading glass guide. It continues
    // through the panel before turning down towards the service cover.
    auto loom=sleeve({wire(3.),wire(-6.),wire(-16.),wire(-28.),wire(-37.),
                      {1658.,819.,922.},{1651.,815.,905.},{1635.,810.,898.},
                      {1593.,806.,895.},{1552.,803.,890.},
                      {1516.,801.,882.},{1506.,785.,858.},out(24.),out(11.),out(-9.),out(-20.),
                      {1508.,719.,850.},{1524.,713.,840.},{1554.,712.,835.},{1573.,712.,834.}},4.3);
    put("door loom",Seal,loom);
    // Only the socket mouths are represented. Population varies on
    // donors. The rows are not a pinout or an electrical specification.
    put("main lead",Seal,sleeve({{1573.4,710.64,834.},{1578.,710.64,834.},{1587.,709.,834.},
        {1596.,709.,834.},{1609.,709.,834.},{1616.,709.,834.}},2.75));
    put("camera lead",Seal,sleeve({{1573.4,715.12,834.},{1578.,715.12,834.},{1587.,717.,836.},
        {1594.,721.,849.},{1601.,726.,855.},{1609.,726.,856.},{1615.8,726.,856.}},1.42));
    Plane terminal{{1627.,709.,834.},{1.,0.,0.}};
    terminal.u={0.,-1.,0.};
    terminal.v={0.,0.,1.};
    profile::Recipe main;
    main.extrude(rect(-5.42,-13.62,5.42,13.62,.53,4),-8.7,14.88);
    main.extrude(rect(-5.88,-14.07,5.88,14.07,.83,4),-.72,1.17);
    main.extrude(rect(-4.55,-11.9,4.55,11.9,.48,3),-10.77,-7.52);
    main.extrude(rect(-8.45,-6.,-4.8,6.,.68,3),-6.,6.42);
    main.cut.push_back({profile::Feature::Extrusion,rect(-7.19,-4.35,-5.78,4.35),{},-7.,8.});
    for(int bank:{-1,1})for(int k=0;k<10;++k){
        double z=(k-4.5)*2.465+bank*.531;
        double centre=bank*1.87+.96;
        main.cut.push_back({profile::Feature::Extrusion,rect(centre-.67,z-.85,centre+.67,z+.85),
                            {},8.75,17.});
        main.cut.push_back({profile::Feature::Extrusion,rect(centre-2.08,z-.75,centre-1.13,z+.75),
                            {},12.72,17.});
    }
    put("loom connector",Graphite,Machined{terminal,main});
    terminal.origin={1629.,726.,856.};
    profile::Recipe socketBody;
    socketBody.turn({{0.,-11.},{3.53,-11.},{3.53,-6.86},{4.15,-6.3},{4.15,6.44},
                     {4.86,7.},{4.86,14.7},{4.58,15.},{0.,15.}},60);
    socketBody.extrude(rect(-5.52,-5.9,5.52,5.9,1.7,6),-6.54,8.42);
    socketBody.extrude(rect(-4.,5.,4.,7.32,.5,3),-3.,3.4);
    socketBody.bore(profile::axis(3.96,5.04,17.),{},60);
    put("camera connector",Black,Machined{terminal,socketBody});
    profile::Recipe corePin;
    corePin.turn(profile::axis(2.53,5.32,13.6),52);
    for(double u:{-.932,.932})for(double v:{-.932,.932})corePin.bore(profile::axis(.54,7.,15.),{u,v},24);
    put("camera insert",Graphite,Machined{terminal,corePin});
    profile::Recipe clip;
    clip.extrude(rect(-6.,-6.55,6.,6.55,1.9,5),3.74,5.99);
    clip.cut.push_back({profile::Feature::Extrusion,rect(-5.78,-6.16,5.78,6.16,1.77,5),{},2.,8.});
    clip.extrude(rect(-3.,6.37,3.,7.8,.44,4),3.73,5.92);
    put("camera lock",Washer,Machined{terminal,clip});
    profile::Recipe crimp;
    crimp.turn({{1.72,-12.96},{3.18,-12.96},{3.18,-11.23},{1.72,-11.23}},40);
    put("camera ferrule",Chrome,Machined{terminal,crimp});
}
} // namespace p2::mirrors
