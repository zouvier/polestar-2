#include "steering_column.hpp"
#include "cockpit_frame.hpp"
#include "p2/scuttle.hpp"
#include <cmath>
#include <stdexcept>
#include <utility>

namespace p2::column {
namespace {
using Frame=manifold::mat3x4;
using std::string;
using Parts=std::vector<Piece>;
constexpr V X{1.,0.,0.},Y{0.,1.,0.},Z{0.,0.,1.};
constexpr auto basis="LHD column photo study. Axes, sockets, support and clearances inferred. Static only";

// The two external axes are those of the installed 32373205 study
// and the steering wheel in interior.cpp. Intermediate centres are
// packaging estimates. Nothing here describes a range of movement.
constexpr V wheel=wheelCentre;
constexpr double reach=582.;
const V pinion=normalize(V{.024,-.25,1.});
const V upper{std::cos(rakeDegrees*deg),0.,std::sin(rakeDegrees*deg)};
const V lowJoint=V{1056.,-210.,311.}+182.*pinion;
const V highJoint=wheel-reach*upper;
const V pivot=instrument::point(highJoint);
const V middle=normalize(pivot-lowJoint);
const double span=length(pivot-lowJoint);
const V sheet=normalize(V{1.,.024,.135});
const V wall=lowJoint+middle*(1172.2-lowJoint.x)/middle.x;
const Frame steering{-Y,upper,cross(-Y,upper),highJoint};
constexpr Frame vehicle{X,Y,Z,V(0.)};
constexpr double shoes[]{1300.,1437.};
constexpr double ear(double x){return x==shoes[0]?56.:88.5;}
constexpr double hookX=1372.,lowerZ=671.8,upperZ=725.3,hookOffset=48.65;

Frame about(V at,V direction,V reference){
    V side=normalize(cross(direction,reference));
    return {side,direction,cross(side,direction),at};
}
Piece& make(Parts& parts,string label,Mat finish,const Frame& frame){
    return parts.emplace_back(Piece{"Column "+label,finish,frame,{},{},{}});
}
void turn(Parts& parts,const string& label,Mat finish,const Frame& f,Poly p,int samples=64){
    make(parts,label,finish,f).y.turn(std::move(p),samples);
}
void cutOut(profile::Recipe& r,Poly p,double a,double b){
    r.cut.push_back({profile::Feature::Extrusion,std::move(p),{},a,b});
}

Poly hex(double radius,P c={}){
    Poly loop;
    for(int i=0;i<6;i++)loop.push_back(c+polar(radius,i*pi/3.));
    return loop;
}

// In each fork frame Y runs away from its cross. X is the common
// centreline of the two bearing cups. The concave throat stays open.
void fork(Piece& part){
    part.y.extrude(rect(-18.95,-9.5,18.95,9.5,5.7,7),23.1,30.5);
    part.y.turn({{0.,25.65},{8.96,25.65},{12.,30.1},{12.,34.2},
                 {11.2,36.5},{0.,36.5}},60);
    Poly cheek{{-29.1,-7.2},{-25.6,-9.1},{-17.4,-8.6},{-8.3,-9.1}};
    for(int i=0;i<=20;++i)cheek.push_back(polar(9.65,pi*(i/20.-.5)));
    cheek.insert(cheek.end(),{{-8.3,9.1},{-17.4,8.6},{-25.6,9.1},{-29.1,7.2}});
    for(double s:{-1.,1.}){
        double c=s*15.25;
        part.x.extrude(cheek,c-3.67,c+3.67);
    }
    part.x.bore(profile::axis(6.95,-23.,23.),{},48);
}

// Opposed journals on one cruciform. A separate, blind-ended cup
// passes through each of the four fork bores.
void universal(Parts& parts,bool bottom){
    string tag=bottom?"lower ":"upper ";
    V a=bottom?-pinion:-middle,b=bottom?middle:instrument::direction(upper);
    V p=bottom?lowJoint:pivot;
    V i=normalize(cross(a,b)),j=normalize(cross(b,i));
    Frame first{i,a,cross(i,a),p},second{j,b,cross(j,b),p};
    auto& crosspiece=make(parts,tag+"cross",Brake,{i,j,cross(i,j),p});
    Poly journal{{0.,-18.54},{4.43,-18.54},{4.85,-17.93},{4.85,-10.9},
                 {5.8,-10.5},{5.8,-9.1},{6.35,-8.1},{6.35,8.1},{5.8,9.1},
                 {5.8,10.5},{4.85,10.9},{4.85,17.93},{4.43,18.54},{0.,18.54}};
    crosspiece.y.turn(journal,48);
    crosspiece.x.turn(journal,48);
    for(int k=0;k<2;++k){
        V t=k?j:i;
        for(double s:{-1.,1.}){
            string end=k?"output ":"input ";
            turn(parts,tag+end+(s<0?"cup A":"cup B"),Chrome,about(p,t*s,k?i:j),
                 {{5.31,11.25},{6.44,11.25},{6.62,11.6},{6.62,18.96},
                  {7.58,19.31},{7.58,19.91},{7.1,20.32},{5.4,20.32},
                  {5.03,19.98},{0.,19.98},{0.,19.07},{5.31,19.07}},48);
        }
    }
    auto& start=make(parts,tag+"input fork",Graphite,first);
    fork(start);
    if(bottom){
        // Socket stepped around the retained stub. The transverse screw
        // straddles a real split without notching the existing stub.
        start.y.turn({{0.,34.},{11.6,34.},{12.6,37.},{12.6,50.},
                      {13.15,51.},{13.15,53.6},{9.6,53.6},{9.6,71.1},{0.,71.1}},64);
        auto& socket=make(parts,"rack coupling",Brake,first);
        socket.y.turn({{0.,54.2},{12.8,54.2},{13.7,55.1},{13.7,58.},
                       {12.6,59.},{12.6,84.},{13.,86.},{14.,87.},
                       {14.,118.2},{13.1,120.6},{0.,120.6}},64);
        socket.y.bore(profile::axis(10.05,52.,71.7),{},64);
        socket.x.extrude(rect(-116.8,5.,-96.4,19.24,4.2,7),-13.7,13.7);
        socket.y.bore({{0.,92.2},{8.55,92.2},{8.55,112.3},{10.63,113.},
                      {10.63,123.},{0.,123.}}, {},64);
        cutOut(socket.z,rect(-.86,-123.,.86,-94.),0.,22.);
        socket.x.bore(profile::axis(3.25,-21.,21.),{-105.,13.12},40);
        turn(parts,"rack wiper",Seal,first,
             {{10.58,122.15},{11.93,122.15},{12.86,124.65},{15.35,125.35},
              {17.82,123.7},{21.5,123.7},{22.7,124.4},{24.67,126.95},
              {24.67,127.5},{10.58,127.5}});
        auto& lock=make(parts,"input clamp screw",Chrome,first);
        lock.x.pin(2.84,-20.,14.25,{-105.,13.12},36);
        lock.x.pin(5.3,14.12,15.2,{-105.,13.12},40);
        lock.x.extrude(hex(4.94,{-105.,13.12}),15.,18.86);
        auto& nut=make(parts,"input clamp nut",Brake,first);
        nut.x.extrude(hex(5.45,{-105.,13.12}),-19.24,-14.18);
        nut.x.bore(profile::axis(3.18,-21.,-13.),{-105.,13.12},36);
    }else{
        start.y.bore(profile::axis(8.25,24.4,40.),{},48);
    }
    auto& end=make(parts,tag+"output fork",Graphite,second);
    fork(end);
    end.y.bore(profile::axis(8.25,24.4,40.),{},48);
}

// Two opposing flats allow the inner member to enter a shaped socket.
// The stock photo shows the change in section, not the engagement length.
void intermediate(Parts& parts){
    const Frame f=about(lowJoint,middle,pinion);
    auto& sleeve=make(parts,"sliding sleeve",Brake,f);
    sleeve.y.turn({{0.,25.1},{7.3,25.1},{7.82,25.6},{7.82,37.1},
                   {10.1,37.1},{10.9,39.},{10.9,61.},{13.77,67.},{13.77,131.},
                   {14.21,132.5},{14.21,136.},{13.66,136.8},{0.,136.8}},64);
    auto key=[](double r,double h){
        Poly loop;
        double t=std::asin(h/r);
        for(int i=0;i<2;++i)for(int k=0;k<=20;++k)
            loop.push_back(polar(r,i*pi+t*(k/10.-1.)));
        return loop;
    };
    cutOut(sleeve.y,key(10.38,8.95),73.,139.);
    for(double s:{-1.,1.})
        cutOut(sleeve.z,rect(-2.16,-121.4,2.16,-71.7,2.06,7),s*14.2-1.8,s*14.2+1.8);
    auto& shaft=make(parts,"intermediate shaft",Chrome,f);
    // End the two flats beyond the sliding sleeve, below the round
    // diaphragm seat. The higher wheel lengthens only the circular land.
    double land=length(wall-lowJoint)+27.;
    if(land<150.||land>span-50.)throw std::logic_error("Column seal land");
    shaft.y.extrude(key(9.9,8.46),80.,land);
    shaft.y.turn({{0.,land-4.6},{7.72,land-4.6},{9.68,land+.22},
                  {9.68,span-37.2},{7.82,span-37.2},{7.82,span-25.1},
                  {0.,span-25.1}},56);
    auto& scraper=make(parts,"sleeve wiper",Seal,f);
    scraper.y.turn({{0.,137.2},{13.53,137.2},{13.53,139.2},
                    {12.44,140.2},{11.4,140.2},{10.96,141.4},{0.,141.4}},64);
    cutOut(scraper.y,key(10.32,8.88),136.,142.);
    turn(parts,"sleeve band",Graphite,f,{{14.15,126.3},{15.1,126.3},
         {15.1,127.2},{14.88,127.5},{14.88,129.85},{14.15,129.85}});
}


// Black reach tube inside the ribbed alloy guide. Retain the void
// between each bearing and the end of the adjoining sleeve.
void jacket(Parts& parts){
    const auto& f=steering;
    turn(parts,"wheel shaft",Chrome,f,{{0.,25.08},{7.84,25.08},{7.84,37.21},
         {9.3,37.21},{9.94,39.},{9.94,74.},{9.36,75.},{9.36,443.},
         {10.2,447.},{10.2,475.},{9.98,476.},{9.98,518.},{10.17,522.},
         {10.17,551.},{9.37,552.},{0.,552.}});
    auto& tube=make(parts,"guide tube",Alloy,f);
    tube.y.turn({{15.5,52.},{20.24,52.},{20.65,53.2},
         {20.65,252.},{19.51,255.},{19.51,269.},{18.71,270.},{15.5,270.}},64);
    // A tab projects through the slot in the dismantled LHD column.
    // Its two locating tangs are a static interpretation.
    for(double t:{179.,214.})
        tube.z.bore(profile::axis(2.82,-24.,-14.),{0.,-t},32);
    auto& stop=make(parts,"guide stop",Graphite,f);
    stop.x.extrude(roundCorners({{-166.,-21.1},{-224.,-21.1},{-224.,-29.4},
         {-189.,-29.4},{-189.,-37.2},{-168.,-37.2},{-166.,-35.2}},1.95,5),-3.94,3.94);
    stop.x.bore(profile::axis(3.25,-6.,6.),{-178.,-32.35},40);
    for(double t:{179.,214.})
        stop.z.pin(2.34,-22.5,-16.2,{0.,-t},36);
    turn(parts,"reach tube",Graphite,f,{{12.65,214.},{14.72,214.},{14.72,270.7},
         {20.7,270.7},{22.13,273.},{22.13,446.8},{22.7,447.5},{22.7,464.},
         {21.4,466.2},{16.9,466.2},{16.9,451.2},{12.65,451.2}});
    turn(parts,"front bearing",Brake,f,{{10.43,53.1},{15.,53.1},{15.,67.2},{10.43,67.2}});
    turn(parts,"front bearing shield",Black,f,{{10.31,49.6},{17.91,49.6},
         {18.15,50.1},{18.15,51.48},{14.93,51.48},{14.93,52.62},{10.31,52.62}});
    turn(parts,"rear bearing",Brake,f,{{10.64,451.8},{16.42,451.8},
         {16.42,466.5},{18.27,467.03},{18.27,468.35},{10.64,468.35}});
    turn(parts,"rear dust ring",Seal,f,{{10.63,468.9},{18.35,468.9},{19.85,467.2},
         {22.37,467.2},{22.37,470.3},{19.58,471.4},{10.63,471.4}});
    turn(parts,"guide end ring",Seal,f,{{22.57,288.55},{25.22,288.55},{25.22,290.},
         {24.,290.65},{24.,293.2},{23.34,294.},{22.57,294.}});
    auto& casework=make(parts,"slotted jacket",Alloy,f);
    // Fluted sides, longitudinal reveal and short heel at the wheel end.
    Poly shape{{-19.,27.},{19.,27.},{22.,24.8},{27.,24.8},{32.7,20.},
               {32.7,-16.},{29.,-21.},{21.,-21.},{16.5,-26.8},
               {8.,-26.8},{7.,-28.4},{-7.,-28.4},{-8.,-26.8},{-16.5,-26.8},
               {-21.,-21.},{-29.,-21.},{-32.7,-16.},{-32.7,20.},{-27.,24.8},{-22.,24.8}};
    casework.y.extrude(roundCorners(shape,1.42,4),52.1,288.);
    casework.y.bore({{0.,50.},{21.2,50.},{21.2,264.},{22.94,267.},
                     {22.94,290.},{0.,290.}}, {},80);
    cutOut(casework.z,rect(-4.65,-239.,4.65,-82.,4.43,7),-32.,-17.);
    casework.x.bore(profile::axis(6.14,16.,38.),{-253.,-10.},48);
    for(double s:{-1.,1.}){
        cutOut(casework.x,rect(-275.,7.,-60.,12.8,2.64,5),s*31.-2.,s*31.+2.);
        for(double p:{75.,130.})
            casework.x.bore(profile::axis(4.76,s*29.-7.,s*29.+7.),{-p,0.},44);
    }
    V q=V{hookX,wheel.y,lowerZ}-highJoint;
    P stake{-dot(q,upper),dot(q,f[2])};
    casework.x.pin(5.32,-46.,-24.5,stake,40);
    casework.x.pin(3.49,-52.,-44.,stake,40);
    casework.x.pin(5.48,-53.51,-51.3,stake,40);
}

// Broad tabs under the existing instrument shelf. The through bores
// coincide in both directions and the transverse pins stop at the jacket.
void support(Parts& parts){
    for(double sign:{-1.,1.}){
        string side=sign<0?"left ":"right ";
        double y=wheel.y+sign*35.6;
        auto& cheek=make(parts,side+"hanger",Graphite,vehicle);
        Poly skin{{1287.,737.5},{1385.,737.5},{1382.,698.},{1378.,683.},
                  {1369.,681.},{1338.,661.},{1304.,650.},{1293.,656.},
                  {1290.,666.}};
        cheek.y.extrude(roundCorners(skin,4.7,5),y-2.08,y+2.08);
        cutOut(cheek.y,roundCorners({{1298.,723.},{1368.,723.},{1363.,708.},
                  {1311.,683.},{1299.,693.}},6.8,7),y-4.,y+4.);
        // In plan, the aft ear steps out to clear the large shroud.
        Poly feet{{1285.,33.55},{1285.,74.},{1318.,74.},{1318.,50.},
                  {1354.,50.},{1381.,91.},{1420.,91.},{1420.,106.},
                  {1462.,106.},{1462.,70.3},{1397.,70.3},{1382.,47.2},
                  {1382.,33.55}};
        for(auto& v:feet)v.y=-wheel.y-sign*v.y;
        cheek.z.extrude(roundCorners(feet,4.6,6),735.6,739.5);
        // Downturned return at the outside of each rear foot.
        double lip=wheel.y+sign*104.13;
        cheek.z.extrude(rect(1425.8,-lip-1.78,1456.1,-lip+1.78,1.65,6),727.4,738.1);
        if(sign>0){
            cheek.y.pin(5.3,y, wheel.y+46.,{hookX,upperZ},40);
            cheek.y.pin(3.49,wheel.y+44.,wheel.y+52.,{hookX,upperZ},40);
            cheek.y.pin(5.48,wheel.y+51.3,wheel.y+53.51,{hookX,upperZ},40);
        }
        for(double t:{75.,130.}){
            auto p=highJoint+upper*t;
            cheek.y.bore(profile::axis(4.78,y-4.,y+4.),{p.x,p.z},44);
        }
        for(double x:shoes)
            cheek.z.bore(profile::axis(5.,731.,742.),{x,-wheel.y-sign*ear(x)},44);

        int i=0;
        for(double t:{75.,130.}){
            auto p=highJoint+upper*t;
            turn(parts,side+(i++?"rear pivot":"front pivot"),Chrome,
                 about(p,sign*Y,Z),{{0.,22.72},{3.71,22.72},{4.14,23.32},
                 {4.14,38.06},{7.2,38.06},{7.2,39.21},{6.07,39.7},
                 {6.07,42.41},{5.3,43.1},{3.,43.1},{3.,41.7},{0.,41.7}},44);
        }
        i=0;
        for(double x:shoes){
            string key=side+(i++?"rear ":"front ");
            auto frame=about({x,wheel.y+sign*ear(x),0.},Z,Y);
            auto& pin=make(parts,key+"shelf screw",Graphite,frame);
            pin.y.turn({{0.,730.21},{5.89,730.21},{6.5,730.91},{6.5,733.7},
                        {8.22,733.7},{8.22,735.18},{4.19,735.18},
                        {4.19,755.5},{3.48,756.3},{0.,756.3}},44);
            cutOut(pin.y,hex(3.86),728.,733.);
            auto& seat=make(parts,key+"shelf nut",Brake,frame);
            seat.y.pin(8.9,749.4,750.68,{},48);
            seat.y.extrude(hex(7.5),750.32,755.08);
            seat.y.bore(profile::axis(4.61,748.7,756.),{},44);
        }
    }
}

// The loose column has a small hand lever at one side.
// Only the visible shapes are represented. No active locking mechanism.
void handle(Parts& parts){
    P pivot{-253.,-10.};
    auto& bush=make(parts,"lever support",Brake,steering);
    bush.x.pin(5.63,21.12,34.5,pivot,48);
    bush.x.pin(7.54,33.13,34.69,pivot,48);
    bush.x.bore(profile::axis(3.83,18.,38.),pivot,48);
    // Stay inside the existing tilted sleeve until past its dash collar.
    auto& blade=make(parts,"lever arm",Graphite,steering);
    blade.x.extrude(roundCorners({{-244.,-7.},{-249.,-2.6},{-259.,-4.},
        {-268.,-13.},{-314.,-22.},{-330.,-45.},{-340.,-51.},{-357.,-51.},
        {-357.,-57.},{-332.,-57.},{-310.,-30.},{-264.,-21.},
        {-246.,-18.}},3.8,6),35.2,39.45);
    blade.x.bore(profile::axis(3.9,33.,41.),pivot,36);
    auto& lock=make(parts,"lever pivot",Alloy,steering);
    lock.x.pin(3.46,21.74,40.6,pivot,40);
    lock.x.pin(6.2,39.95,42.91,pivot,40);
    cutOut(lock.x,hex(2.26,pivot),41.,45.);
    auto& grip=make(parts,"adjuster grip",Sill,steering);
    grip.x.extrude(roundCorners({{-337.,-46.},{-361.,-46.},{-383.,-57.},
          {-419.,-57.},{-427.,-55.},{-434.,-58.},{-435.,-66.},
          {-426.,-73.},{-410.,-70.},{-380.,-70.},{-358.,-60.5},
          {-337.,-60.5}},4.15,7),26.7,44.4);
    cutOut(grip.x,{{-332.,-48.3},{-359.,-50.},{-359.,-58.},{-332.,-58.}},34.71,39.96);
    // Open underside with ribs, leaving a separate socket for the arm.
    for(auto [lo,hi]:std::array<P,3>{{{386.,399.},{401.,414.},{416.,429.}}})
        cutOut(grip.z,rect(29.15,-hi,41.95,-lo,2.,5),-76.,-60.6);
}


} // namespace

// One oblique passage through the existing double-surfaced scuttle.
// Shared cylindrical tool with openings::holes in both representations.
openings::Hole passage(){return {wall,sheet,33.1,21.,96};}
Solid ledgeHoles(){
    std::vector<Solid> holes;
    for(double x:shoes)for(double s:{-1.,1.})
        holes.push_back(Solid::Cylinder(23.,5.,5.,{44}).Translate({x,wheel.y+s*ear(x),730.}));
    return unite(holes);
}
Solid leverSlot(){
    return prism(rect(305.-reach,-41.,335.-reach,-33.5,1.8,6),-61.,35.);
}
Solid hubSocket(){
    return Solid::Cylinder(87.,10.75,10.75,{64}).Rotate(0.,90.,0.).Translate({-112.,0.,0.});
}

std::vector<Piece> fittings(){
    Parts parts;
    parts.reserve(64);
    universal(parts,true);
    universal(parts,false);
    intermediate(parts);
    // The shaft between the two crosses is re-solved in vehicle space.
    // The shoes, spring and jacket use the instrument panel frame.
    size_t mounted=parts.size();
    jacket(parts);
    support(parts);
    handle(parts);
    for(size_t i=mounted;i<parts.size();++i){
        Frame& frame=parts[i].frame;
        for(int k=0;k<3;++k)frame[k]=instrument::direction(frame[k]);
        frame[3]=instrument::point(frame[3]);
    }
    return parts;
}

// The opening edge climbs a pressed return. Rather than a flat washer,
// project each flange onto its own face of the installed panel. Leave a
// small relief all around the sheet. This follows the reconstructed host.
std::vector<Patch> gasket(){
    const auto panel=scuttle::pressings().front();
    if(panel.name!="Front bulkhead")throw std::logic_error("Column flange datum");
    const V u=normalize(cross(sheet,Z)),v=cross(u,sheet);
    auto land=[&](V p,int side){
        const auto& patch=panel.faces.at(side);
        double a=7.,b=19.;
        for(int k=0;k<9;++k){
            V q=patch.at(a,b),e=p-q;
            if(length(cross(e,sheet))<1.e-7)return dot(q-p,sheet);
            V da=(patch.at(a+.001,b)-q)*1000.,db=(patch.at(a,b+.001)-q)*1000.;
            double det=dot(cross(da,db),sheet);
            if(std::abs(det)<.001)break;
            a+=dot(cross(e,db),sheet)/det;
            b+=dot(cross(da,e),sheet)/det;
            if(a<0.||a+.001>patch.spansU()||b<0.||b+.001>patch.spansV())break;
        }
        throw std::logic_error("Lost column flange registration");
    };
    constexpr int n=40;
    double scale=3./(2.+std::cos(2.*pi/n));
    auto rim=[&](double r,double h,int side=-1){
        Loop row;
        for(int k=0;k<n;++k){
            P t=polar(r,2.*pi*k/n);
            V ray=u*t.x+v*t.y;
            double d=h+(side<0?0.:land(wall+ray,side));
            row.push_back(wall+ray*scale+sheet*d);
        }
        return row;
    };
    auto throat=rim(26.2,0.);
    auto waist=rim(32.53,1.,0);
    Bands front{throat,rim(26.2,-4.),rim(26.2,-6.),rim(27.15,-6.3),
                rim(29.,-6.3),rim(32.,-4.,0),rim(37.,-3.4,0),rim(39.,-2.7,0),
                rim(39.,-1.2,0),rim(38.,-.67,0),rim(35.,-.67,0),rim(32.53,-.67,0),
                rim(32.53,.02,0),waist};
    Bands rear{waist,rim(32.53,-.03,1),rim(32.53,.67,1),rim(35.,.67,1),
               rim(38.,.67,1),rim(39.,1.2,1),rim(39.,2.7,1),rim(36.5,3.4,1),
               rim(31.6,7.3),rim(30.,7.3),rim(27.,7.3),rim(26.2,7.1),
               rim(26.2,4.),throat};
    return rolledBand(gasketName,{front,rear});
}

// The diaphragm turns from the panel normal to the shaft centreline.
// Matched inside and outside rings leave the shaft passage open at both ends.
std::vector<Patch> bellows(){
    constexpr int count=32;
    const double scale=3./(2.+std::cos(2.*pi/count));
    Bands skin,lining;
    for(P v:Poly{{7.82,31.4},{8.42,31.4},{10.,31.4},{10.4,30.5},
                  {11.3,29.5},{15.1,26.7},{17.1,24.3},{19.,23.7},
                  {21.6,26.4},{23.8,26.4},{25.3,23.7},{27.6,20.5},
                  {29.3,19.8},{31.2,21.5},{32.7,21.5},{34.4,18.2},
                  {38.2,13.5},{40.2,12.58},{41.1,12.55},{42.,13.02},
                  {44.4,13.02},{45.1,12.39},{46.5,12.39}}){
        double a=v.x,t=clamp((a-10.5)/33.);
        V n=normalize(sheet*(1.-t)+middle*t);
        V c=wall+(sheet+(middle-sheet)*clamp((a-9.)*1.27/a))*a;
        V d=normalize(cross(n,Z)),u=cross(d,n);
        auto ring=[&](double r){
            Loop loop;
            for(int j=0;j<count;++j){
                P p=polar(r*scale,2.*pi*j/count);
                loop.push_back(c+d*p.x+u*p.y);
            }
            return loop;
        };
        skin.push_back(ring(v.y));
        lining.push_back(ring(v.y-2.1));
    }
    std::reverse(lining.begin(),lining.end());
    auto lip=[](const Loop& a,const Loop& b){
        Bands edge{a,{}, {},b};
        for(size_t i=0;i<a.size();++i){
            edge[1].push_back((2.*a[i]+b[i])/3.);
            edge[2].push_back((a[i]+2.*b[i])/3.);
        }
        return edge;
    };
    return rolledBand(sealName,{skin,lip(skin.back(),lining.front()),lining,lip(lining.back(),skin.front())});
}

// The small inboard spring on the loose mounting bracket is visible
// from both sides. Open hooks on separate shoulders, no load or travel.
Bands wire(){
    V anchor{hookX,wheel.y+hookOffset,lowerZ};
    constexpr double lead=12.5,radius=6.42,pitch=(upperZ-lowerZ-2.*lead)/8.;
    Loop hook;
    for(int i=0;i<=15;i++){
        P p=polar(5.48,(35.-16.*i)*deg);
        hook.push_back({p.x,0.,p.y});
    }
    hook.insert(hook.end(),{{-4.14,0.,4.1},{-2.31,0.,6.03},{-2.75,-.91,8.},
                            {-4.05,-3.47,9.67},{-4.,-5.37,11.63}});
    Loop path=hook;
    for(int i=0;i<=128;++i){
        double t=i/16.;
        P p=polar(radius,2.*pi*t-.5*pi);
        path.push_back({p.x,p.y,lead+t*pitch});
    }
    for(auto it=hook.rbegin();it!=hook.rend();++it)
        path.push_back({-it->x,it->y,upperZ-lowerZ-it->z});
    // Transport the frame between adjacent rings. The clamped ends
    // give the same planar caps in both the CAD and mesh exporters.
    Bands net;
    V d=Y;
    for(size_t i=0;i<path.size();++i){
        V tangent=normalize(path[std::min(i+1,path.size()-1)]-path[i?i-1:0]);
        V b=normalize(cross(tangent,d));
        d=cross(b,tangent);
        Loop& ring=net.emplace_back();
        for(int k=0;k<8;++k){
            auto p=polar(1.215,pi*.25*k);
            ring.push_back(instrument::point(anchor+path[i]+p.x*d+p.y*b));
        }
    }
    return net;
}

void add(Model& m){
    for(const auto& q:fittings()){
        Solid s=profile::fromAxes(q.x,q.y,q.z,q.label).Simplify(.003).Transform(q.frame);
        m.add("Cockpit",q.label,q.finish,checked(s,q.label),Print::Skip,basis);
    }
    m.add("Cockpit",wireName,Chrome,sampleCapped(wire(),3,4),Print::Skip,basis);
    m.add("Cockpit",gasketName,Seal,adaptiveBand(gasket(),.034),Print::Skip,basis);
    m.add("Cockpit",sealName,Seal,adaptiveBand(bellows(),.045),Print::Skip,basis);
}
} // namespace p2::column
