#include "p2/rolling.hpp"
#include "p2/wheel.hpp"

namespace p2::rolling {
namespace {
Poly spin(Poly p,double a){
    for(auto& v:p)v=polar(length(v),std::atan2(v.y,v.x)+a);
    return p;
}
Poly shifted(Poly p,P offset){
    for(auto& v:p)v+=offset;
    return p;
}
} // namespace
using profile::axis;
Solid drill(const Solid& wheel,double et){
    return checked(wheel-profile::collect(rimHoles().cut).Translate({0.,et,0.}),"Wheel openings");
}

// Center locations estimated by scaling the left replacement part drawing
// against the outer diameter. The five internal rows follow the callout
// 36+36+24+12+24. There are only 48 holes in each friction face.
// The right and left views taken from outside are oppositely handed.
Poly studPattern(bool pillar){
    Poly p;
    if(pillar){
        auto row=[&](double radius,double angle,int count){
            for(int i=0;i<count;i++)p.push_back(polar(radius,angle*deg+2*pi*i/count));
        };
        row(181.,5.,36);row(172.4,0.,36);
        row(147.,4.2,12);row(147.,-4.2,12);
        row(150.,15.5,12);row(127.,10.,12);row(127.,20.,12);
    }else{
        for(int i=0;i<4;i++)for(auto [angle,r]:Poly{{4.5,165.5},{12.5,152},{22,138.5},
                {30,125},{33.3,174.5},{41.7,161},{50,147.5},{58.4,134},
                {66,170},{72.7,156.5},{80.2,143},{88,129.5}})
            p.push_back(polar(r,angle*deg+i*pi/2.));
    }
    return p;
}

Recipe disc(const Axle& a){
    Recipe s;
    const double r=a.disc()/2.,in=-a.hat(),out=in+a.thick();
    if(a.isFront){
        // 09.D841.33 / .43. Nominal section and bore midpoint. The
        // bridge, pillar shapes, hole chamfers and corner breaks are
        // schematic. No drill pattern is qualified for machining.
        constexpr double bore=(63.547+63.660)/4.;
        s.turn({{bore,0},{85.1,0},{86.25,-1.2},{86.25,-12.6},{87.6,-14.1},
                {94.,-14.1},{94.,-18.3},{89.3,-18.3},{89.3,-41.4},{94.,-41.4},
                {94.,-46.1},{84.,-46.1},{82.25,-44.1},{82.25,-19.4},
                {78.5,-14.2},{78.5,-9.},{76.4,-7},{34.,-7},{bore,-4.9}});
        s.turn({{112.5,out},{r-.85,out},{r,out-.85},{r,-20.6},{r-1.75,-21.5},
                {117.,-21.5},{114.4,-24.4},{114.4,-36.6},{117.,-39.5},
                {r-1.75,-39.5},{r,-40.4},{r,in+.85},{r-.85,in},{112.5,in},
                {110.5,-46.},{110.5,-15.}},256);
        for(int i=0;i<12;i++){
            auto bridge=Poly{{87.5,-9.7},{97.,-9.7},{104.5,-7.4},{113.,-9.6},
                             {113.,9.6},{104.5,7.4},{97.,9.7},{87.5,9.7}};
            s.extrude(spin(bridge,i*pi/6.),-40.6,-18.9);
        }
        for(auto c:studPattern(true))s.pin(3.05,-40.8,-20.2,c,16);
        for(auto c:studPattern(false))
            s.bore({{0,in-1},{4.,in-1},{4.,in},{2.65,in+1.2},
                    {2.65,out-1.2},{4.,out},{4.,out+1},{0,out+1}},c,24);
    }else{
        // ATE ED20247 external dimensions, A.B.S. 18590 hat OD.
        // Secondary 09.C939.11 profile and vent count only. Bore chosen
        // from the .21 replacement listing. This is a composite proxy.
        s.turn({{31.8,0},{75.4,0},{76.5,-1.2},{76.5,-23.8},{77.8,-26.5},
                {81.5,-28.1},{86.7,-29.2},{93.5,-29.6},{101.,-28.4},
                {107.,-26.1},{114.,-23.8},{117.,out},{r-.8,out},{r,out-.8},
                {r,-28.7},{r-2.,-29.5},{118.,-29.5},{110.,-32.9},
                {103.,-35.1},{96.,-36.2},{88.,-36.1},{79.,-34.9},{74.2,-32.6},
                {71.6,-29.9},{70.5,-26.},{70.5,-9.},{68.5,-7.},{34.,-7.},{31.8,-4.8}},256);
        s.turn({{112.,in+1.4},{113.4,in},{r-.8,in},{r,in+.8},
                {r,-37.3},{r-2.,-36.5},{119.,-36.5},{114.,-38.},{112.,-38.}},256);
        for(int i=0;i<40;i++){
            auto fin=Poly{{115.,-1.4},{120.,-2.4},{165.,-2.1},{167.,-.9},
                          {167.,.9},{165.,2.1},{120.,2.4},{115.,1.4}};
            s.extrude(spin(fin,(i+.5)*pi/20),-39.2,-27.);
        }
    }
    for(int k=0;k<5;k++)s.bore(axis(7.9,-11.,1.),lug(k),56);
    // Separate small retainer located on the opposing radius. Head,
    // counterbore and exact pitch are unmeasured.
    s.bore({{0.,-10.},{3.65,-10.},{3.65,-4.5},{8.,-.15},{8.,1.},{0.,1.}},{0.,-54.},40);
    return s;
}

Recipe retainer(){
    Recipe s;
    s.turn({{0.,-15.},{2.55,-15.},{3.02,-14.3},{3.02,-4.65},
             {6.85,-.82},{6.85,-.54},{2.35,-.54},{2.35,-2.65},{0.,-2.65}},56);
    s.add.front().center={0.,-54.};
    return s;
}
namespace {
// GSP 9340006K lists forty teeth. These are spaced visual lands, not a
// measured spline standard. Both parts share the same phase and count.
Poly spline(double minor){
    Poly p;
    for(int i=0;i<40;++i)
        for(double u:{.09,.34,.58,.83})
            p.push_back(polar(minor+(u>.3&&u<.6?1.12:0.),(i+u)*pi/20.));
    return p;
}
} // namespace
Recipe joint(const Axle& a){
    Recipe s;
    auto y=a.face();
    s.turn({{0.,676.-y},{34.,676.-y},{37.,679.-y},{37.,706.-y},
            {35.,710.-y},{28.,718.-y},{26.,763.-y},{22.,770.-y},
            {18.8,772.-y},{18.8,-74.2},{16.,-73.1},{15.7,-71.6},{0.,-71.6}},112);
    s.extrude(spline(16.23),-72.3,-5.15);
    s.bore({{0.,-67.5},{4.2,-67.5},{5.85,-65.9},{5.85,-6.25},
            {6.95,-5.15},{6.95,2.},{0.,2.}},{},56);
    return s;
}
Recipe axleWasher(){
    Recipe s;
    s.turn({{6.45,-2.3},{23.9,-2.3},{24.8,-1.45},{24.8,2.8},
            {24.1,3.5},{6.35,3.5},{5.8,2.95},{5.8,-1.65}},112);
    return s;
}
Recipe axleBolt(){
    // 30670602 listing, 65 mm below the head. Assumed washer and hex.
    Recipe s;
    s.turn({{0.,-60.8},{4.,-60.8},{5.,-59.8},{5.,4.2},
            {9.4,4.2},{10.,4.75},{10.,5.7},{9.5,6.15},{0.,6.15}},64);
    s.extrude(ellipse({0.,0.},{8.72,8.72},6),5.85,12.75);
    return s;
}
Recipe flange(){
    // GSP 9340006K nominal ODs. The step length and cross-section are
    // estimated. No thread form or precision locating fit is supplied.
    Recipe s;
    constexpr double r=flangeDiameter/2.,h=pilotRotor/2.,w=pilotWheel/2.;
    s.turn({{25.7,pilotReach-1.4},{27.1,pilotReach},{w-1.25,pilotReach},
            {w,pilotReach-1.4},{w,-1.},{h,-1.},{h,-hatThickness},
            {r-1.,-hatThickness},{r,-8.},{r,-18.8},{r-1.5,-20.4},
            {47.,-20.4},{42.,-22.8},{38.,-26.},{34.,-26.},{34.,-29.},
            {26.,-29.},{26.,-69.},{24.,-71.},{19.8,-71.},{19.8,-69.6},
            {15.,-69.6},{15.,-4.8},{19.4,-4.8},{20.1,-3.1},{25.7,-3.1}},224);
    s.cut.push_back({Feature::Extrusion,spline(17.16),{},-73.,-4.4});
    for(int k=0;k<5;k++)s.bore(axis(7.15,-23.,-6.),lug(k),48);
    s.bore(axis(3.3,-23.,-6.),{0.,-54.});
    return s;
}
std::string registerName(int i){
    auto c=registerPoint(i);
    return std::string("Upright register ")+(c.y>0?"high ":"low ")+(c.x>0?"aft":"forward");
}
Recipe bearingScrew(int i){
    Recipe s;
    P c=registerPoint(i);
    // 30746608/32451846 kit listings. Smooth nominal M12 x 41 study,
    // with a countersunk head and a recessed drive inferred from photos.
    // Face and tip are chosen seats. No thread or drive size is specified.
    constexpr double y=bearingScrewFace;
    s.turn({{0.,y},{10.8,y},{11.2,y+.4},{11.2,y+1.35},
            {5.85,y+6.7},{5.85,y+40.},{4.85,y+41.},{0.,y+41.}},56);
    s.add.front().center=c;
    Poly bit;
    for(int j=0;j<24;++j)bit.push_back(c+polar(j%2?4.43:5.19,j*pi/12.));
    s.cut.push_back({Feature::Extrusion,std::move(bit),{},y-1.,y+4.8});
    return s;
}
Recipe bearing(){
    Recipe s;
    constexpr double d=flangePlane,r=registerDiameter/2.;
    s.turn({{27.,-69.},{r-2.,-69.},{r,-67.},{r,d},{54.,d},{54.,d+11.5},
            {49.5,d+13.},{48.5,-34.},{45.,-31.},{40.,-30.},{27.,-30.}});
    // Distinct wider and narrower row pitches in the donor views. These
    // bores are just the smooth clearance envelopes of the mating screws.
    for(int k=0;k<4;k++){
        auto ear=roundCorners({{43.,-19.},{58.,-13.},{65.5,-9.},{68.,-4.},
                               {68.,4.},{65.5,9.},{58.,13.},{43.,19.}},3.2,3);
        auto c=registerPoint(k);
        s.extrude(spin(ear,std::atan2(c.y,c.x)),d,d+11.5);
        s.bore({{0.,d-1.},{7.3,d-1.},{7.3,d},{bearingSeat,d+.7},
                {bearingSeat,d+10.8},{7.3,d+11.5},{7.3,d+14.},{0.,d+14.}},c,56);
    }
    return s;
}

Recipe rimHoles(){
    Recipe s;
    using L=LugSeat;
    for(int k=0;k<5;k++)
        s.bore({{0,-1},{L::bore,-1},{L::bore,L::start},{L::radius(L::end),L::end},
                {L::socket,L::end},{L::socket,40.},{0,40.}},lug(k),L::sectors);
    return s;
}
Recipe collar(int k){
    Recipe s;
    using L=LugSeat;
    constexpr double a=L::start-.07,b=L::end+.31,h=L::underHead-L::axialGap;
    // The exposed chamfer, clearance bore and back face turn as one
    // ring, independent of the head. No thread or staking geometry.
    s.add.push_back({Feature::Turning,{{7.46,a},{L::radius(a)-L::relief,a},
            {L::radius(b)-L::relief,b},{12.13,b+.28},{12.13,h-.28},
            {11.85,h},{7.68,h},{7.21,h-.48},{7.21,a+.33}},lug(k),0,0,L::sectors});
    return s;
}
Recipe bolt(int k){
    Recipe s;
    using L=LugSeat;
    constexpr double h=L::underHead,tip=h-L::shank;
    // Nominal M14 major-diameter envelope with relieved neck. Head and
    // recess are visual estimates following loose donor photographs.
    auto c=lug(k);
    s.add.push_back({Feature::Turning,{{0.,tip},{6.03,tip},{6.98,tip+.95},
             {6.98,tip+26.4},{6.69,tip+26.8},{6.69,h-.41},{6.95,h},
             {12.31,h},{12.59,h+.36},{12.59,h+1.94},{12.22,h+2.34},{0.,h+2.34}},
             c,0,0,L::sectors});
    double corners=19./std::sqrt(3.);
    s.extrude(shifted(ellipse({0,0},{corners,corners},6),c),h+1.97,30.22);
    s.bore({{11.4,28.68},{13.3,28.68},{13.3,31.},{8.55,31.}},c,L::sectors);
    s.bore({{0.,24.2},{5.96,24.2},{6.52,24.91},{6.52,29.48},{7.36,30.22},
             {7.36,31.},{0.,31.}},c,L::sectors);
    return s;
}
Recipe cap(double scale){
    Recipe s;
    auto r=72.5*scale;
    s.turn({{0,14.},{29.7,14.},{30.7,15.},{30.7,29.9},{31.91,31.15},
            {r-1.54,31.15},{r,31.71},{r,32.3},{r-1.4,33.6},{28.2,33.6},{27.,32.8},
            {25.7,33.6},{25.2,34.5},{0.,34.5}});
    // Two separate bent wedges form the star stamped into one cap.
    for(auto sign:{1.,-1.}){
        Poly wedge{{1.,1.},{1.,22.5},{4.7,5.7},{22.8,1.}};
        for(auto& q:wedge)q*=sign;
        s.extrude(wedge,34.1,35.7);
    }
    for(int i=0;i<4;i++){
        for(double sign:{-1.,1.}){
            Poly rib{{33.,2.7},{46.,3.3},{r-3.,4.1},{r-1.,5.9},{r-2.,9.7},
                     {r-4.,10.4},{45.,7.9},{33.,5.3}};
            for(auto& p:rib)p.y*=sign;
            s.extrude(spin(rib,(i+.5)*pi/2),32.6,35.1);
        }
    }
    return s;
}
} // namespace p2::rolling
