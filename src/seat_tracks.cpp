#include "p2/seat_tracks.hpp"
#include "p2/surface.hpp"
#include <cmath>
#include <utility>

namespace p2::tracks {
namespace {
using Set=std::vector<Member>;
using profile::axis;
using profile::Recipe;
constexpr double footLow=342.85;
constexpr double span=trailing-leading;
constexpr double driver=driveX;
constexpr double gearHeight=389.;
constexpr double screwHeight=driveZ;

Member& member(Set& registry,std::string label,Mat finish,V p={}){
    manifold::mat3x4 frame{{1.,0.,0.},{0.,1.,0.},{0.,0.,1.},p};
    return registry.emplace_back(Member{std::move(label),finish,frame,{},{},{}});
}
void notch(Recipe& r,Poly border,double lo,double hi){
    r.cut.push_back({profile::Feature::Extrusion,std::move(border),{},lo,hi});
}
Poly hex(P c,double r){return ellipse(c,{r,r},6);}

// Front and rear boxed support stations. The returned steel lands on
// the exposed pan between the rising tunnel and the inside of the sill.
// Seat load paths, fasteners, material and restraints are unverified.
void riser(Set& parts,bool rear){
    double x=rear?trailing:leading;
    std::string title=rear?"Aft seat ":"Leading seat ";
    auto& shell=member(parts,title+"floor bridge",Paint,{x,0.,0.});
    shell.y.extrude(roundCorners({{-46.,322.55},{-32.,322.55},{-25.,339.65},{25.,339.65},
                {32.,322.55},{46.,322.55},{46.,324.75},{33.7,324.75},{26.7,342.},
                {-26.7,342.},{-33.7,324.75},{-46.,324.75}},1.05,3),151.,609.);
    for(double y:{inboard,outboard})
        shell.z.bore(axis(6.8,337.,344.),{0.,-y},48);
    for(double y:{232.,311.,447.,526.})
        shell.z.bore(axis(4.15,336.,346.),{0.,-y},32);
    auto& wrap=member(parts,title+"bridge carpet",Seal,{x,0.,0.});
    wrap.y.extrude(roundCorners({{-46.,325.65},{-34.35,325.65},{-27.3,342.85},
        {27.3,342.85},{34.35,325.65},{46.,325.65},{46.,330.25},
        {37.5,330.25},{30.5,347.05},{-30.5,347.05},{-37.5,330.25},
        {-46.,330.25}},1.35,4),197.,561.);
}
void clamp(Set& parts,double y,bool back,bool outside){
    std::string name=outside?"Outer ":"Inner ";
    name+=back?"aft ":"leading ";
    V origin{back?trailing:leading,y,0.};
    auto& base=member(parts,name+"seat shoe",Alloy,origin);
    base.z.extrude(rect(-17.4,-18.6,17.4,18.6,3.5,4),footLow,347.7);
    base.z.bore({{0.,341.},{6.65,341.},{6.65,345.25},{11.2,345.25},
                 {11.2,350.},{0.,350.}},{},56);
    auto& plate=member(parts,name+"seat nut",Graphite,origin).z;
    plate.extrude(rect(-12.8,-13.5,12.8,13.5,3.),328.,338.9);
    plate.bore(axis(5.93,326.,340.),{},40);
    auto& bolt=member(parts,name+"track screw",Brake,origin).z;
    bolt.turn({{0.,326.2},{4.05,326.2},{5.,327.2},{5.,345.92},{9.9,345.92},
               {10.25,346.32},{10.25,347.62},{9.75,348.07},{8.35,348.07},
               {8.35,353.22},{7.7,353.87},{0.,353.87}},48);
    notch(bolt,hex({},4.65),349.32,360.);
}

// Unfolded order is one complete return, web, and opposite return.
// The inner slider captures each lip. Air and two low glide strips
// remain below the moving channel. X is measured from the first bolt.
void channel(Set& parts,bool outside){
    std::string side=outside?"Outer ":"Inner ";
    double y=outside?outboard:inboard;
    V base{leading,y,trackBase};
    auto& track=member(parts,side+"slide",Graphite,base);
    track.x.extrude(roundCorners({{-8.8,16.1},{-8.8,25.3},{-18.1,25.3},{-18.1,0.},
              {18.1,0.},{18.1,25.3},{8.8,25.3},{8.8,16.1},{11.,16.1},
              {11.,22.95},{15.85,22.95},{15.85,2.35},{-15.85,2.35},
              {-15.85,22.95},{-11.,22.95},{-11.,16.1}},.9,3),-16.,span+39.);
    // Fifteen repeated windows on the underside of the used rail.
    for(int i=0;i<15;++i){
        double x=60.+20.1*i;
        notch(track.z,rect(x-7.3,-5.15,x+7.3,5.15,3.8,4),-2.,4.5);
    }
    // Two stamped corners bookend the repeated slot train.
    for(double x:{43.5,358.}){
        double s=x<100.?1.:-1.;
        Poly corner{{x-3.*s,-5.2},{x-3.*s,4.7},{x+3.6*s,4.7}};
        notch(track.z,roundCorners(p2::stroke(corner,2.12),1.3,3),-.8,3.5);
    }
    track.z.bore(axis(10.94,-2.,5.),{span,0.},44);
    notch(track.z,rect(-12.1,-11.,12.1,11.,10.93,12),-2.,4.5);
    for(double x:{29.,span-41.})track.z.bore(axis(4.1,-2.,5.),{x,0.},32);

    auto& carriage=member(parts,side+"runner",Black,base);
    carriage.x.extrude(roundCorners({{-14.7,19.},{-14.7,6.8},{-5.25,6.8},
          {-5.25,27.6},{5.25,27.6},{5.25,6.8},{14.7,6.8},{14.7,19.},
          {12.3,19.},{12.3,9.15},{7.58,9.15},{7.58,30.},{-7.58,30.},
          {-7.58,9.15},{-12.3,9.15},{-12.3,19.}},.93,3),35.,span-35.);
    notch(carriage.z,rect(driver-leading-14.,-4.95,driver-leading+14.,4.95,1.4),25.,32.);
    for(double x:{107.,125.,187.,208.,296.,314.})
        carriage.z.bore(axis(3.1,26.,32.),{x,0.},32);
    for(int hand:{-1,1}){
        auto& strip=member(parts,side+(hand>0?"right glide":"left glide"),Sill,base);
        strip.x.extrude(rect(10.5*hand-3.,3.14,10.5*hand+3.,6.02,1.12),41.,span-41.);
    }
    auto& rod=member(parts,side+"travel spindle",Brake,base).x;
    rod.turn({{0.,14.8},{2.45,14.8},{3.05,15.45},{3.05,32.5},{3.26,33.4},
              {3.26,span-34.},{3.05,span-33.},{3.05,span-15.6},{2.45,span-15.},
              {0.,span-15.}},40);
    rod.add[0].center={0.,14.6};
    for(bool rear:{false,true}){
        double location=rear?span-23.:22.;
        auto& keeper=member(parts,side+(rear?"rear spindle eye":"front spindle eye"),Alloy,base);
        keeper.x.extrude(rect(-4.52,3.2,4.52,21.4,1.46,4),location-6.2,location+6.2);
        keeper.x.bore(axis(3.84,location-8.,location+8.),{0.,14.6},40);
        const double anchor=rear?span-41.:29.;
        keeper.z.extrude(rect(std::min(anchor,location)-4.5,-4.47,
                              std::max(anchor,location)+4.5,4.47,3.),3.2,5.6);
        keeper.z.pin(3.45,-1.6,4.,{anchor,0.},40);
        keeper.z.pin(6.55,-3.7,-.75,{anchor,0.},48);
    }
    auto& gearbox=member(parts,side+"travel gear",Seal,{driver,y,0.});
    gearbox.z.extrude(rect(-12.6,-4.52,12.6,4.52,1.25),355.8,394.5);
    gearbox.y.pin(8.9,-7.5,7.5,{0.,gearHeight},44);
    gearbox.y.bore(axis(4.7,-9.,9.),{0.,gearHeight},40);
    gearbox.x.bore(axis(3.86,-14.,14.),{0.,screwHeight},48);
    clamp(parts,y,true,outside);
    clamp(parts,y,false,outside);
}

constexpr double frontRod=1898.,backRod=2169.,hingeLevel=393.;
void carrier(Set& parts,bool outside){
    double y=outside?outboard:inboard,d=outside?-1.:1.;
    std::string side=outside?"Outer ":"Inner ";
    for(bool back:{false,true}){
        double x=back?backRod:frontRod;
        std::string name=side+(back?"rear ":"front ");
        V hub{x,y,hingeLevel};
        auto& perch=member(parts,name+"lift ear",Graphite,hub);
        perch.y.extrude(roundCorners({{-27.,-11.5},{-16.,-12.},{-11.,1.},{-8.,9.},{0.,12.},
           {8.,10.},{14.,2.},{19.,-8.},{27.,-11.},{23.,-12.65},{-27.,-12.65}},2.4),-2.,2.);
        perch.z.extrude(rect(-31.,-6.6,29.,6.6,3.),-13.8,-11.1);
        perch.y.bore(axis(7.75,-9.,9.),{},48);
        auto& stud=member(parts,name+"lift pin",Brake,hub).y;
        if(!outside&&!back){
            // Estimated inner front pivot. A single thrust flange fits in the
            // existing 1 mm gap between the rail and the open tube. Fit the
            // pilot to the tube before sliding the rail over the short end.
            // Both rails must stay registered. No surveyed hardware or load data.
            // Keep the raised journal inside the rail throughout axial float.
            stud.turn({{0.,-5.25},{5.7,-5.25},{6.4,-4.55},{6.4,12.50},
                       {7.35,12.70},{7.35,14.},{6.4,14.20},{6.4,16.15},
                       {8.8,16.15},{8.9,16.25},{8.9,16.75},{8.8,16.85},
                       {6.4,16.85},{6.4,30.},{5.65,30.75},{0.,30.75}},56);
        }else{
            stud.turn({{0.,-9.5},{8.55,-9.5},{9.5,-8.8},{9.5,-7.6},{6.75,-7.6},
                       {6.75,32.},{5.75,33.},{0.,33.}},56);
            if(outside)for(auto& p:stud.add.front().outline)p.y*=-1.;
        }
    }
    auto& arm=member(parts,side+"lift rail",Alloy,{0.,y,0.});
    arm.y.extrude(roundCorners({{1803.,400.},{1832.,396.},{1862.,394.},{1884.,383.},
                {1913.,382.},{1937.,395.},{2038.,395.},{2050.,400.},{2095.,400.},
                {2132.,395.},{2157.,382.},{2184.,382.},{2200.,394.},{2274.,398.},
                {2305.,402.},{2312.,414.},{2288.,421.},{2244.,416.},{2224.,410.},
                {1848.,410.},{1829.,414.},{1800.,411.}},3.3,4),d>0?12.: -16.,d>0?16.:-12.);
    for(double x:{frontRod,backRod})arm.y.bore(axis(7.64,-20.,20.),{x,hingeLevel},48);
    for(P c:Poly{{1830.,404.},{1943.,402.5},{2029.,402.5},{2120.,404.},{2219.,402.5},{2287.,410.}})
        arm.y.bore(axis(3.3,-19.,19.),c,32);
    for(double x:{1971.,1992.})
        notch(arm.y,rect(x-7.,400.,x+7.,405.,2.3),-18.,18.);
}

void cradle(Set& parts){
    for(bool back:{false,true}){
        auto& tube=member(parts,back?"Back lift tube":"Front lift tube",Chrome,
                           {back?backRod:frontRod,0.,hingeLevel}).y;
        tube.turn({{7.7,191.},{10.85,191.},{11.55,191.8},{11.55,195.},
                   {10.7,196.5},{10.7,561.5},{11.55,563.},{11.55,566.2},
                   {10.85,567.},{7.7,567.}},56);
    }
    // The pressed tray supports the front pad. A real U opening and the
    // spring-and-clip assembly behind it leave the back of the cushion open.
    auto& tray=member(parts,"Plinth",Alloy,{0.,mid,0.});
    tray.z.extrude(roundCorners({{1786.,-115.},{1790.,-147.},{1808.,-177.},{1856.,-193.},
            {1954.,-193.},{2014.,-181.},{2043.,-150.},{2043.,-123.},{2015.,-110.},
            {1993.,-91.},{1984.,-38.},{1984.,38.},{1993.,91.},{2015.,110.},
            {2043.,123.},{2043.,150.},{2014.,181.},{1954.,193.},{1856.,193.},
            {1808.,177.},{1790.,147.},{1786.,115.}},9.,5),410.96,413.26);
    for(double sign:{-1.,1.}){
        for(P c:Poly{{1824.,83.},{1843.,138.},{1915.,146.},{1958.,87.},{1984.,143.}})
            tray.z.bore(axis(4.8,409.,416.),{c.x,c.y*sign},32);
        for(double x:{1830.,1932.}){
            double v=49.*sign;
            notch(tray.z,rect(x-5.7,v-21.,x+5.7,v+21.,4.),408.,417.);
        }
        for(double dy:{103.,125.}){
            double a=dy*sign;
            tray.z.extrude(rect(1848.,a-3.,1917.,a+3.,2.7),412.2,415.46);
        }
    }
    tray.y.extrude(roundCorners({{1786.,412.},{1786.,403.},{1794.,394.},
        {1802.,394.},{1802.,396.},{1795.,396.},{1788.,404.},{1788.,412.}},.86),-113.,113.);
    auto& bar=member(parts,"Cushion rear rail",Graphite,{0.,mid,0.});
    bar.x.extrude(rect(-176.,401.1,176.,408.3,3.3,4),2222.,2236.);
    for(int s:{-1,1}){
        auto& leg=member(parts,s<0?"Inner seatback socket":"Outer seatback socket",Graphite,
                          {0.,mid+s*182.,0.});
        leg.y.extrude(roundCorners({{2210.,402.},{2240.,399.},{2278.,397.},{2300.,405.},
                       {2298.,417.},{2270.,426.},{2241.,415.},{2210.,411.}},3.2),-5.,5.);
        leg.y.bore(axis(7.8,-10.,10.),{2274.,411.},48);
    }
}

// Cross-drive and gantry interpreted from the upside-down, stripped
// driver frame. Both gear housings are open through their working axes.
void traverse(Set& parts){
    V drive{driver,0.,gearHeight};
    auto& motor=member(parts,"Track motor",Alloy,drive).y;
    motor.turn({{4.82,470.},{10.,470.},{10.,472.8},{16.5,472.8},
                {17.7,474.4},{17.7,533.5},{16.55,535.},{7.6,535.},
                {7.6,537.},{4.82,537.}},72);
    for(int n=0;n<2;++n){
        auto& cable=member(parts,n?"Outer travel cable":"Inner travel cable",Brake,drive).y;
        double lo=n?523.:169.,hi=n?589.:486.;
        cable.turn({{0.,lo},{2.95,lo},{3.76,lo+.86},{3.76,hi-.86},{2.95,hi},{0.,hi}},32);
        auto& mount=member(parts,n?"Outer track saddle":"Inner track saddle",Black,drive);
        double a=n?539.:458.;
        mount.y.extrude(rect(-17.6,-19.,17.6,18.,6.5,5),a,a+9.);
        mount.y.bore(axis(5.,a-2.,a+11.),{},40);
        for(double x:{-10.,10.})
            mount.y.bore(axis(2.2,a-2.,a+11.),{x,-12.},24);
    }
    auto& lead=member(parts,"Motor connector",Seal,drive).y;
    lead.extrude(rect(-27.,-12.,-18.6,9.,2.5),477.,502.);
    notch(lead,rect(-25.,-10.,-20.6,7.,1.),485.,504.);
    for(bool rear:{false,true}){
        auto& web=member(parts,rear?"Rear motor truss":"Leading motor truss",Graphite,
                         {driver+(rear?12.8:-12.8),0.,gearHeight}).x;
        web.extrude(rect(-457.,-11.5,-193.,11.5,3.),-2.,2.);
        for(int n=0;n<16;++n){
            double c=-205.-15.9*n,sign=n%2?-1.:1.;
            Poly aperture{{c-11.,-7.65*sign},{c+11.,-7.65*sign},{c,7.65*sign}};
            notch(web,roundCorners(aperture,1.3,3),-4.,4.);
        }
        auto& arm=member(parts,rear?"Back gantry end":"Front gantry end",Graphite,
                         {driver+(rear?12.8:-12.8),0.,gearHeight}).x;
        arm.extrude(rect(-565.,-10.,-549.,10.,2.4),-2.,2.);
        arm.bore(axis(4.5,-5.,5.),{-557.,0.},40);
    }
    // Front drive on its own pierced saddle, offset from the network of
    // cushion wires. Only a donor shape. Wiring and load are unresolved.
    auto& lift=member(parts,"Cushion motor",Chrome,{1932.,0.,384.5}).y;
    lift.turn({{0.,424.},{8.,424.},{8.,428.},{17.,428.},{18.,429.4},{18.,489.},
               {16.,491.},{10.,491.},{10.,495.},{5.,497.},{5.,509.},{0.,509.}},56);
    auto& cover=member(parts,"Cushion drive cap",Graphite,{1932.,0.,384.5}).y;
    cover.turn({{0.,409.},{14.,409.},{17.,412.},{17.,427.},{9.,427.},
                {9.,422.5},{0.,422.5}},48);
    auto& cleat=member(parts,"Cushion motor band",Brake,{1932.,0.,384.5}).y;
    cleat.extrude(roundCorners({{-30.,25.},{-30.,21.},{-20.,19.},{-20.8,0.},
             {-19.,-10.},{-11.,-19.},{0.,-21.5},{11.,-19.},{19.,-10.},{20.8,0.},
             {20.,19.},{30.,21.},{30.,25.}},2.5),452.,463.);
    cleat.bore(axis(19.,450.,466.),{},72);
    notch(cleat,rect(-15.,10.,15.,28.,2.),450.,466.);
    auto& housing=member(parts,"Seat controller",Black,{1934.,326.,385.});
    housing.z.extrude(rect(-22.,-65.,22.,65.,5.),-16.,15.);
    notch(housing.z,rect(-19.7,-62.7,19.7,62.7,4.),-13.7,17.);
    for(double y:{-39.,4.,40.})
        notch(housing.x,rect(y-12.,-9.,y+12.,7.,1.3),18.,25.);
    auto& lid=member(parts,"Seat controller cover",Graphite,{1934.,326.,385.}).z;
    lid.extrude(rect(-22.,-65.,22.,65.,5.),15.8,19.6);
    for(double x:{-15.,15.})for(double v:{-53.,53.})lid.bore(axis(2.42,13.,22.),{x,v},24);
}


// Four bent springs and three separate moulded transverse ties visible
// ahead of the rear cross tube. Use a flat wire with rounded turns. The
// dimensions include an inspection gap for every removable keeper.
void hammock(Set& parts){
    for(int side:{-1,1}){
        for(bool wide:{false,true}){
            std::string s=(side<0?"Inner ":"Outer ");
            s+=wide?"edge ":"centre ";
            const double a=wide?144.:51.,end=wide?138.:49.;
            const double h=wide?-37.:39.;
            const double first=wide?2045.:1991.;
            Poly wire{{first,-a},{2085.,-a},{2085.,-a-h},{2145.,-a-h},
                      {2145.,-end},{2232.,-end}};
            for(auto& p:wire)p.y*=side;
            auto& spring=member(parts,s+"squab wire",Brake,{0.,mid,0.}).z;
            spring.extrude(roundCorners(p2::stroke(wire,2.65),7.,6),409.21,411.84);

            double y=mid+side*end;
            auto& lock=member(parts,s+"rear keeper",Sill,{2229.,y,0.});
            lock.y.extrude(roundCorners({{-10.,397.8},{-10.,413.7},{6.,413.7},{9.5,411.},
                        {9.5,397.8},{-4.,397.8},{-4.,400.2},{7.85,400.2},{7.85,409.},
                        {-7.85,409.},{-7.85,397.8}},.78,3),-3.55,3.55);
            notch(lock.y,rect(-13.,408.82,4.1,412.45,.51),-2.16,2.16);
            auto& retainer=member(parts,s+"tray ferrule",Graphite,{first,mid+side*a,0.}).y;
            retainer.extrude(roundCorners({{-13.,406.5},{12.,406.5},{12.,415.35},{-13.,415.35},
                               {-13.,414.05},{-.1,414.05},{-.1,410.2},{-13.,410.2}},.4),-4.,4.);
            notch(retainer,rect(-.7,408.56,14.,412.48,.6),-2.15,2.15);
        }
    }
    for(int i=0;i<3;++i){
        double start=2068.+52.*i,w=i==1?126.:156.;
        auto& strip=member(parts,"Suspension tape "+std::to_string(i+1),Alloy,{start,mid,0.});
        auto& tie=strip.z;
        tie.extrude(rect(-9.,-w,9.,w,4.),412.66,414.61);
        for(int k=-3;k<=3;++k){
            double c=31.*k;
            notch(tie,rect(-4.,c-7.,4.,c+7.,3.7),411.,417.);
        }
        for(double side:{1.,-1.}){
            for(double dy:{i==1?90.:i==2?49.:51.,i==1?107.:i==2?138.:144.}){
                double y=dy*side;
                tie.extrude(rect(-7.,y-4.5,7.,y+4.5,1.),406.54,413.91);
                notch(strip.x,rect(y-2.05,408.52,y+2.05,412.53,.65),-10.,10.);
            }
        }
    }
}

} // namespace
bool moves(std::string_view label){
    if(label.ends_with(" R")||label.ends_with(" L"))label.remove_suffix(2);
    // Floor attachment, fixed half of each drive, and B-post trim.
    for(auto suffix:{" floor bridge"," bridge carpet"," seat nut"," seat shoe"," track screw",
                     " slide"," glide"," spindle eye"," travel spindle"})
        if(label.ends_with(suffix))return false;
    if(label.starts_with("Post belt "))return false;
    for(auto fixed:{"Belt end","Belt guide","Shoulder slot","Belt adjuster","Gold webbing","Latch sleeve","Latch plate"})
        if(label==fixed)return false;
    return true;
}
void slots(const std::string& name,std::vector<openings::Slot>& list){
    if(name!="Carpet")return;
    const openings::Plane up{{0.,0.,0.},{0.,0.,1.}};
    for(double x:{leading,trailing})for(double h:{-1.,1.}){
        list.push_back({up,rect(x-47.4,h*mid-230.4,x+47.4,h*mid+230.4,2.,3),305.,357.});
    }
}
std::vector<Member> components(){
    Set parts;
    for(bool rear:{false,true})riser(parts,rear);
    for(bool outside:{false,true}){
        channel(parts,outside);
        carrier(parts,outside);
    }
    cradle(parts);
    traverse(parts);
    hammock(parts);
    return parts;
}
void install(Model& m){
    for(auto& p:components())
        m.both("Front seats",p.label,p.finish,
               profile::fromAxes(p.x,p.y,p.z,p.label).Transform(p.frame),Print::Skip,
               p.label=="Inner front lift pin" ?
                   "Estimated flange between lift rail and tube. Assumes aligned rails. No measured fit or strength" :
                   "Inferred front track from a gridded donor and underside views. No surveyed seats or anchor locations");
}
} // namespace p2::tracks
