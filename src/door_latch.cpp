#include "door_latch.hpp"
#include "door_loom.hpp"
#include <cmath>

namespace p2::latch {
namespace {
// A packaging reconstruction. The loose latches show a flared U mouth,
// a pierced metal plate, two upset heads and a larger moulded back.
// There is no verified bolt pattern or interface for the actual doors.
using Frame=manifold::mat3x4;
using Plate=profile::Recipe;
using profile::axis;
using Fitting=posts::Fitting;
using Stock=std::vector<Fitting>;
// Best local gradients on the two digital inner panels near each
// standoff. Lands give both cut levels on that slope with working space.
struct Land {double dy,dz,inside,outside;};
struct Station {const char* label;P yz;Land front,rear;};
constexpr Station stations[]{
    {"upper",{19.6,36.5},{.248,.002,-29.13,-27.63},{.099,.175,-26.78,-25.84}},
    {"inner",{4.2,33.},{.271,0.,-33.12,-31.47},{.077,.200,-28.72,-27.90}},
    {"outer",{23.83,10.},{.252,.006,-28.34,-26.83},{.161,.055,-29.23,-28.09}},
    {"lower",{-4.2,-32.},{.507,-.076,-37.75,-34.54},{.167,-.011,-34.56,-33.42}}};
constexpr P spindle{post,throwArm},stud{8.6,-24.9};
// Local cheek stack from the outside face back toward the shell.
// The arch face passes deeper across the rear lock at initial opening.
constexpr double shank=2.6,bore=3.08,pin=3.15;
bool pressing(const std::string& n){
    return n=="Front door inner pressing R"||n=="Front door inner pressing L"||
           n=="Rear door inner pressing R"||n=="Rear door inner pressing L";
}
Frame native(const std::string& n){
    auto f=posts::catchFrame(n.starts_with("Rear"));
    if(n.ends_with(" L"))for(int i=0;i<4;i++)f[i]=mirrorY(f[i]);
    return f;
}
V at(Frame f,P yz){return f[3]+yz.x*f[1]+yz.y*f[2];}
P sketch(P yz){return {-yz.x,yz.y};}
void plate(Plate& r,Poly yz,double x0,double x1,bool cut=false){
    for(auto& p:yz)p=sketch(p);
    if(cut)r.cut.push_back({profile::Feature::Extrusion,std::move(yz),{},x0,x1});
    else r.extrude(std::move(yz),x0,x1);
}
void drill(Plate& r,P p,double rad,double x0=-55.,double x1=0.){
    r.bore(axis(rad,x0,x1),sketch(p),36);
}
Poly outline(double d){
    return roundCorners({{-11.9+d,-39.5+d},{16.-d,-39.5+d},{21.7-d,-32.2+d},
                 {22.8-d,-14.},{29.7-d,5.5},{30.7-d,14.},{26.9-d,21.},
                 {26.9-d,43.2-d},{-10.5+d,43.2-d},{-11.9+d,23.}},3.,5);
}
// A flared slot, round ended at the outboard leg. local Y,Z
Poly throat(double radius,double lip){
    Poly p{{-18.,-lip},{-10.2,-lip},{1.,-radius},{post,-radius}};
    for(int i=1;i<=18;i++)p.push_back(P{post,0.}+polar(radius,(i-9)*pi/18.));
    p.insert(p.end(),{{1.,radius},{-10.2,lip},{-18.,lip}});
    return p;
}
struct Lock {
    Stock& list;
    Frame frame;
    bool rear;
    Fitting& part(std::string name,Mat finish,P yz={}){
        auto local=frame;
        local[3]=at(frame,yz);
        return list.emplace_back(Fitting{(rear?"Rear door latch ":"Front door latch ")+name,
                    true,finish,local,{},{},{}});
    }
    double depth(double x) const{
        return rear?-18.63+.675*(x+10.48):x-.57-(leg(false)-posts::reach);
    }
    void mouth(){
        // Separate local shut-face pressing with turned sides. This lets
        // the original door draw stand off behind the small receiver.
        auto& shell=part("apron",Paint);
        auto& skin=shell.x;
        plate(skin,outline(0.),-39.9,depth(-10.48));
        plate(skin,outline(1.26),-44.,depth(-11.87),true);
        plate(skin,throat(7.35,10.45),-46.,-8.,true);
        // Trim the rim to follow the existing draw. The rear sheet
        // sweeps toward the arch above the loop.
        double c=rear?-31.2:-30.74,gradient=rear?.17:.38;
        shell.z.cut.push_back({profile::Feature::Extrusion,
            {{-51.,24.},{c-24.*gradient,24.},{c+40.*gradient,-40.},{-51.,-40.}},{},-50.,51.});
        if(rear)shell.y.cut.push_back({profile::Feature::Extrusion,
            {{-51.,-47.},{-41.5,-47.},{-21.12,50.},{-51.,50.}},{},-17.,39.});
        for(auto s:stations)skin.bore(axis(bore,-45.,-8.),sketch(s.yz),42);
        for(auto p:{spindle,stud})skin.bore(axis(5.17,-45.,-8.),sketch(p),40);

        auto& lip=part("mouth lining",Seal).x;
        plate(lip,throat(7.07,10.01),depth(-11.82),depth(-10.12));
        plate(lip,throat(5.9,9.),-28.,-6.,true);
        plate(lip,rect(-20.,-15.,-10.4,15.),-27.,-8.,true);

        auto& steel=part("fascia",Brake).x;
        plate(steel,outline(1.72),depth(-13.62),depth(-12.13));
        plate(steel,throat(5.53,8.52),-29.,0.,true);
        for(auto s:stations)steel.bore(axis(bore,-32.,-9.),sketch(s.yz),46);
        for(auto p:{spindle,stud})steel.bore(axis(pin+.19,-32.,-9.),sketch(p),46);
        // The far cheek also carries the journal. Leave a clear path
        // for the entire wire bend behind the fork, not just the leg.
        auto& back=part("reaction plate",Graphite).x;
        plate(back,outline(1.84),depth(-18.68),depth(-17.28));
        plate(back,throat(6.6,9.4),-29.,0.,true);
        for(auto s:stations)drill(back,s.yz,bore);
        for(auto p:{spindle,stud})drill(back,p,pin+.19);
    }
    void jaws(){
        // Fork cheeks curl around the leg in the closed pose. An open
        // slot on the lower edge lets it leave the yoke during swing.
        Poly claw=roundCorners({{2.4,-3.5},{2.4,5.4},{4.5,15.8},{6.4,19.2},
                       {12.,21.2},{17.2,19.},{19.4,12.5},{20.,-2.8},
                       {16.1,-4.4},{7.,-4.4}},1.8,5);
        auto& fork=part("fork",Sill).x;
        plate(fork,claw,depth(-16.94),depth(-13.96));
        Poly gap{{post-5.92,-6.},{post-5.16,-.35},{post-5.16,.0}};
        for(int i=1;i<=20;++i)gap.push_back(P{post-.4,0.}+polar(4.76,(20-i)*pi/20.));
        gap.insert(gap.end(),{{post+4.36,-.35},{post+5.3,-6.}});
        plate(fork,gap,-27.,-12.,true);
        drill(fork,spindle,pin+.23);

        // Secondary abutment. No pawl actuation or internal drive train.
        auto& shoe=part("buffer",Seal).x;
        plate(shoe,roundCorners({{2.,-28.},{3.5,-16.},{11.,-10.},{14.,-8.9},
                {17.6,-11.7},{15.1,-24.4},{12.,-30.},{4.6,-30.}},2.2,5),depth(-16.9),depth(-13.99));
        drill(shoe,stud,pin+.23);
        for(auto p:{spindle,stud}){
            auto& head=part(p.x==post?"pivot":"buffer stud",Alloy,p).x;
            Poly section{{0.,-19.95},{3.9,-19.95},{4.44,-19.51},{4.44,-18.95},{pin,-18.95},
                         {pin,-11.9},{4.65,-11.9},{4.65,-10.89},{3.81,-10.36},
                         {1.58,-10.36},{1.15,-10.8},{0.,-10.8}};
            for(auto& v:section)v.y=depth(v.y);
            head.turn(std::move(section),42);
        }
    }
    void carrier(){
        // A stepped hollow throat carrier goes through the door sheet
        // and registers within the rear return. Its outboard wall is
        // relieved beyond the wire, leaving an open side to the jamb.
        auto& bridge=part("bridge",Sill).x;
        plate(bridge,rect(-5.94,-18.35,17.45,21.58,2.72,6),-45.94,depth(-19.02));
        plate(bridge,rect(-4.,-19.84,14.,-17.89,.74,4),-45.77,-44.48);
        plate(bridge,rect(-3.,20.87,14.,23.18,.7,4),-45.81,-44.49);
        plate(bridge,rect(-4.24,-16.65,15.75,19.88,1.4,5),-47.,-18.,true);
        plate(bridge,rect(-7.8,-8.5,19.,8.6,1.1,4),rear?-36.55:-30.68-(leg(false)-posts::reach),-18.,true);
        drill(bridge,spindle,4.96);

        auto& bed=part("receiver",Brake).x;
        auto edge=outline(1.73);
        // Clear the tighter inside fold at the raised front receiver.
        if(!rear)for(auto& p:edge)if(p.x<0.)p.x*=.84;
        plate(bed,std::move(edge),-42.18,-40.88);
        plate(bed,rect(-6.3,-18.71,17.81,21.94,3.08,6),-46.,-39.,true);
        for(auto s:stations)drill(bed,s.yz,bore);

        // Hollow control envelope and a separate snap-on back. Their
        // seams and proportions are visual approximations only.
        auto outline=[](double d){
            return roundCorners({{-10.23+d,-48.+d},{-8.+d,-54.+d},{11.3-d,-54.+d},
                         {15.4-d,-43.+d},{24.4-d,-40.+d},{24.4-d,-9.},
                         {31.8-d,4.},{31.8-d,21.},{26.9-d,27.},{26.9-d,46.-d},
                         {19.-d,48.-d},{13.-d,55.-d},{-7.2+d,55.-d},{-10.23+d,51.-d}},3.45,5);
        };
        auto& shell=part("case",Sill).x;
        plate(shell,outline(0.),-56.92,-42.45);
        plate(shell,outline(1.75),-58.,-44.14,true);
        plate(shell,rect(-6.35,-18.76,17.86,21.99,3.13,6),-46.7,-41.,true);
        // The mounting flange carries the receiver holes. The rear
        // lips on the bridge return inside this shell.
        for(auto s:stations){
            drill(shell,s.yz,5.02,-51.5,-44.21);
            drill(shell,s.yz,bore,-47.,-41.);
        }
        auto& lid=part("back cover",Graphite).x;
        plate(lid,outline(.17),-58.73,-57.21);
        plate(lid,rect(-6.,-16.,15.,20.,3.4,6),-59.8,-58.);
        // Short locating tangs on the inside of the joint.
        for(double z:{-26.,12.,34.})
            plate(lid,rect(-8.09,z-4.,-6.35,z+4.,.51,3),-57.64,-53.17);
        plate(lid,rect(22.82,7.2,29.4,16.8,1.,3),-57.73,-54.31);
        plate(lid,rect(25.02,6.6,27.44,18.1,.44,3),-57.11,-53.8,true);
        for(double z:{-37.,-30.,-23.,27.,34.,41.})
            plate(lid,rect(-5.,z-.74,19.,z+.74,.59,4),-60.34,-58.15);
        // The socket's locating skirt enters a separate aperture. No
        // pin assignment, harness or control components are inferred.
        plate(lid,rect(2.,-11.55,10.6,14.85,2.,6),-62.,-55.,true);
        for(P p:{P{19.05,-10.48},P{19.25,17.39}})
            lid.bore(axis(1.52,-61.,-55.),sketch(p),28);
        auto& socket=part("socket",Black).x;
        plate(socket,rect(1.,-12.2,11.6,15.5,2.75,6),-68.4,-60.12);
        plate(socket,rect(2.34,-11.19,10.26,14.49,1.77,6),-60.9,-55.7);
        plate(socket,rect(2.48,-10.75,10.12,14.05,1.44,5),-70.,-61.7,true);
        plate(socket,rect(10.92,-7.,13.3,2.,.74,4),-66.4,-61.58);
        plate(socket,rect(4.95,-8.1,5.93,11.4,.45,4),-64.12,-61.21);
        // A rolled ear beside the socket, suggested by the steel
        // carrier on loose units. Its receiving cable remains unknown.
        auto& ear=part("guide",Alloy);
        plate(ear.x,roundCorners({{16.6,-13.5},{21.,-13.5},{26.,-6.4},{26.,17.8},
                        {25.,20.6},{17.,20.6},{15.8,16.8}},1.6,4),-60.28,-59.02);
        plate(ear.x,rect(18.55,-7.4,23.,14.7,1.9,5),-62.,-58.,true);
        for(P p:{P{19.05,-10.48},P{19.25,17.39}})
            ear.x.pin(1.23,-59.72,-54.46,sketch(p),24);
        ear.y.extrude(roundCorners({{-70.4,8.5},{-69.6,3.},{-65.,-4.6},{-59.3,-4.6},
                        {-59.3,18.3},{-70.4,18.3}},1.72,4),24.14,25.61);
        ear.y.cut.push_back({profile::Feature::Extrusion,
                       rect(-73.,9.,-63.14,14.6,1.6,4),{},23.,27.});
    }
    void seats(Station s){
        // Turn each sleeve, then trim the end obliquely to the door.
        // Align local Y with the surface gradient so one sketch suffices.
        auto [dy,dz,inner,outer]=rear?s.rear:s.front;
        double slope=std::hypot(dy,dz);
        V y=(frame[1]*dy+frame[2]*dz)/slope;
        for(bool aft:{false,true}){
            auto& seat=part(std::string(s.label)+(aft?" face seat":" backing seat"),Alloy,s.yz);
            seat.frame[1]=y;
            seat.frame[2]=cross(frame[0],y);
            // Short projection outside a stepped through bore. Along
            // local Z the plane has coordinates X and minus Y.
            double l=aft?outer-4.:-40.61,h=aft?depth(-18.68)-.24:inner+4.;
            double stop=aft?outer:inner,waste=aft?-52.:-15.;
            seat.x.turn({{2.93,l},{4.32,l},{4.32,h},{2.93,h}},36);
            Poly trim{{waste,-6.},{stop+6.*slope,-6.},{stop-6.*slope,6.},{waste,6.}};
            seat.z.cut.push_back({profile::Feature::Extrusion,trim,{},-6.,6.});
        }
    }
    void clamps(){
        for(auto s:stations){
            seats(s);
            auto p=s.yz;
            std::string id=s.label;
            auto& screw=part(id+" screw",Brake,p).x;
            double face=depth(-10.48)+.21,top=face+(rear?.96:1.89);
            screw.turn({{0.,-49.97},{2.11,-49.97},{shank,-49.25},{shank,face},{4.61,face},
                        {4.61,top-.42},{4.02,top},{0.,top}},40);
            screw.cut.push_back({profile::Feature::Extrusion,ellipse({0.,0.},{2.,2.},6),{},top-1.67,top+1.});
            auto& clamp=part(id+" bush",Alloy,p).x;
            clamp.turn({{2.91,depth(-16.99)},{3.74,depth(-16.99)},{3.74,depth(-13.92)},
                        {2.91,depth(-13.92)}},40);
            auto& nut=part(id+" anchor",Brake,p).x;
            nut.turn({{2.85,-48.77},{4.,-48.77},{4.63,-48.12},{4.63,-44.52},{2.85,-44.52}},40);
        }
    }
};
} // namespace

void hardware(std::vector<posts::Fitting>& out,bool rear){
    Lock lock{out,posts::catchFrame(rear),rear};
    lock.mouth();
    lock.jaws();
    lock.carrier();
    lock.clamps();
    loom::branch(out,rear);
}
void piercings(const std::string& name,std::vector<openings::Hole>& out){
    if(!pressing(name))return;
    auto f=native(name);
    for(auto s:stations)out.push_back({at(f,s.yz)-f[0]*30.,f[0],3.36,13.,40});
}
void window(const std::string& name,std::vector<openings::Slot>& out){
    if(!pressing(name))return;
    auto f=native(name);
    openings::Plane plane(f[3],f[0]);
    auto loop=rect(-6.52,-18.94,18.04,22.17,3.31,6);
    if(name.ends_with(" L"))for(auto& p:loop)p.x=-p.x;
    out.push_back({plane,std::move(loop),-44.,-17.});
}
} // namespace p2::latch
