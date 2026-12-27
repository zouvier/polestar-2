#include "door_latch.hpp"
#include "door_run.hpp"
#include "p2/door_check.hpp"
#include "p2/hinges.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2::posts {
namespace {
using profile::Recipe;
using profile::axis;
using Stock=std::vector<Fitting>;
using Frame=manifold::mat3x4;
Frame shifted(Frame m,V v){
    m[3]+=m[0]*v.x+m[1]*v.y+m[2]*v.z;
    return m;
}
void upright(Recipe& r,Poly path,double low,double high){
    for(auto& p:path)p.y=-p.y;
    r.extrude(std::move(path),low,high);
}
void hex(Recipe& r,double radius,double lo,double hi,bool inside=false){
    profile::Feature head{profile::Feature::Extrusion,ellipse({0.,0.},{radius,radius},6),{},lo,hi};
    (inside?r.cut:r.add).push_back(std::move(head));
}
void hinge(Stock& kit,bool rear,bool upper){
    auto support=mount(rear,upper);
    auto local=support.frame();
    std::string label=rear?"Rear ":"Front ",position=upper?"upper ":"lower ";
    auto part=[&](std::string name,Mat mat,bool moving=false,V offset=V(0.))->Fitting&{
        auto id=label+(moving?"door ":"")+position+"hinge "+name;
        return kit.emplace_back(Fitting{id,moving,mat,shifted(local,offset),{},{},{}});
    };
    // Donor leaves have one offset eye beside a single eye on the
    // fixed arm. The hinge axis still goes through support.pin. Keep an
    // annular gap around the post shanks and a separate shouldered bush.
    const double heel=support.heel,base=support.base,pitch=support.pitch;
    const double lift=rear?13.5:11.5;
    const double low=lift-6.8,high=lift+6.8;
    const double split=low-2.7,foot=split-16.;
    auto& fixed=part("arm",Paint);
    double a=heel-pitch*.5,b=heel+pitch*.5;
    fixed.y.extrude(rect(a-11.6,-14.4,b+11.6,14.4,3.45,5),base,base+7.);
    // The crank grows from the end of the mounting strip. This leaves
    // both seats exposed, and the door's folded leading edge can pass
    // over the strip when opened.
    const double neck=b+9.9;
    auto arm=roundCorners({{b+6.2,base+1.2},{b+17.2,base+1.2},
             {b+19.2,base+6.7},{b+19.2,base+14.1},
             {b+21.,base+20.},{7.,-5.},{3.,4.},{-6.6,7.4},
             {neck,base+21.},{neck,base+6.6},{b+6.2,base+6.6}},3.45,6);
    upright(fixed.z,arm,foot,split);
    fixed.z.pin(10.,foot,split,{},64);
    for(double x:{a,b})fixed.y.bore(axis(5.8,base-3.,base+10.),{x,0.},48);
    fixed.z.bore(axis(4.85,foot-3.,split+3.),{},48);
    auto& backing=part("keeper",Graphite).y;
    backing.extrude(rect(a-9.,-12.,b+9.,12.,6.4,7),base-8.5,base-4.4);
    for(double x:{a,b})backing.bore(axis(5.45,base-11.,base-2.),{x,0.},48);
    for(double x:{a,b}){
        V at{x,base,0.};
        std::string side=x<heel?"forward ":"aft ";
        auto& bolt=part(side+"bolt",Graphite,false,at).y;
        bolt.turn({{0.,-18.},{4.,-18.},{4.8,-16.8},{4.8,7.55},{8.45,7.55},
              {8.75,7.9},{8.75,9.1},{8.1,9.55},{0.,9.55}},48);
        hex(bolt,7.85,9.4,14.9);
        auto& nut=part(side+"nut",Chrome,false,at).y;
        hex(nut,8.45,-15.4,-9.);
        nut.bore(axis(5.27,-17.,-8.),{},48);
    }
    auto& spindle=part("spindle",Graphite).z;
    spindle.turn({{0.,foot-2.7},{5.,foot-2.7},{6.5,foot-2.},{6.5,foot-.48},
                  {4.3,foot-.48},{4.3,high+2.22},{7.4,high+2.22},
                  {7.4,high+3.75},{6.65,high+4.2},{0.,high+4.2}},48);
    hex(spindle,6.,high+3.45,high+6.25);
    part("bushing",Brake).z.turn({{4.78,split+.5},{8.4,split+.5},{8.4,low-.46},
               {6.1,low-.46},{6.1,high+.4},{8.4,high+.4},{8.4,high+1.77},{4.78,high+1.77}},48);
    auto& leaf=part("leaf",Paint,true);
    // Broad lobes, recessed square apertures and the centre clearance
    // window are visible in loose MY24 door halves. The actual adjustment
    // range, thicknesses, offsets and screw hardware remain unmeasured.
    constexpr double h=leafHalfPitch;
    auto outline=roundCorners({{7.,-h-14.},{35.,-h-14.},{35.,-28.},{30.4,-22.},
            {30.4,22.},{35.,28.},{35.,h+14.},{7.,h+14.},{7.,27.5},
            {4.5,19.},{4.5,-14.},{7.,-25.5}},11.9,10);
    leaf.x.extrude(outline,15.2,21.2);
    upright(leaf.z,roundCorners({{-2.,-9.},{15.2,-25.},{20.2,-26.},{20.2,3.},
                                  {4.,9.}},3.),low,high);
    leaf.z.pin(10.,low,high,{},64);
    leaf.z.bore(axis(6.7,low-1.,high+1.),{},56);
    auto aperture=[&](Poly loop,double end){
        leaf.x.cut.push_back({profile::Feature::Extrusion,std::move(loop),{},10.,end});
    };
    aperture(rect(10.2,-11.5,22.2,.8,3.,7),24.);
    for(double z:{-h,h}){
        aperture(rect(15.5,z-5.5,26.5,z+5.5,4.1,9),24.);
        aperture(rect(14.,z-7.,28.,z+7.,4.8,9),15.96);
    }
    auto& cleat=part("cleat",Graphite,true);
    auto& keeper=cleat.x;
    keeper.extrude(rect(11.5,-h-9.,30.5,h+9.,4.,5),27.3,31.3);
    for(double z:{-h,h})keeper.bore(axis(4.8,10.,34.),{21.,z},48);
    // The positive-Z ends encounter the curved rear pressing. Two
    // estimated planar reliefs leave the datum faces and bolts fixed.
    if(rear){
        if(upper)leaf.y.cut.push_back({profile::Feature::Extrusion,
            {{21.2,38.},{24.,38.},{24.,52.},{19.1,52.}},{},-39.,4.});
        else cleat.y.cut.push_back({profile::Feature::Extrusion,
            {{26.,33.},{27.3,33.},{29.4,47.},{26.,47.}},{},-34.,-8.});
    }
    for(double z:{-h,h}){
        V at{0.,-21.,z};
        std::string side=z<0?"bottom ":"top ";
        auto& screw=part(side+"screw",Graphite,true,at).x;
        screw.turn({{0.,9.3},{5.55,9.3},{5.88,9.7},{5.88,13.5},{9.2,13.65},
                  {9.2,14.75},{3.95,14.75},{3.95,38.1},{3.1,39.},{0.,39.}},44);
        hex(screw,3.25,8.,12.7,true);
        auto& nut=part(side+"nut",Chrome,true,at).x;
        hex(nut,6.8,31.8,37.);
        nut.bore(axis(4.42,30.,38.),{},40);
    }
}
// The rear saddle lies ahead of the inferred C-post reinforcement.
// Both screws pass the body before the keeper and nuts.
void striker(Stock& kit,bool rear){
    Frame frame=catchFrame(rear);
    auto part=[&](std::string name,Mat finish,double h=0.)->Fitting&{
        std::string title=(rear?"Rear striker ":"Front striker ")+name;
        return kit.emplace_back(Fitting{title,false,finish,shifted(frame,{0.,0.,h}),{},{},{}});
    };
    auto& plate=part("plate",Brake).x;
    const double y=rear?0.:latch::frontScrewY,hole=rear?latch::rearHalfPitch:latch::frontHalfPitch;
    if(rear){
        // 31391833 loose plate and installed RH return. Clip only the
        // outboard corners. Seat relief and bore are estimated envelopes.
        plate.extrude(roundCorners({{21.,-30.},{-10.,-30.},{-23.,-12.},
                                  {-23.,12.},{-10.,30.},{21.,30.}},5.,7),-5.,0.);
        for(double h:{-hole,hole})
            plate.bore({{0.,-8.},{8.52,-8.},{8.52,-5.12},{7.32,-4.35},
                        {7.32,-3.4},{4.18,-3.4},{4.18,2.},{0.,2.}}, {0.,h},48);
    }else{
        plate.extrude(ellipse({0.,0.},{22.,32.},64),-5.,0.);
        for(double h:{-hole,hole})plate.bore(axis(4.18,-8.,2.),{-y,h},40);
    }
    // Locating collars surround the wire ends without moving the feet.
    // Modelled registration only. The real joint detail is unknown.
    for(double leg:{-latch::post,latch::post}){
        plate.turn({{3.93,-7.61},{4.16,-7.84},{4.73,-7.84},{5.05,-7.52},
                    {5.05,-5.63},{5.68,-5.08},{5.72,-4.49},{3.93,-4.49}},64);
        plate.add.back().center={leg,0.};
    }
    auto& seat=part("saddle",Paint);
    if(rear){
        // Underlay between the slotted outer land and the C-post web.
        seat.x.extrude(rect(-18.,-34.,18.,34.,4.,6),1.95,2.95);
    }else{
        Poly profile{{7.3,-21.},{2.7,-21.},{.75,-19.},{.75,24.},{3.,26.},{31.,26.},{33.,24.},
                     {33.,14.},{30.9,14.},{30.9,23.9},{2.85,23.9},{2.85,-18.9},{7.3,-18.9}};
        upright(seat.z,roundCorners(profile,1.56,4),-43.,43.);
    }
    for(double h:{-hole,hole})seat.x.bore(axis(4.36,-2.,6.),{-y,h},40);
    auto& keeper=part("anchor",Graphite).x;
    keeper.extrude(rect(-11.,-32.,13.,32.,4.,5),rear?5.35:3.4,rear?9.05:7.1);
    for(double h:{-hole,hole}){
        // Estimated integral bearing pads follow the two different
        // clear depths to this B post. Keep the screw passages open.
        if(!rear)keeper.pin(6.35,6.4,h<0.?11.:10.4,{-y,h},48);
        keeper.bore(axis(4.18,1.,rear?10.:13.),{-y,h},40);
    }
    for(double h:{-hole,hole}){
        std::string row=h<0.?"bottom ":"top ";
        double from=rear?9.5:14.85,end=from+5.6;
        auto& screw=part(row+"head",Chrome,h);
        screw.frame[3]+=frame[1]*y;
        auto& head=screw.x;
        double recess=rear?1.7:0.;
        head.turn({{0.,-8.9+recess},{4.,-8.9+recess},{6.45,-7.5+recess},
                   {6.45,-5.5+recess},{3.6,-5.5+recess},
                   {3.6,end+1.1},{2.9,end+1.95},{0.,end+1.95}},48);
        hex(head,2.85,-10.,-6.5+recess,true);
        auto& boss=part(row+"nut",Chrome,h);
        boss.frame[3]+=frame[1]*y;
        auto& nut=boss.x;
        if(rear)hex(nut,6.8,from,end);
        else{
            // Present a flat to the roll at the post shoulder.
            Poly flats;
            for(int i=0;i<6;++i)flats.push_back(polar(6.8,(i+.5)*pi/3.));
            nut.extrude(std::move(flats),from,end);
        }
        nut.bore(axis(4.08,from-1.,end+1.),{},40);
    }
    part("loop",Chrome).loopReach=latch::leg(rear);
}
Solid loopShape(double reach){
    const double y=bend+flat;
    Loop stations{{-foot,-y,0.},{-reach+2.,-y,0.}};
    for(int s:{-1,1})for(int i=0;i<=14;i++){
        double a=(14-i)*pi/28.+(s>0?-pi/2.:0.);
        stations.push_back({-reach-bend*std::cos(a),flat*s-bend*std::sin(a),0.});
    }
    stations.push_back({-reach+2.,y,0.});stations.push_back({-foot,y,0.});
    return tube(stations,wire,32);
}
Solid localMesh(const Fitting& piece){
    if(piece.loopReach>0.)return loopShape(piece.loopReach);
    return profile::fromAxes(piece.x,piece.y,piece.z,piece.label);
}
} // namespace
// Front rise estimated from body and door views. X and Y follow
// these reconstructed pressings. Neither station is a measured datum.
Frame catchFrame(bool rear){
    double a=(rear?45.:6.6)*deg,c=std::cos(a),s=std::sin(a);
    return {{c,0.,-s},{0.,1.,0.},{s,0.,c},rear?V{3253.,779.,650.}:V{2392.5+5.*std::tan(6.6*deg),764.,750.}};
}
Stock hardware(){
    Stock result;
    for(bool rear:{false,true}){
        for(bool upper:{false,true})hinge(result,rear,upper);
        striker(result,rear);
        latch::hardware(result,rear);
        stays::hardware(result,rear);
    }
    for(bool rear:{false,true})doorRun::append(result,rear);
    return result;
}
} // namespace p2::posts

namespace p2 {
void addDoorHardware(Model& m){
    for(const auto& p:posts::hardware())
        m.both(p.moving?"Door hardware":"Pillar hardware",p.label,p.finish,
               posts::localMesh(p).Transform(p.frame),Print::Skip,
               p.label.find(" door carrier ")!=std::string::npos?
               "Display estimate. Open jacket and supports. Routing, retention and electrical assignment unknown.":
               "Door articulation study. Brackets, holes, axes and clearances unmeasured");
}
} // namespace p2
