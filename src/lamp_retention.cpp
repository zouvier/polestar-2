#include "lamp_retention.hpp"
#include <cmath>
#include <stdexcept>

namespace p2::pod {
namespace {
using Frame=manifold::mat3x4;
using Parts=std::vector<Piece>;
using Slots=std::vector<openings::Slot>;
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
const Frame car{X,Y,Z,V(0.)};
const char* side(bool left){return left?" L":" R";}
Frame hand(Frame f,bool left){
    if(left)for(int i=0;i<4;++i)f[i]=mirrorY(f[i]);
    return f;
}
Frame at(Frame f,V p){
    f[3]+=f[0]*p.x+f[1]*p.y+f[2]*p.z;
    return f;
}
openings::Plane plane(Frame f,int axis){
    openings::Plane p(f[3],f[axis]);
    p.u=f[axis==0?1:0];
    p.v=f[axis==2?1:2];
    return p;
}
Piece& piece(Parts& out,std::string tag,Mat mat,Frame f,bool left){
    return out.emplace_back(Piece{"Lamp stay "+tag+side(left),mat,hand(f,left),{},{},{}});
}
Poly circle(double r,int n=48){return ellipse({0,0},{r,r},n);}

// US right-hand loose lamp 31108943. Two inserts on the side of the
// deep chamber. Head size follows the 8 mm socket in SHR43001, p.3.
// The MY24 sheet lists two M6x24.7 screws at item 6 without settling
// the total for both lamps. Keep both model stations on each side.
// Hidden geometry is inferred. The body return stays open to the rear.
struct Station { double x,z;const char* tier; };
constexpr Station seats[]={{4410.,853.,"lower"},{4393.,964.,"upper"}};
Frame seat(Station s){return at(car,{s.x,0.,s.z});}
void channel(Slots& v,Frame f,bool cut){
    auto p=plane(f,1);
    if(!cut){
        bool top=f[3].z>900.;
        auto end=[top](double h){return top?11.5-.631*h:19.74-.118*h;};
        v.push_back({p,roundCorners({{-12.4,-15.3},{end(-15.3),-15.3},
                {end(15.3),15.3},{-12.4,15.3}},2.3,4),613.55,616.55});
        // A three-sided draw joins the crosswise land to the inclined
        // channel. The remaining side is open towards the rear.
        double a=top?563.4:528.5,b=top?592.14:541.5;
        v.push_back({plane(f,0),{{a,-12.6},{614.8,-12.6},{614.8,12.6},{b,12.6}},
                     -12.39,-9.84});
        for(double z:{-11.58,11.58}){
            double y=z>0?b:a;
            double foot=top?(z>0?2.45:15.4):(z>0?17.56:20.);
            v.push_back({plane(f,2),{{-11.93,y+.21},{-9.97,y+.21},{foot,614.46},
                         {-11.93,614.46}},z-1.23,z+1.23});
        }
        return;
    }
    v.push_back({p,rect(-10.4,-10.85,58.,10.85,3.,5),507.,613.61});
    v.push_back({p,rect(-17.,-18.2,58.,18.2,1.84,4),616.49,649.});
    v.push_back({p,rect(-3.21,-3.21,57.,3.21,3.2,9),611.,621.});
}
void socket(Slots& v,Frame f,bool cut){
    auto p=plane(f,1);
    if(cut){
        v.push_back({p,circle(4.41),615.,636.3});
        return;
    }
    v.push_back({p,circle(6.67),618.45,634.25});
    // Scalloped radial webs behind the brass-coloured sockets.
    for(double a:{0.,pi*.5,pi,1.5*pi}){
        auto g=Frame{V{std::cos(a),0.,std::sin(a)},f[1],V{-std::sin(a),0.,std::cos(a)},f[3]};
        v.push_back({plane(g,2),{{5.51,619.15},{7.33,619.15},{10.65,630.7},
                     {10.65,632.8},{5.51,632.8}},-1.03,1.03});
    }
}
void bolts(Parts& out,bool left,Station s){
    std::string level=s.tier;
    auto f=seat(s);
    // The lower housing has a backing web at |Y|636.30. Starting a
    // 24.7 shank at the old head would run into it. Keep the original
    // tip, receiver end and channel lands. Put the extra length on the
    // inboard side of the open slot and use the same stack both tiers.
    constexpr double tip=631.94,head=tip-24.7;
    auto& sleeve=piece(out,"insert "+level,Gold,f,left);
    sleeve.y.turn({{3.26,616.81},{5.61,616.81},{5.61,618.16},{4.03,618.16},
        {4.03,632.43},{3.80,633.1},{3.26,633.1}},48);
    // One slotted clip with an inboard guide and an outboard socket.
    // Its narrow web passes through the open throat aft of the shank.
    // Both bores are inspection envelopes. No threads or spring action.
    sleeve.y.turn({{3.40,head+.28},{5.74,head+.28},{6.08,head+.62},
        {6.08,613.28},{3.40,613.28}},48);
    sleeve.y.extrude(rect(3.83,-1.28,5.16,1.28,.32,4),612.64,617.42);
    auto& screw=piece(out,"screw "+level,Graphite,f,left);
    screw.y.turn({{0.,head-1.83},{6.19,head-1.83},{6.67,head-1.23},{6.67,head},
        {3.,head},{3.,tip-.5},{2.5,tip},{0.,tip}},48);
    screw.y.extrude(circle(8./std::sqrt(3.),6),head-6.24,head-1.18);
    screw.y.bore({{0.,head-7.28},{2.81,head-7.28},{2.81,head-6.16},
        {2.28,head-5.64},{0.,head-5.64}},{},32);
}

// Wrap a hollow back around the existing carrier. The local axes are
// across the lamp and towards the lens. The short ledges return to
// the inside of the optical shell without moving the outer guide.
Frame casework(){return {-normalize(X-Y),normalize(X+Y),Z,{4408.,641.,0.}};}
struct Port { P c; double r; const char* name; };
constexpr Port ports[]={{{54.,875.},7.44,"vent lower"},{{54.,955.},7.44,"vent upper"},
                        {{112.,911.},9.24,"lead outlet"}};
void bin(Slots& v,bool left,bool cut){
    auto f=hand(casework(),left);
    if(cut){
        for(auto d:ports)v.push_back({plane(at(f,{d.c.x,0.,d.c.y}),1),circle(d.r),-27.,-19.});
        return;
    }
    v.push_back({plane(f,1),rect(9.9,855.13,99.74,975.16,3.3,5),-23.43,-20.92});
    v.push_back({plane(f,2),{{10.2,-22.98},{99.39,-22.98},{99.39,3.57},
        {90.,5.65},{75.,8.22},{60.,10.22},{45.,10.98},{30.,10.82},{10.2,10.16}},855.29,857.58});
    v.push_back({plane(f,2),{{10.31,-22.89},{99.28,-22.89},{99.28,-3.87},
        {90.,-1.74},{75.,.16},{60.,1.23},{45.,1.33},{30.,.77},{10.31,.56}},972.93,975.07});
    v.push_back({plane(f,0),{{-22.76,855.61},{3.41,855.61},{-1.06,870.},
        {-5.45,892.},{-7.63,911.},{-8.37,944.},{-7.65,960.},{-5.69,970.},
        {-3.94,974.72},{-22.76,974.72}},97.16,99.61});
    // Include the return for the cable exit. It faces a real window
    // already present in the support. Stop at the gland. No loom routing.
    v.push_back({plane(f,1),roundCorners({{95.,889.},{114.,889.},{129.,898.},
        {129.,924.},{114.,933.},{95.,933.}},3.,5),-23.43,-20.92});
    for(double z:{889.2,930.36}){
        double h=z<910.?-5.63:-9.16;
        v.push_back({plane(f,2),{{98.14,-22.87},{114.88,-22.87},{114.88,h-4.42},
           {98.14,h}},z,z+2.25});
    }
    v.push_back({plane(f,0),{{-22.74,897.4},{-15.58,897.4},{-19.22,924.55},
                 {-22.74,924.55}},126.68,128.82});
    // Double webs shallow out as the casing runs into the wing.
    for(double z:{937.8,946.15}){
        v.push_back({plane(f,2),{{97.86,-22.31},{113.,-23.44},{137.,-32.69},
             {163.,-43.7},{184.,-53.07},{184.,-49.64},{163.,-36.48},
             {137.,-22.43},{113.,-12.67},{97.86,-8.71}},z,z+2.2});
    }
    // A shallow relieved perimeter on the back of the raised box.
    for(double z:{861.6,966.}){
        double t=z+(z<900.?-3.63:4.1);
        v.push_back({plane(f,1),roundCorners({{15.,z},{43.,z},{48.,t},
                     {60.,t},{65.,z},{94.,z},{94.,z+1.96},
                     {65.3,z+1.96},{60.3,t+2.},{47.7,t+2.},
                     {42.7,z+1.96},{15.,z+1.96}},.87,3),-26.16,-22.84});
    }
    auto g=hand(car,left);
    v.push_back({plane(g,1),roundCorners({{4382.,848.},{4418.5,841.},{4420.,862.},
          {4403.,896.},{4402.,975.5},{4382.,975.5}},2.6,4),631.35,633.97});
    v.push_back({plane(g,0),{{632.11,845.5},{663.97,845.5},{656.35,851.},{651.99,857.},
        {645.2,878.},{633.01,882.}},4408.1,4410.31});
    v.push_back({plane(g,0),{{632.28,874.},{658.43,874.},{652.23,895.},
        {647.38,924.},{646.94,950.},{647.3,965.},{651.76,975.1},
        {632.28,975.1}},4399.3,4401.52});
    for(double z:{876.,947.}){
        v.push_back({plane(g,2),{{4384.3,632.8},{4384.3,638.8},{4391.,639.1},
                    {4398.6,643.24},{4400.,643.24},{4400.,632.8}},z,z+2.});
    }
}
void vents(Parts& out,bool left){
    for(auto d:ports){
        bool outlet=d.r>8.;
        auto g=at(casework(),{d.c.x,0.,d.c.y});
        auto& a=piece(out,d.name,outlet?Seal:Washer,g,left);
        if(outlet){
            a.y.turn({{4.15,-32.27},{6.2,-32.27},{7.,-30.15},{7.,-26.24},
                {11.65,-26.24},{12.14,-25.84},{12.14,-23.73},{8.91,-23.73},
                {8.91,-20.6},{10.,-20.6},{9.1,-19.15},{4.15,-19.15}},56);
        }else{
            a.y.turn({{0.,-24.62},{6.79,-24.62},{6.79,-25.76},{8.03,-25.76},
                {8.83,-25.01},{8.83,-23.74},{7.12,-23.74},{7.12,-20.61},
                {7.88,-20.61},{7.06,-19.47},{0.,-19.47}},48);
        }
    }
}


// Outboard keyway and mushroom. Reuse the existing open port in the
// quarter pan. Resolve the small press angle at the seat, not the lamp.
Frame guide(){
    V a=normalize(Y+.225*Z);
    return {X,a,cross(X,a),{4198.,712.746,873.}};
}
void keyway(Slots& v,bool left,bool cut){
    auto f=hand(guide(),left);
    if(cut){
        v.push_back({plane(f,1),rect(-30.,-4.6,4.6,4.6,4.58,8),19.,25.});
        return;
    }
    v.push_back({plane(f,1),roundCorners({{-22.,-14.7},{10.,-14.7},{15.,-10.},
          {15.,10.},{10.,14.7},{-22.,14.7}},2.,4),20.24,23.51});
    v.push_back({plane(f,2),{{-21.,21.92},{14.,21.92},{14.,46.64},
            {2.,48.76},{-11.,51.87},{-21.,54.64}},-14.54,-12.28});
    v.push_back({plane(f,2),{{-21.3,22.27},{13.8,22.27},{13.8,43.59},
            {2.,45.37},{-11.,47.93},{-21.3,50.48}},12.32,14.61});
    v.push_back({plane(f,0),{{21.6,-11.4},{45.97,-11.4},{43.48,11.4},{21.6,11.4}},
            12.31,14.87});
}
void button(Parts& out,bool left){
    auto f=guide();
    auto& ferrule=piece(out,"guide bush",Seal,f,left);
    ferrule.y.turn({{3.68,-6.4},{6.32,-6.4},{9.85,-4.23},{9.85,-2.06},{6.65,-2.06},
        {6.65,2.65},{10.76,2.65},{10.76,4.43},{9.05,5.26},{8.18,12.75},
        {7.66,13.55},{3.68,13.55}},56);
    auto& stud=piece(out,"button post",Alloy,f,left);
    stud.y.turn({{0.,-6.13},{2.94,-6.13},{3.38,-5.48},{3.38,13.86},
         {7.38,13.86},{7.38,19.91},{4.06,19.91},{4.06,23.86},
         {8.77,23.86},{8.77,26.51},{7.3,27.96},{0.,27.96}},56);
}

// Long fascia tongues enter separate open throats under the housing.
// Both point across the seam. Open windows preserve a visible root
// and positive registration without prescribing any elastic latch action.
struct Clip {double x,y,slope;};
constexpr Clip rail[]={{4298.,789.4,.49},{4359.,754.,.632}};
Frame clip(Clip c,bool left){
    return hand({normalize(X-c.slope*Y),normalize(Y+c.slope*X),Z,{c.x,c.y,0.}},left);
}
void tongues(Slots& v,Frame f,bool cut){
    auto p=plane(f,2);
    if(cut){
        v.push_back({p,rect(-6.35,-35.46,6.35,-22.36,1.35,4),812.,819.});
        return;
    }
    v.push_back({p,roundCorners({{-10.,-44.3},{10.,-44.3},{12.75,-39.},
            {12.75,-11.},{16.,-5.5},{16.,-1.06},{-16.,-1.06},
            {-16.,-5.5},{-12.75,-11.},{-12.75,-39.}},1.6,4),814.,816.3});
}
void railEnds(Slots& v,Frame f,bool cut){
    auto side=plane(f,0);
    if(cut){
        v.push_back({plane(f,2),{{-6.,-44.},{6.,-44.},{6.,-24.7},{4.,-24.7},
            {4.,-37.1},{-4.,-37.1},{-4.,-24.7},{-6.,-24.7}},810.,814.});
        return;
    }
    // Top lip and lower lip joined by two ribs. The two roots are
    // offset as the pocket sweeps towards the corner.
    for(double a:{-1.,1.}){
        double y=f[3].x<4300.?-30.38:-29.7;
        v.push_back({side,{{-41.,811.42},{-21.,811.42},{-21.,818.6},
             {y+4.,838.94},{y-2.,843.97},{-41.,832.6}},a*14.46-1.06,a*14.46+1.06});
    }
    v.push_back({side,{{-41.4,811.11},{-19.4,811.11},{-19.4,812.92},
                  {-22.,813.51},{-41.4,813.51}},-14.77,14.77});
    // A short nib partly enters the window. The unflexed interface
    // captures the tab, so the cover can carry the loose pod with it.
    v.push_back({side,{{-34.52,813.1},{-34.52,815.67},{-32.72,815.67},
                       {-27.22,813.22}},-3.86,3.86});
    v.push_back({side,{{-41.27,816.79},{-22.,816.79},{-19.1,817.48},
                  {-19.1,819.22},{-41.27,819.22}},-14.91,14.91});
}
// The removable black access trim has a plastic push rivet at the
// leading end (SHR43001, p.3). This split sleeve and plunger are one
// possible capture. Both pass through the same drawn standoff.
Frame access(){
    V n=normalize(V{.289,-.318,.906}),u=normalize(cross(Y,n));
    return {u,n,cross(u,n),{4305.,586.,1033.03}};
}
void lock(Parts& out,bool left){
    auto f=access();
    auto& clip=piece(out,"rivet sleeve",Black,f,left);
    clip.y.turn({{2.22,-17.84},{3.29,-17.84},{4.93,-14.73},{4.92,-13.79},
        {3.87,-13.79},{3.87,.46},{7.94,.46},{7.94,1.58},{7.22,2.16},
        {4.45,2.16},{4.45,1.14},{2.22,1.14}},56);
    // Independent fingers on one collar. The state shown is expanded.
    for(auto size:Poly{{.91,6.},{6.,.91}})
        clip.y.cut.push_back({profile::Feature::Extrusion,
            rect(-size.x,-size.y,size.x,size.y),{},-20.,-4.15});
    auto& pin=piece(out,"rivet core",Graphite,f,left);
    pin.y.turn({{0.,-17.4},{1.44,-17.4},{1.86,-16.31},{1.86,1.48},
                {4.07,1.48},{4.07,2.21},{3.74,2.57},{0.,2.57}},56);
}
void form(const std::string& host,Slots& v,bool cut){
    if(host=="Rear bumper cover"){
        for(bool left:{false,true})for(auto c:rail)tongues(v,clip(c,left),cut);
    }else if(host=="Outer tail lamp carrier R"||host=="Outer tail lamp carrier L"){
        bool left=host.ends_with(" L");
        for(auto s:seats)socket(v,hand(seat(s),left),cut);
        bin(v,left,cut);
        keyway(v,left,cut);
        for(auto c:rail)railEnds(v,clip(c,left),cut);
    }else if(host=="Tailgate channel R"||host=="Tailgate channel L"){
        for(auto s:seats)channel(v,hand(seat(s),host.ends_with(" L")),cut);
        if(cut)v.push_back({plane(hand(access(),host.ends_with(" L")),1),circle(4.27),-18.,2.});
    }else if(host=="Lamp pocket trim R"||host=="Lamp pocket trim L"){
        auto p=plane(hand(access(),host.ends_with(" L")),1);
        if(cut)v.push_back({p,circle(4.27),-14.,2.});
        else v.push_back({p,circle(7.25),-9.19,-1.7});
    }
}
} // namespace
void returns(const std::string& host,Slots& v){form(host,v,false);}
void slots(const std::string& host,Slots& v){form(host,v,true);}
Parts fittings(){
    Parts out;
    for(bool left:{false,true}){
        for(auto s:seats)bolts(out,left,s);
        button(out,left);
        vents(out,left);
        lock(out,left);
    }
    return out;
}
void install(Model& m){
    for(auto& p:fittings()){
        auto solid=profile::fromAxes(p.x,p.y,p.z,p.label);
        if(solid.Decompose().size()!=1)throw std::logic_error("Disconnected "+p.label);
        m.add(p.label.starts_with("Lamp stay rivet ")?"Jambs":"Tail lamps",p.label,p.finish,
            solid.Transform(p.frame),Print::Skip,
            "Outer lamp reconstruction. Registration and hardware inferred. No physical fit data");
    }
}
} // namespace p2::pod
