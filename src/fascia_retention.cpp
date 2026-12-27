#include "fascia_retention.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2::fascia {
namespace {
using Frame=manifold::mat3x4;
using Parts=std::vector<Detail>;
using Slots=std::vector<openings::Slot>;
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
const Frame vehicle{X,Y,Z,V(0.)};
Frame hand(Frame f,bool left){
    if(left)for(int i=0;i<4;++i)f[i]=mirrorY(f[i]);
    return f;
}
const char* suffix(bool left){return left?" L":" R";}
Frame local(Frame f,V p){
    f[3]+=f[0]*p.x+f[1]*p.y+f[2]*p.z;
    return f;
}
openings::Plane plane(Frame t,int axis){
    openings::Plane p(t[3],t[axis]);
    p.u=t[axis==0?1:0];
    p.v=t[axis==2?1:2];
    return p;
}
Detail& add(Parts& out,std::string name,Mat mat,Frame f){
    return out.emplace_back(Detail{std::move(name),mat,f,{},{},{}});
}
// Profiles viewed on vehicle XY or YZ. The native profile convention
// rotates the XZ sketch around X or Z, respectively.
Poly plan(Poly p){for(auto& q:p)q.y=-q.y;return p;}
Poly end(Poly p){for(auto& q:p)q.x=-q.x;return p;}
void window(profile::Recipe& r,Poly p,double lo,double hi){
    r.cut.push_back({profile::Feature::Extrusion,std::move(p),{},lo,hi});
}
Poly drive(double r){
    Poly p;
    for(int k=0;k<36;++k)p.push_back(polar(r*(.867+.133*std::cos(k*pi/3.)),k*pi/18.));
    return p;
}

// The four existing visible discs in the narrow centre trim get a
// split sleeve and a separate plunger. Preserve their model positions.
// The two middle stations correspond to the pair in the MY24 bridge
// illustration. Neither the stack nor the other locations are measured.
struct Plug {
    double x,y,z,dx,dy;
    double rootX() const {return y>200.?151.35:146.85;}
    double halfWidth() const {return y>200.?16.2:14.3;}
};
constexpr Plug clips[]={{231.,110.,786.18,.238,0.},{239.,223.,787.90,.221,-.003}};
Frame clipFrame(Plug c,bool left){
    V n=normalize(V{-c.dx,-c.dy,1.}),a=normalize(V{1.,0.,c.dx});
    return hand({a,cross(n,a),n,{c.x,c.y,c.z}},left);
}
double station(Plug c,double z){return c.x+c.dx*(c.z-z);}

// The pressed trim is inclined. Give each opening a hollow stand-off
// with a flat lower land above its tongue. Avoid unsupported pin spans.
// Top of the prism is buried just inside the existing inclined panel.
void trimSeats(Slots& add,bool left){
    for(auto c:clips){
        auto f=clipFrame(c,left);
        auto z=[&](double x){return (776.96-c.z-f[0].z*x)/f[2].z;};
        add.push_back({plane(f,1),{{-8.52,-4.27},{8.52,-4.27},
            {7.41,z(7.41)+.51},{6.86,z(6.86)},{-6.86,z(-6.86)},
            {-7.41,z(-7.41)+.51}},-7.49,7.49});
    }
}
void header(Slots& tabs,bool left){
    for(auto c:clips){
        bool outer=c.y>200.;
        // Track the rear rolled edge of the fixed front trim while the
        // clip centres remain on the original bin.
        double at=c.rootX(),w=c.halfWidth();
        double tail=outer?254.:246.;
        // Real return off the underside of the turned trailing edge.
        // The inclined root and short buttresses are behind the paint.
        auto f=plane(hand(vehicle,left),1);
        tabs.push_back({f,{{at-1.,823.5},{at+1.,824.3},{at+1.8,818.5},
            {at+4.7,808.},{at+12.,791.},{183.,778.4},{187.,774.1},
            {214.,774.1},{222.,776.6},{tail-1.,776.6},{tail,775.9},
            {tail,774.4},{222.3,774.4},{214.4,771.94},{186.,771.94},
            {181.2,776.7},{at+10.,789.8},{at+2.4,807.3},{at-.5,818.}},
            c.y-w,c.y+w});
        for(double edge:{c.y-w+1.65,c.y+w-3.55}){
            tabs.push_back({f,{{at+2.,808.5},{at+3.7,814.},{at+9.2,807.},
                 {186.5,778.8},{191.,774.94},{191.,773.2},{186.,773.2},
                 {181.6,777.7},{at+11.,790.}},edge,edge+1.9});
        }
    }
}
// Independent slotted eyebrow. Short feet surround the two pairs of
// EXISTING ports at |Y|=133 and 255 on the 31688080-like crossmember.
// The panel in between is an air shroud, not a stack of solid risers.
struct Foot{double y,high,low;};
constexpr Foot legs[]={{133.,736.92,732.98},{255.,731.76,728.02}};
double footX(double y){return 226.+83.*sqr(y/644.)+(y==133.?7.:-1.3);}
void bridge(Parts& out){
    auto& b=add(out,"Fascia upper bridge",Sill,vehicle);
    // Folded leading web with openings for the four moulded ledges.
    b.y.extrude({{193.8,791.},{193.8,773.1},{195.15,770.1},{198.,769.},
        {253.,769.},{253.,771.46},{199.,771.46},{196.45,773.45},{196.45,789.},
        {201.8,789.},{201.8,791.}},-269.,269.);
    for(auto c:clips)for(double s:{-1.,1.}){
        double y=s*c.y,w=c.y>200.?17.05:15.15;
        window(b.x,end(rect(y-w,768.,y+w,777.83,1.12,3)),192.,200.2);
        // Annular receiver bears on the flat underside of the tongue.
        b.z.pin(7.64,770.3,774.05,{station(c,771.35),-y},48);
        b.z.bore(profile::axis(4.53,765.,776.),{station(c,771.35),-y},48);
    }
    for(auto p:legs)for(double s:{-1.,1.}){
        b.z.bore(profile::axis(3.76,765.,774.),{footX(p.y),-s*p.y},44);
    }
    // Open bays, separated with stepped ribs.
    for(auto q:Poly{{0.,35.},{61.,19.},{169.,24.}}){
        for(double side:{-1.,1.}){
            if(side>0.&&q.x==0.)continue;
            double y=q.x*side;
            window(b.z,plan(rect(206.,y-q.y,244.6,y+q.y,4.6,4)),766.,775.);
            window(b.x,end(rect(y-q.y+2.,775.9,y+q.y-2.,785.7,2.1,3)),189.,202.);
        }
    }
    for(double pos:{41.,87.,147.,199.,263.})for(double s:{-1.,1.}){
        double y=pos*s;
        b.y.extrude({{195.2,770.8},{220.,770.8},{214.,773.3},{204.,773.3},
                    {196.1,788.4},{195.2,788.4}},y-1.,y+1.);
    }
    for(bool left:{false,true}){
        auto side=suffix(left);
        for(auto c:clips){
            auto f=clipFrame(c,left);
            auto label="Deck clip "+std::to_string(int(c.y));
            double base=(769.-c.z)/f[2].z;
            auto& barrel=add(out,label+side,Graphite,f);
            barrel.z.turn({{2.38,base-5.3},{3.24,base-5.3},{5.06,base-2.44},
                     {5.06,base-1.74},{3.48,base-1.48},{3.48,.45},{8.22,.45},
                     {8.85,.72},{8.85,1.53},{7.95,2.36},{4.17,2.36},{4.17,1.1},
                     {2.38,1.1}},48);
            for(double a:{0.,90.}){
                Poly kerf=rect(-6.,-.572,6.,.572);
                if(a!=0.)for(auto& q:kerf)q=P{-q.y,q.x};
                window(barrel.z,kerf,base-6.,base+6.5);
            }
            add(out,"Fascia trim plunger "+std::to_string(int(c.y))+side,Black,f).z.turn(
                {{0.,base-4.7},{1.51,base-4.7},{2.1,base-3.55},{2.1,1.36},
                 {3.81,1.36},{3.81,2.40},{3.37,2.82},{0.,2.82}},40);
        }
        for(auto p:legs){
            auto f=hand(local(vehicle,{footX(p.y),p.y,0.}),left);
            auto name=std::string("Fascia bridge ")+(p.y==133.?"inner ":"outer ");
            auto& foot=add(out,name+"sleeve"+side,Graphite,f);
            foot.z.turn({{3.57,p.high},{8.08,p.high},{8.08,p.high+2.6},
                {6.46,p.high+4.2},{6.46,763.6},{7.78,765.12},{7.78,768.7},
                {3.57,768.7}},52);
            auto& nut=add(out,name+"socket"+side,Alloy,f);
            nut.z.turn({{3.36,p.low-7.5},{5.,p.low-7.5},{5.65,p.low-6.7},
                {5.65,p.low-1.4},{8.18,p.low-1.4},{8.18,p.low},
                {4.14,p.low},{4.14,p.high-.22},{3.36,p.high-.22}},48);
            auto& bolt=add(out,name+"screw"+side,Graphite,f);
            bolt.z.turn({{0.,p.low-7.2},{2.26,p.low-7.2},{3.,p.low-6.23},{3.,771.76},
                {7.75,771.76},{7.75,773.17},{5.21,773.5},{4.95,776.25},
                {4.47,776.67},{0.,776.67}},44);
            window(bolt.z,drive(2.77),774.,777.);
        }
    }
}

// Wing seam. The dismantled cover has two large quadrangular lands
// and three webs. The paired M6 callout is from the MY24 illustration.
// Pitch, section and every dimension in these reconstructions are local
// estimates. The XZ tangent follows this car's existing tip split.
Frame joint(bool left){
    V u=normalize(V{1.,0.,-.817});
    return hand({u,Y,cross(u,Y),{594.,0.,846.}},left);
}
constexpr P eyes[]={{36.,864.},{117.,891.}};
void wing(Slots& add,bool left,bool metal){
    auto f=joint(left);
    Poly edge=metal?
        Poly{{10.,884.6},{15.,886.2},{20.,887.45},{25.,888.55},{30.,889.54},
             {35.,890.53},{40.,891.6},{45.,892.79},{50.,894.14},{55.,895.69},
             {60.,897.4},{65.,899.1},{70.,900.87},{75.,903.08},{80.,906.26},
             {85.,909.63},{90.,912.5},{95.,914.51},{100.,915.45},{110.,916.54},
             {120.,916.6},{132.,916.3},{141.,916.2}}:
        Poly{{10.,879.6},{15.,881.},{20.,882.},{25.,882.9},{30.,883.9},
             {35.,884.7},{40.,885.9},{45.,887.1},{50.,888.6},{55.,890.2},
             {60.,892.},{65.,894.},{70.,896.45},{75.,899.5},{80.,902.8},
             {85.,906.1},{90.,908.5},{95.,910.},{100.,911.},{110.,911.35},
             {120.,911.35},{132.,910.7},{141.,910.4}};
    for(P p:Poly{{141.,902.},{137.,900.},{136.,891.},{131.,887.},{131.,881.},
                 {128.,878.},{106.,878.},{103.,881.},{98.,886.},{91.,886.},
                 {69.,874.},{58.,868.},{53.,863.},{52.,854.},{49.,850.},
                 {25.,850.},{21.,854.},{18.,863.},{10.,866.}})edge.push_back(p);
    add.push_back({plane(f,2),std::move(edge),metal?3.04:-8.86,metal?4.38:-6.61});
    if(metal)return;
    for(P p:Poly{{17.,878.},{69.,892.},{136.,907.}}){
        double y=p.y;
        add.push_back({plane(f,0),{{y-10.,-7.45},{y-10.,-11.2},
            {y-7.9,-14.85},{y-1.,-14.85},{y,-14.05},{y,-7.45}},p.x-.95,p.x+.95});
    }
}
void seam(Parts& out,bool left){
    auto j=joint(left);
    auto side=suffix(left);
    // Open-backed packing rail. The two shallow bosses register in
    // large cover windows. The centre rib bridges the bearing lands.
    auto& rail=add(out,std::string("Fascia wing shoe")+side,Sill,j);
    Poly q{{22.,864.},{26.,853.},{47.,853.},{51.,865.},{60.,872.},{90.,889.},
        {100.,889.},{106.,880.},{127.,880.},{130.,884.},{130.,899.},
        {125.,903.},{105.,903.},{89.,895.},{77.,889.},{64.,881.5},{44.,876.43},{26.,873.}};
    rail.z.extrude(plan(roundCorners(q,1.9,3)),.48,2.69);
    rail.z.extrude(plan(roundCorners({{45.,864.},{51.,867.},{61.,874.},{92.,891.},
        {108.,891.},{108.,893.5},{91.,893.5},{58.,876.32},{45.,869.}},1.,3)),-4.35,1.);
    // Turn down the outer edge of the shoe behind the wing split.
    // Follow the two lands and stop short of the arch.
    rail.z.extrude(plan(roundCorners({{10.,868.},{26.,871.},{44.,874.4},{64.,879.4},
        {89.,893.},{105.,901.},{152.,901.},{152.,903.5},{105.,903.5},{89.,895.5},
        {64.,882.},{44.,876.9},{26.,873.5},{10.,870.5}},1.,3)),-6.2,1.4);
    // Keep the shoe clear of the inside of the arch and the short
    // turned edge on the front wing.
    for(auto p:eyes){
        rail.z.pin(10.1,-6.30,1.,{p.x,-p.y},44);
        rail.z.extrude(plan(rect(p.x-6.12,p.y-5.75,p.x+6.12,p.y+5.75,.84,3)),-8.52,-5.14);
        rail.z.bore(profile::axis(3.59,-10.,4.),{p.x,-p.y},48);
    }
    for(auto p:eyes){
        auto f=local(j,{p.x,p.y,0.});
        auto key=std::string("Fascia wing ")+(p.x<50.?"fore ":"aft ");
        auto& screw=add(out,key+"screw"+side,Graphite,f);
        screw.z.turn({{0.,-15.63},{4.46,-15.63},{5.39,-15.13},{5.39,-11.79},
                  {7.94,-11.5},{7.94,-10.37},{2.92,-10.37},{2.92,13.54},
                  {2.3,14.25},{0.,14.25}},44);
        window(screw.z,drive(2.99),-16.3,-12.46);
        add(out,key+"washer"+side,Alloy,f).z.turn({{3.34,-10.14},{10.03,-10.14},
                  {10.38,-9.91},{10.38,-9.32},{10.17,-9.08},{3.34,-9.08}},44);
        auto& seat=add(out,key+"clip"+side,Alloy,f);
        seat.z.extrude(plan(rect(-9.02,-10.07,9.02,8.,1.5,3)),4.65,6.);
        seat.z.pin(5.91,5.31,11.76,{},44);
        seat.z.bore(profile::axis(3.25,1.,13.),{},44);
        // Turn down over the inboard edge of the flange. The split
        // in the shoe clears the tang, the shank reaches the socket.
        double toe=p.x<50.?-14.38:-13.38;
        seat.x.extrude(end({{-7.,4.65},{toe,4.65},{toe,2.73},{toe+1.73,2.73},{toe+1.73,1.53},
                {toe-.37,1.36},{toe-1.63,1.97},{toe-1.63,5.11},{toe-.72,6.},{-7.,6.}}),-5.04,5.04);
    }
}

// A separate, fixed support for the front of the wing. The nearest edges
// of the stay and the fascia return are not fastener centres. Use two
// existing vertical stay ports and straddle the oblique clip instead.
// This is an estimated arrangement, not an identification of a service
// bracket or a claim about the number of fasteners on the car.
// XY from housing::apronPorts. Z and dZ/dX approximate the bearing
// strips on the pressed crown. Keep one axis for every layer of a foot.
struct WingFoot {double x,y,z,rise;};
constexpr WingFoot wingFeet[]={{582.,747.,792.54,.195},{695.,755.,812.68,.15}};

void wingFixing(Parts& out,Detail& arm,WingFoot p,bool left){
    auto f=hand(local(vehicle,{p.x,p.y,p.z}),left);
    auto key=std::string("Front wing support ")+(p.x<600.?"fore ":"aft ");
    auto side=suffix(left);
    // Raked lands over the crown, relieved over the adjacent pressed
    // bead. The round pilot locates through the stay in a counterbore.
    // M8 x 30 proxy with an independent washer. Display gaps only.
    constexpr double top=8.4,washer=1.6,disc=top+.28,head=disc+washer+.28,tip=head-30.;
    P centre{p.x,-p.y};
    arm.y.extrude({{p.x-9.7,p.z+.31-9.7*p.rise},{p.x+9.7,p.z+.31+9.7*p.rise},
                   {p.x+9.7,p.z+4.7},{p.x-9.7,p.z+4.7}},p.y-6.85,p.y+3.05);
    arm.z.pin(10.35,p.z+2.56,p.z+top,centre,56);
    arm.z.bore(profile::axis(5.62,p.z-4.,p.z+2.15),centre,56);
    arm.z.bore(profile::axis(4.62,p.z-2.,p.z+top+1.),centre,56);

    auto& socket=add(out,key+"socket"+side,Alloy,f);
    socket.y.extrude({{-9.35,-7.55},{9.35,-7.55},{9.35,-2.47+9.35*p.rise},
                      {-9.35,-2.47-9.35*p.rise}},-7.15,3.05);
    socket.z.turn({{0.,-15.6},{6.11,-15.6},{6.76,-14.95},{6.76,-6.24},
                   {5.16,-6.24},{5.16,1.42},{4.93,1.68},{0.,1.68}},56);
    socket.z.bore(profile::axis(4.21,-16.,2.),{},56);
    add(out,key+"washer"+side,Alloy,f).z.turn({{4.45,disc},{9.15,disc},
        {9.44,disc+.28},{9.44,disc+1.34},{9.15,disc+washer},{4.45,disc+washer}},56);
    auto& screw=add(out,key+"screw"+side,Graphite,f).z;
    screw.turn({{0.,tip},{3.14,tip},{3.96,tip+.88},{3.96,head},{8.55,head},
                {8.55,head+1.17},{7.32,head+1.65},{0.,head+1.65}},56);
    screw.extrude(ellipse({},{7.43,7.43},6),head+1.04,head+6.76);
}

void wingSupport(Parts& out,bool left){
    auto& arm=add(out,std::string("Front wing support")+suffix(left),Graphite,hand(vehicle,left));
    auto deck=[](double x){return 795.35+.18*(x-wingFeet[0].x);};
    auto strip=[&](double a,double b,double h){
        return Poly{{a,deck(a)},{b,deck(b)},{b,deck(b)+h},{a,deck(a)+h}};
    };
    arm.y.extrude(strip(568.,709.,2.2),734.,834.);
    arm.y.extrude(strip(568.,709.,7.),734.,736.15);
    // Keep the spring foot and the lamp separate. Open the centre of
    // the plate while leaving both diagonal legs and a cross flange.
    auto trim=[&](Poly p){
        window(arm.z,plan(roundCorners(p,4.,4)),780.,859.);
    };
    trim({{550.,750.},{568.,758.},{607.,834.},{607.,882.},{550.,882.}});
    trim({{730.,758.},{709.,766.},{643.,834.},{643.,882.},{730.,882.}});
    trim({{596.,758.},{680.,764.},{637.,810.},{623.,810.}});

    // Use the wing split frame for the saddle only. Small fingers hook
    // the unoccupied margins of the metal return on either side of the
    // original tang. Leave an open throat around its female boss.
    auto j=joint(false);
    auto at=[&](double along,double normal){
        V q=j[3]+j[0]*(eyes[0].x+along)+j[2]*normal;
        return P{q.x,q.z};
    };
    auto band=[&](double a,double b,double lo,double hi,double y0,double y1){
        arm.y.extrude({at(a,lo),at(b,lo),at(b,hi),at(a,hi)},y0,y1);
    };
    arm.y.extrude({{609.,deck(609.)+1.},{641.,deck(641.)+1.},{641.,813.},
                   at(13.,5.92),at(-13.,5.92),{609.,829.}},831.7,834.);
    band(-13.,13.,4.66,6.91,832.5,847.48);
    band(-11.8,11.8,6.3,8.26,842.,eyes[0].y-6.35);
    for(double s:{-1.,1.}){
        auto tab=[&](double a,double b,double l,double h,double start,double finish){
            band(std::min(s*a,s*b),std::max(s*a,s*b),l,h,start,finish);
        };
        tab(6.35,11.8,6.3,8.26,856.,869.);
        tab(5.65,10.75,4.66,6.69,846.,853.52);
        tab(5.65,10.75,1.37,5.28,847.1,849.69);
        tab(5.65,10.75,1.37,2.74,849.,852.49);
    }
    for(double x:{611.,635.}){
        double z=deck(x),peak=x<620.?818.:813.;
        arm.x.extrude(end({{808.,z+1.2},{833.,z+1.2},{833.,peak},
                          {829.,peak},{809.,z+4.4}}),x,x+2.12);
    }
    Parts fittings;
    for(auto p:wingFeet)wingFixing(fittings,arm,p,left);
    for(auto& item:fittings)out.push_back(std::move(item));
}

// Paired end guides. No conclusive view of the concealed joint was
// found. The existing ports in the outer lamp standard constrain the
// back of the track. No cut is made in the lamp, beam or wheel liner.
struct Rail {double z,y,run,tip;};
constexpr Rail slides[]={{593.,883.9,.138,449.2},{635.,880.,.145,477.2}};
struct Bolt {double y,z,x,front,back,rake,r;};
constexpr Bolt posts[]={{833.,585.,451.,459.2,465.8,.46,5.2},
                        {835.,647.,482.56,485.85,490.81,.112,4.62}};
void tongues(Slots& add,bool left){
    auto f=hand(vehicle,left);
    for(auto a:slides){
        // L-shaped shoe, moulded into the back of the fascia, with
        // a short chamfer to enter the open front of its channel.
        auto land=[&](double x){return a.y+1.36+a.run*(x-408.);};
        add.push_back({plane(f,2),{{399.,land(399.)},{399.,874.2},{405.,866.85},
             {a.tip-4.,866.85},{a.tip,868.1},{a.tip,874.65},{a.tip-4.,875.8},
             {414.,875.8},{410.,878.52},{410.,land(410.)}},a.z-2.06,a.z+2.06});
        for(double dz:{-1.,1.}){
            double z=a.z+dz*1.5;
            add.push_back({plane(f,0),{{land(406.),z},{land(406.)-.65*dz,z+dz*6.25},
                {877.85,z+dz*3.7},{874.5,z}},403.85,406.});
        }
    }
}
void guide(Parts& out,bool left){
    auto side=suffix(left);
    auto& guide=add(out,std::string("Fascia lamp slide")+side,Graphite,hand(vehicle,left));
    guide.y.extrude(roundCorners({{425.,588.},{449.,573.},{454.,573.},{460.,584.},
        {472.,612.},{482.,633.},{485.,649.},{482.,657.},{478.,657.},
        {425.,641.}},2.,3),862.7,866.28);
    window(guide.y,rect(432.7,602.2,452.4,625.7,4.5,4),860.,868.);
    window(guide.y,roundCorners({{458.,610.},{464.,611.},{470.,625.},
        {458.,625.}},1.8,3),860.,868.);
    for(auto p:posts){
        double h=p.z<600.?9.6:5.93;
        auto poly=rect(p.y-9.33,p.z-h,864.5,p.z+h,1.6,4);
        guide.x.extrude(end(poly),p.x,p.x+(p.z<600.?2.61:1.52));
        guide.x.bore(profile::axis(3.49,p.x-.4,p.x+3.4),{-p.y,p.z},44);
        window(guide.x,end(rect(p.y+11.,p.z-3.62,p.y+21.,p.z+3.62,1.64,4)),p.x-.6,p.x+3.6);
    }
    for(auto a:slides){
        // Three-sided jaws. An enclosed box would trap the corner
        // against the lamp on release. Keep the aft stop and lead the
        // lower face down towards the open, outboard edge.
        double z=a.z,x=a.z<600.?451.:479.;
        guide.x.extrude(end({{864.5,z-5.43},{866.47,z-5.43},
                   {877.76,z-7.91},{878.7,z-7.4},{878.7,z+4.33},
                   {877.43,z+5.6},{864.5,z+5.6}}),425.7,x+2.);
        window(guide.x,end({{866.28,z-2.44},{866.72,z-3.02},{877.56,z-5.42},
                   {879.27,z-6.29},{879.27,z+3.71},{877.55,z+2.68},
                   {866.75,z+2.68},{866.28,z+2.21}}),425.,x-.73);
        // Sight slot on the upper lip leaves the guide bearing on
        // both margins of the key.
        double reach=z<600.?444.:459.;
        window(guide.z,plan(rect(435.,869.31,reach,874.18,1.84,4)),z+2.,z+6.);
    }
    // The radiused throat around the high bore is deliberately shallow
    // to miss the service plate. The lower ear has a deeper section.
    for(auto p:posts){
        bool lower=p.z<600.;
        auto key=std::string("Fascia lamp ")+(lower?"lower ":"upper ");
        auto f=hand(local(vehicle,{0.,p.y,p.z}),left);
        auto& bush=add(out,key+"ferrule"+side,Alloy,f);
        double a=p.x+(lower?2.91:1.81),b=p.front;
        bush.y.extrude({{a,-6.64},{b-6.64*p.rake,-6.64},
                        {b+6.64*p.rake,6.64},{a,6.64}},-6.96,6.96);
        bush.x.pin(p.r,a+.4,lower?466.8:491.1,{},48);
        bush.x.bore(profile::axis(3.21,p.x+1.,500.),{},44);
        auto& socket=add(out,key+"keeper"+side,Graphite,f);
        double t=p.back;
        socket.y.extrude({{t-7.*p.rake,-7.},{t+4.4,-7.},{t+4.4,7.},
                          {t+7.*p.rake,7.}},-7.2,7.2);
        socket.x.pin(5.65,t+3.,t+9.,{},44);
        socket.x.bore(profile::axis(p.r+.38,t-6.,t+1.88),{},44);
        socket.x.bore(profile::axis(3.26,t-6.,t+10.),{},44);
        auto& screw=add(out,key+"pin"+side,Alloy,f);
        double face=p.x-.28,tip=t+8.67;
        screw.x.turn({{0.,face-3.71},{3.83,face-3.71},{4.85,face-2.83},{4.85,face},
                    {2.94,face},{2.94,tip-1.},{2.0,tip},{0.,tip}},44);
        window(screw.x,drive(2.62),face-4.,face-1.41);
    }
}
} // namespace

// The four returns meet the bin below the rolled edge. Leave those
// mounting webs dark, including when the hood lifts. Feather the finish
// only across the hidden root, keeping the top face in body colour.
uint8_t headerTone(V p,V){
    for(const auto& c:clips){
        if(std::abs(std::abs(p.y)-c.y)>c.halfWidth()+.01||p.x<c.rootX()-1.01)continue;
        double t=std::clamp((p.z-816.)/8.35,0.,1.);
        return uint8_t(std::lround(1.+254.*t*t*(3.-2.*t)));
    }
    return 255;
}

void returns(const std::string& name,Slots& add){
    if(name=="Bin front moulding")for(bool left:{false,true})trimSeats(add,left);
    if(name=="Nose header")for(bool left:{false,true})header(add,left);
    if(name=="Front bumper cover")for(bool left:{false,true}){
        wing(add,left,false);tongues(add,left);
    }
    if(name=="Front fender R"||name=="Front fender L")wing(add,name.ends_with(" L"),true);
}
void slots(const std::string& name,Slots& cut){
    if(name=="Front bumper cover")for(bool left:{false,true}){
        for(auto p:eyes)cut.push_back({plane(local(joint(left),{p.x,p.y,0.}),2),
            rect(-6.88,-6.47,6.88,6.47,1.44,4),-12.,-3.});
    }
}
void holes(const std::string& name,std::vector<openings::Hole>& cut){
    if(name=="Nose header"||name=="Bin front moulding"){
        for(auto c:clips)for(bool left:{false,true}){
            auto f=clipFrame(c,left);
            cut.push_back({f[3],f[2],name=="Nose header"?4.28:4.1,18.});
        }
    }
    if(name=="Upper radiator shroud"){
        for(double s:{-1.,1.})cut.push_back({{footX(255.),255.*s,753.},Z,9.67,10.});
    }
    if(name=="Front fender R"||name=="Front fender L")for(auto p:eyes){
        auto f=local(joint(name.ends_with(" L")),{p.x,p.y,3.7});
        cut.push_back({f[3],f[2],3.87,4.8});
    }
}
Parts fittings(){
    Parts out;
    bridge(out);
    for(bool left:{false,true}){
        seam(out,left);guide(out,left);
    }
    for(bool left:{false,true})wingSupport(out,left);
    return out;
}
void install(Model& m){
    for(auto& item:fittings()){
        auto shape=profile::fromAxes(item.x,item.y,item.z,item.label);
        if(shape.Decompose().size()!=1)throw std::logic_error("Disconnected "+item.label);
        if(item.label.starts_with("Front wing support")){
            m.add("End supports",item.label,item.finish,shape.Transform(item.frame),Print::Skip,
                  "Estimated wing bracket and fastener stack. No verified fit, threads or load rating");
            continue;
        }
        auto group=item.label.starts_with("Deck ")?"Front compartment":"Front bumper";
        m.add(group,item.label,item.finish,shape.Transform(item.frame),Print::Skip,
              "Model-only fascia support study. Retention details and locations estimated");
    }
}
} // namespace p2::fascia
