#include "gate_hardware.hpp"
#include "p2/linkages.hpp"
#include <stdexcept>

namespace p2::gate {
namespace {
using Frame=manifold::mat3x4;
using Items=std::vector<Piece>;
using profile::axis;
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
constexpr double hingeY=341.;
Frame hinge(){return {X,Y,Z,links::gateAxis+hingeY*Y};}
constexpr double footX=-28.,clearRadius=4.9,seat=-51.3;
constexpr double tabBottom=seat+.24,tabTop=tabBottom+2.;
const V draw=normalize(V{1.,.044,0.});
V foot(){return hinge()[3]+footX*X;}
Frame at(Frame f,V p){
    f[3]+=f[0]*p.x+f[1]*p.y+f[2]*p.z;
    return f;
}
Piece& add(Items& kit,std::string name,Mat color,Frame f){
    return kit.emplace_back(Piece{"Gate "+name,color,f,{},{},{}});
}
void hex(profile::Recipe& r,double radius,double a,double b){
    r.extrude(ellipse({0,0},{radius,radius},6),a,b);
}
void fix(Items& kit,std::string name,Frame f,double head,double end,double nut,double thickness=4.7,double land=6.52){
    // The washer is part of the flanged head. Threads are suppressed.
    auto& screw=add(kit,name+" screw",Brake,f).z;
    screw.turn({{0.,head-1.46},{5.65,head-1.46},{6.55,head-.85},{6.55,head},
                {3.05,head},{3.05,end-.64},{2.4,end},{0.,end}},48);
    hex(screw,5.3,head-4.9,head-.68);
    auto& collar=add(kit,name+" nut",Alloy,f).z;
    collar.pin(land,nut,nut+1.07,{0,0},48);
    hex(collar,std::min(5.62,land-.34),nut+.5,nut+thickness);
    collar.bore(axis(3.38,nut-1,nut+thickness+1),{0,0},48);
}
// One transverse pin, a fork fixed to the roof and a cranked crosspiece
// bolted through the lid. Layout follows loose 31663485/88 and a bare
// gate. Pin diameter, reach, rake, support and fastenings are estimates.
void knuckle(Items& kit){
    auto f=hinge();
    auto put=[&](std::string name,Mat mat)->Piece&{return add(kit,"hinge "+name,mat,f);};
    auto& post=put("support",Paint);post.zFirst=true;
    post.z.extrude(rect(-59.,-24.,8.,24.,4.,5),-53.5,-49.3);
    // Follow the taper and draw of the upper opening flange. Turn the
    // pressed seat about its foot stud, leaving the stud and fork square.
    post.frame=Frame{draw,cross(Z,draw),Z,f[3]-footX*(draw-X)};
    post.y.extrude(roundCorners({{-63.36,-49.88},{-54.,-49.88},{-54.,-52.96},
                    {-59.19,-52.96},{-54.64,-70.12},{-57.99,-70.12}},1.25,5),-22.88,22.88);
    for(double y:{-22.8,20.0})
        post.y.extrude(roundCorners({{-59.67,-52.},{6.,-52.},{1.,-58.6},
                        {-56.08,-68.55}},1.72,5),y,y+2.8);
    // Rebate only the receiving pad. Keep the downturned nose, side
    // gussets and 2.2 of floor under the through hole.
    post.z.cut.push_back({profile::Feature::Extrusion,
        rect(footX-26.,-17.65,footX+15.75,17.65,1.45,5),{},seat,-48.});
    post.z.bore(axis(clearRadius,-56.,-48.),{footX,0.},48);
    auto& clevis=put("fork",Alloy);clevis.zFirst=true;
    clevis.z.extrude(rect(-41.,-15.4,7.,15.4,5.,5),-48.82,-43.2);
    clevis.z.bore(axis(clearRadius,-50.,-41.),{footX,0.},48);
    auto rib=roundCorners({{-14.8,-46.},{5.3,-46.},{5.7,0.},{-5.7,0.},
                  {-8.2,-17.},{-9.,-31.},{-14.8,-40.}},2.,5);
    for(double y:{-14.9,7.45}){
        clevis.y.extrude(rib,y,y+7.45);
        clevis.y.pin(6.4,y,y+7.45,{0.,0.},64);
    }
    clevis.y.bore(axis(3.6,-18.,18.),{0,0},48);
    auto& stud=put("foot screw",Brake);
    stud.z.pin(4.24,-61.55,-42.6,{footX,0.},48);
    stud.z.pin(10.,-42.72,-40.7,{footX,0.},48);
    stud.z.extrude(ellipse({footX,0.},{7.8,7.8},6),-41.5,-36.06);
    auto& nut=put("foot nut",Alloy);
    nut.z.extrude(ellipse({footX,0.},{8.,8.},6),-60.4,-54.02);
    nut.z.bore(axis(4.64,-62.,-52.),{footX,0.},48);
    auto& pin=put("pivot",Chrome);
    pin.y.turn({{0.,-17.2},{4.21,-17.2},{5.21,-16.53},{5.21,-15.33},{3.18,-15.33},
                {3.18,15.33},{5.21,15.33},{5.21,16.57},{4.24,17.21},{0.,17.21}},56);
    auto& lid=put("upper leaf",Alloy);
    lid.y.pin(6.18,-6.97,6.97,{0,0},60);
    lid.y.extrude(roundCorners({{-4.51,-1.},{4.65,2.63},{9.42,-7.},{9.9,-32.07},
            {26.,-32.45},{26.,-34.},{4.86,-34.},{4.62,-11.}},2.65,6),-6.66,6.66);
    lid.y.bore(axis(3.98,-9.,9.),{0,0},48);
    lid.z.extrude(rect(23.,-33.,45.,33.,4.6,5),-33.69,-30.96);
    lid.z.extrude(rect(5.48,-11.4,30.,11.4,3.4,4),-34.1,-31.65);
    for(int sign:{-1,1})lid.z.bore(axis(3.6,-35.,-27.),{30.,-sign*22.},48);
    auto& sleeve=put("upper bush",Graphite);
    sleeve.y.turn({{3.47,-6.68},{3.72,-6.68},{3.72,6.68},{3.47,6.68}},48);
    for(int hand:{-1,1}){
        double y=22.*hand;
        fix(kit,hand<0?"hinge upper inboard":"hinge upper outboard",at(f,{30.,y,0.}),-34.19,-22.38,-28.23);
    }
}

// The liftback drives rise aft. Each cylinder turns about its lower eye.
// The other eye and the male slider turn together about the upper bolt.
// This simple planar pair omits the wiring and the internal screw drive.
Frame mount(bool top){
    auto n=normalize(V{1.,0.,top?-.38:-.315});
    return {n,Y,cross(n,Y),top?links::driveHead:links::driveBase};
}
double offset(bool top){return top?43.:31.;}
void drive(Items& kit){
    const auto foot=links::driveBase,head=links::driveHead;
    auto u=normalize(head-foot),w=cross(u,Y);
    const double span=length(head-foot);
    Frame line{Y,u,-w,foot};
    auto& barrel=add(kit,"drive barrel",Seal,line).y;
    barrel.turn({{5.31,14},{12.5,14},{16.5,21},{16.5,145},{17.2,147},
        {17.2,389},{16.7,391},{15.,391},{15.,158},{0,158},{0,29},{5.31,29}},64);
    auto& guide=add(kit,"drive guide",Graphite,line).y;
    guide.turn({{14.21,380.1},{14.65,380.1},{14.65,391.45},{17.,391.45},{17.,396.},
            {15.5,398.},{14.21,398.}},64);
    auto& rod=add(kit,"drive plunger",Graphite,line).y;
    rod.turn({{0,span-274},{13.6,span-274},{13.6,span-27},
            {14.1,span-26},{14.1,span-23},{12.3,span-21},{10.,span-14},
            {5.31,span-14},{5.31,span-29},{0,span-29}},64);
    for(bool top:{false,true}){
        V p=top?head:foot;
        auto& eye=add(kit,top?"drive top eye":"drive base eye",Seal,
                      Frame{top?-u:u,Y,top?-w:w,p});
        eye.y.turn({{5.18,-10.5},{8.4,-10.5},{11.,-6.3},{12.,-2.8},{12.,2.8},
                    {11.,6.3},{8.4,10.5},{5.18,10.5}},56);
        eye.x.pin(4.9,7.,27.8,{0,0},48);
        const auto f=mount(top);
        std::string name=top?"drive upper ":"drive lower ";
        auto& pin=add(kit,name+"pin",Chrome,f).y;
        pin.turn({{0,-15.9},{6.85,-15.9},{7.45,-14.96},{7.45,-11.14},
                  {4.55,-11.14},{4.55,29.5},{3.63,30.3},{0,30.3}},48);
        auto& clevis=add(kit,name+"clevis",Graphite,f);
        clevis.y.pin(8.36,17.85,22.75,{0,0},56);
        clevis.y.extrude(top?roundCorners({{-8.,-2.},{8.,-2.},{13.5,7.},
             {-13.5,7.}},1.2):roundCorners({{-14.,-17.},{14.,-17.},{8.,1.5},
             {-8.,1.5}},1.2),17.85,22.75);
        clevis.y.bore(axis(5.03,16.5,24.),{0,0},48);
        double a=top?4.35:-22.83,b=top?6.39:-14.55;
        clevis.z.extrude(rect(-23.,top?-51.:-40.,23.,-18.05,4.,6),a,b);
        if(top)clevis.y.bore(axis(8.28,22.27,32.),{0,0},48);
        else{
            // The rain channel is also inclined across the car. Taper the
            // lower mounting pad along local Y, keeping its eye transverse.
            Poly taper{{-43.,-27.},{-14.,-27.},{-14.,-22.61},{-43.,-19.19}};
            clevis.x.cut.push_back({profile::Feature::Extrusion,taper,{},-24.,24.});
        }
        auto& nut=add(kit,name+"retainer",Alloy,f).y;
        hex(nut,7.79,23.26,28.38);
        nut.bore(axis(4.95,22.,30.),{0,0},48);
        for(int sign:{-1,1}){
            // Local Z profile coordinates are X, -Y.
            double x=14.8*sign,d=offset(top);
            // Raised seats bear on the pad clear of the inner return.
            if(top)clevis.z.pin(7.,5.82,8.91,{x,-d},56);
            clevis.z.bore(axis(3.65,a-1.,top?10.:b+1.),{x,-d},48);
            auto s=at(f,{x,d,0});
            if(!top){s[1]=-s[1];s[2]=-s[2];}
            fix(kit,name+(sign<0?"forward":"aft"),s,top?4.:14.1,top?17.6:32.,top?11.:26.05,4.7,6.31);
        }
    }
}
} // namespace
std::vector<Piece> fittings(){
    Items items;
    knuckle(items);drive(items);
    return items;
}
// Estimated integral saddles on the lower rear arch. The local parts
// view shows paired hinges and separate fasteners, not the hidden joint.
// Rise on the aft web, clear the rolled jamb and drop between fork and
// support. Local X follows the support draw, local Z stays vertical.
void returns(const std::string& part,std::vector<openings::Slot>& list){
    if(part!="Rear roof crossmember base")return;
    const auto fold=roundCorners({{-53.32,-43.},{-50.72,-43.},{-50.72,-37.9},
        {-36.6,-37.9},{-19.,tabBottom},{14.8,tabBottom},{14.8,tabTop},
        {-18.33,tabTop},{-36.,-35.85},{-53.32,-35.85}},1.85,5);
    // Turn up both edges across the free span. Taper the cheeks out
    // before the fixed fork and the opposed flanges of the arch.
    const auto edge=roundCorners({{-47.,-36.9},{-36.4,-36.9},{-18.65,tabBottom+1.},
        {-15.2,tabBottom+1.},{-18.6,-44.2},{-35.2,-31.6},{-41.8,-31.6}},1.25,5);
    for(bool left:{false,true}){
        V along=left?mirrorY(draw):draw;
        openings::Plane plane(left?mirrorY(foot()):foot(),cross(along,Z));
        plane.u=along; // Override the end-panel convention on the left.
        plane.v=Z;
        list.push_back({plane,fold,-17.,17.});
        for(double y:{-17.,15.})list.push_back({plane,edge,y,y+2.});
    }
}
void holes(const std::string& part,std::vector<openings::Hole>& list){
    if(part=="Rear roof crossmember base"){
        auto centre=foot()+(.5*(tabBottom+tabTop))*Z;
        for(auto p:{centre,mirrorY(centre)})list.push_back({p,Z,clearRadius,5.,48});
        return;
    }
    bool gate=part=="Liftback inner pressing";
    for(bool left:{false,true}){
        if(!gate&&part!=(left?"Tailgate channel L":"Tailgate channel R"))continue;
        auto hand=[&](V p){return left?mirrorY(p):p;};
        for(int k:{-1,1}){
            if(gate)list.push_back({hand(at(hinge(),{30.,k*22.,-28.})[3]),Z,3.77,8.,48});
            auto f=mount(gate);
            list.push_back({hand(at(f,{k*14.8,offset(gate),gate?10.: -22.})[3]),f[2],3.83,9.,48});
        }
    }
}
void install(Model& m){
    for(const auto& p:fittings()){
        auto part=profile::fromAxes(p.x,p.y,p.z,p.label).Transform(p.frame);
        if(part.Decompose().size()!=1)throw std::runtime_error("Disconnected "+p.label);
        m.both("Hatch linkage",p.label,p.finish,part,Print::Skip,
               "Trial hatch motion. Pivot hardware and locations inferred. No surveyed attachment dimensions");
    }
}
} // namespace p2::gate
