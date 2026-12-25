#include "tail_catch.hpp"
#include <stdexcept>
#ifdef P2_HAS_STEP
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepOffsetAPI_MakePipe.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <GC_MakeArcOfCircle.hxx>
#include <gp_Circ.hxx>
#endif

namespace p2::tailCatch {
namespace {
using Frame=manifold::mat3x4;
using Parts=std::vector<Piece>;
using profile::axis;
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
constexpr double station=4416.,crown=764.5,half=13.,bend=6.7,wire=3.45,foot=719.;
constexpr double wing=94.,seat=59.;
const Frame world{X,Y,Z,V(0.)};
Frame at(double x,double y,double z){return {X,Y,Z,V{x,y,z}};}
Piece& add(Parts& parts,std::string label,Mat mat,Frame f=world){
    return parts.emplace_back(Piece{std::move(label),mat,f,{},{},{}});
}
void pocket(profile::Recipe& r,Poly p,double from,double to){
    r.cut.push_back({profile::Feature::Extrusion,std::move(p),{},from,to});
}
void bolt(profile::Recipe& r,double face,double end,double radius){
    r.turn({{0.,face-4.9},{5.6,face-4.9},{6.4,face-4.1},{6.4,face},
            {radius,face},{radius,end-.75},{radius-.75,end},{0.,end}},48);
    pocket(r,ellipse({0,0},{2.75,2.75},6),face-5.5,face-2.);
}
void nut(profile::Recipe& r,double radius,double bore,double depth){
    r.extrude(ellipse({0,0},{radius,radius},6),0.,depth);
    r.bore(axis(bore,-1.,depth+1.),{0,0},48);
}
std::string suffix(double y){return y>0.?" R":" L";}

// 32239635 shows the fore-aft staple, a doubled plate, a black
// recessed cup, two stops, four dark seats and long slotted wings.
// These hidden retainers and the load path are working hypotheses.
void receiver(Parts& parts){
    auto f=at(station,0,0);
    auto& base=add(parts,"Sill catch plate",Alloy,f);
    base.zFirst=true;
    base.z.extrude(roundCorners({{-16.6,-124.5},{16.6,-124.5},{16.6,-25.},
        {19.6,-8.},{19.6,8.},{16.6,25.},{16.6,124.5},{-16.6,124.5},
        {-16.6,25.},{-19.6,8.},{-19.6,-8.},{-16.6,-25.}},3.4,5),724.,726.6);
    auto& under=add(parts,"Sill catch doubler",Chrome,f);
    under.z.extrude(roundCorners({{-12.,-54.},{12.,-54.},{12.,-41.},{19.5,-10.},
        {19.5,10.},{12.,41.},{12.,54.},{-12.,54.},{-12.,41.},{-19.5,10.},{-19.5,-10.},{-12.,-41.}},3.,5),
        720.8,723.6);
    auto& cup=add(parts,"Sill catch recess",WheelWell,f);
    cup.z.extrude(rect(-19.8,-63.1,23.74,63.1,6.,7),730.,768.9);
    cup.z.extrude(rect(-20.27,-64.42,24.42,64.42,6.6,7),767.6,769.42);
    for(int i=-7;i<=7;i++)
        cup.z.extrude(rect(23.24,7.25*i-.53,24.46,7.25*i+.53,.34,4),733.,767.95);
    pocket(cup.z,rect(-17.45,-60.5,21.24,60.5,4.8,7),732.6,772.);
    cup.zFirst=true;
    for(double s:{-1.,1.}){
        for(auto* r:{&base.z,&under.z,&cup.z})r->bore(axis(3.99,716.,736.),{s*half,0},48);
        pocket(base.z,rect(-6.95,s*wing-20.15,6.95,s*wing+20.15,2.3,5),722.,728.);
        base.z.extrude(rect(-15.97,s*(wing+6.7)-10.3,-13.38,s*(wing+6.7)+10.3,.66),725.2,737.8);
        // Folded side cheeks behind the black guides on the loose
        // part. The guide stems and their capture are inferred.
        base.y.extrude(roundCorners({{-14.4,725.1},{14.5,725.1},{13.7,745.8},
              {10.6,758.5},{-7.7,762.8},{-14.2,754.6}},2.35,5),s*65.48-.89,s*65.48+.89);
        base.y.bore(axis(3.71,s*65.-2.2,s*65.+2.2),{0.,751.},48);
        auto side=suffix(s);
        auto& clamp=add(parts,"Sill catch bridge washer"+side,Graphite,at(station,s*wing,727.05));
        clamp.z.extrude(rect(-11.4,-11.,11.4,11.,3.),0.,2.2);
        clamp.z.bore(axis(4.59,-1.,3.4),{0,0},48);
        auto& pin=add(parts,"Sill catch screw"+side,Alloy,{X,-Y,-Z,{station,s*wing,729.66}});
        bolt(pin.z,0.,18.4,4.);
        auto& keeper=add(parts,"Sill catch nut"+side,Graphite,at(station,s*wing,713.6));
        nut(keeper.z,8.4,4.52,6.);
        for(double x:{-6.8,6.8}){
            double y=(x>0.?45.25:39.65)*s;
            for(auto* r:{&base.z,&under.z,&cup.z})r->bore(axis(4.2,716.,736.),{x,-y},48);
            auto& rivet=add(parts,std::string("Sill catch ")+(x>0.?"aft":"front")+" ferrule"+side,Graphite,at(station+x,y,0));
            rivet.z.turn({{0,718.3},{4.6,718.3},{5.25,718.88},{5.25,720.42},{3.67,720.42},
                          {3.67,733.02},{5.37,733.02},{5.37,734.21},{4.91,734.8},{0.,734.8}},48);
            // Recess at each dark seat. The real fastening system is obscured.
            rivet.z.bore({{0.,717.4},{3.43,717.4},{3.43,718.35},{2.31,719.47},
                          {2.31,721.43},{0.,721.98}}, {0,0},48);
        }
        cup.y.bore(axis(3.56,s*56.-11.,s*56.+11.),{0.,751.},48);
        auto& stop=add(parts,"Sill catch stop"+side,Seal,{X*s,Y*s,Z,{station,0.,751.}});
        stop.y.extrude(rect(-7.9,-9.,7.9,10.5,3.1),31.6,60.06);
        pocket(stop.x,{{-28.,1.},{-36.7,10.5},{-36.7,14.},{-27.,14.}},-10.,10.);
        stop.y.turn({{0.,59.},{3.05,59.},{3.05,66.82},{4.65,66.82},
                     {4.65,67.93},{3.18,68.9},{0.,65.6}},48);
    }
}
Solid staple(){
    std::vector<V> rail{{station-half,0,foot},{station-half,0,crown-bend-2.}};
    for(double side:{-1.,1.})for(int i=0;i<=20;++i){
        double a=(side<0.?-20.+i:i)*pi/40.;
        rail.push_back({station+side*(half-bend)+bend*std::sin(a),0.,crown-bend+bend*std::cos(a)});
    }
    rail.push_back({station+half,0,crown-bend-2.});
    rail.push_back({station+half,0,foot});
    auto shape=tube(rail,wire,48);
    for(double a:{station-half,station+half}){
        shape=shape+Solid::Cylinder(3.1,5.32,5.32,{48}).Translate({a,0.,717.32});
        shape=shape+Solid::Cylinder(1.94,5.26,5.26,{48}).Translate({a,0.,727.03});
    }
    return shape;
}

// Profiles along X use (-Y,Z). The split cover and stamped cheek
// follow the observed opening. The internal profiles are a static,
// released envelope. No powered linkage or engagement action is implied.
Poly throat(double a,double r,double low){
    Poly hole{{-a,741.},{-a,low-8.},{-r,low},{-r,crown}};
    for(int i=1;i<=20;i++)hole.push_back(P{0.,crown}+polar(r,pi-i*pi/20.));
    hole.push_back({r,low});hole.push_back({a,low-8.});hole.push_back({a,741.});
    return hole;
}
void head(Parts& parts){
    auto& casing=add(parts,"Liftback lock housing",WheelWell);
    casing.y.extrude(roundCorners({{4401.,750.},{4414.8,750.},{4428.,769.},
        {4428.,784.},{4449.8,810.},{4449.8,813.},{4431.,813.},
        {4408.,784.},{4408.,769.}},1.65,5),-38.2,38.2);
    pocket(casing.y,roundCorners({{4404.2,752.7},{4413.5,752.7},{4425.4,770.},
        {4425.4,785.},{4445.8,810.},{4432.3,810.},{4410.55,783.},{4410.55,768.6}},1.,5),-25.8,25.8);
    for(double s:{-1.,1.})
        pocket(casing.x,{{s*26.7,748.},{s*39.5,811.},{s*48.,811.},{s*48.,748.}},4396.,4455.);
    pocket(casing.x,throat(11.8,5.72,759.6),4390.,4452.);
    // The back of the carrier folds up onto the centre of the existing
    // pressing. Its three through fasteners and two tangs match the
    // topology on a stripped gate. The offset at the top is inferred.
    auto& bracket=add(parts,"Liftback lock carrier",Alloy);
    bracket.y.extrude(roundCorners({{4419.45,754.8},{4421.6,754.8},{4431.,768.9},
              {4431.,783.6},{4454.,810.7},{4476.8,810.7},{4476.8,813.25},
              {4452.85,813.25},{4428.6,783.68},{4428.6,769.22}},1.06,5),-26.8,26.8);
    bracket.y.extrude(roundCorners({{4475.57,812.3},{4477.8,812.3},{4477.8,815.8},
        {4492.15,828.9},{4492.15,831.35},{4490.,831.35},{4475.57,818.}},.67,4),-13.8,13.8);
    bracket.x.extrude(rect(-74.,793.,74.,818.,4.4,6),4475.15,4478.06);
    bracket.x.extrude(rect(-16.,813.,16.,822.,1.2),4475.2,4477.9);
    // Bent high ear reaches the aft step without changing the inner skin.
    bracket.x.extrude(rect(-14.,830.25,14.,846.5,2.8),4489.7,4492.4);
    bracket.x.extrude(rect(-14.,827.3,14.,832.,.9),4489.85,4492.15);
    pocket(bracket.x,throat(11.,5.65,759.75),4413.,4450.);
    for(double s:{-1.,1.}){
        bracket.x.extrude(rect(s*16.4-3.75,804.2,s*16.4+3.75,807.6,1.),4476.6,4482.3);
        bracket.x.extrude(rect(s*16.4-3.6,804.5,s*16.4+3.6,810.3,.83),4481.28,4483.4);
        // One slotted and one round seat. Image registration suggests
        // the left slot. Neither handedness nor adjustment range is verified.
        if(s<0.)pocket(bracket.x,rect(seat-5.74,800.92,seat+5.74,809.08,4.075,12),4474.,4479.);
        else bracket.x.bore(axis(4.08,4474.,4479.),{-seat,805.},48);
        bracket.x.bore(axis(2.73,4474.,4479.),{s*seat,814.},40);
        auto side=suffix(s);
        bolt(add(parts,"Liftback lock screw"+side,Chrome,at(0,s*seat,805.)).x,4474.71,4489.24,3.55);
        nut(add(parts,"Liftback lock nut"+side,Alloy,at(4481.38,s*seat,805.)).x,7.35,4.04,6.05);
    }
    bracket.x.bore(axis(4.12,4489.,4493.),{0.,837.85},48);
    bolt(add(parts,"Liftback lock centre screw",Chrome,at(0,0,837.85)).x,4489.28,4503.07,3.55);
    nut(add(parts,"Liftback lock centre nut",Alloy,at(4494.9,0.,837.85)).x,7.35,4.04,6.05);
    // Smooth outer shroud. Two blind sockets retain it at the ends
    // of the same spindles. These hidden details are illustrative.
    auto& cap=add(parts,"Liftback lock cover",WheelWell);
    cap.y.extrude(roundCorners({{4400.3,747.76},{4419.9,747.76},{4426.75,757.1},
        {4428.55,758.18},{4436.63,772.75},{4436.85,782.5},{4457.4,805.6},
        {4458.5,808.12},{4454.86,808.19},{4434.35,784.1},{4434.19,772.8},
        {4422.49,754.55},{4418.6,749.48},{4400.3,749.48}},.83,5),-38.2,38.2);
    for(double side:{-1.,1.})
        pocket(cap.x,{{side*26.9,747.},{side*39.,809.},{side*47.,809.},{side*47.,747.}},4396.,4465.);
    pocket(cap.x,throat(12.2,5.09,759.7),4394.,4466.);
    // Spindle lines remain fixed on the liftback. The fork has a clear
    // exit and an overhead stop. Only the shrouded envelope is observed.
    auto& fork=add(parts,"Liftback lock fork",Graphite);
    fork.x.extrude(roundCorners({{-21.8,783.},{-5.,783.},{8.9,771.},{8.9,757.38},
                  {-10.7,757.38},{-19.,765.},{-22.4,774.}},2.2,6),4412.,4415.82);
    pocket(fork.x,throat(8.3,4.68,761.),4410.,4418.);
    auto& pawl=add(parts,"Liftback lock pawl",Alloy);
    pawl.x.extrude(roundCorners({{8.6,783.25},{21.,783.25},{23.8,773.2},{17.,766.7},
                  {7.6,768.},{4.4,772.7}},2.25,5),4417.1,4421.8);
    for(double s:{-1.,1.}){
        double h=s>0.?775.:776.4,y=s*15.;
        for(auto* r:{&bracket.x,&casing.x,s>0.?&fork.x:&pawl.x})
            r->bore(axis(3.74,4401.,4438.),{-y,h},48);
        cap.x.pin(6.81,4431.46,4435.,{-y,h},48);
        cap.x.bore({{0.,4429.},{3.76,4429.},{3.76,4432.4},{5.76,4432.4},{5.76,4434.61},{0.,4434.61}},{-y,h},48);
        auto& pivot=add(parts,"Liftback lock spindle"+suffix(s),Graphite,at(0.,y,h));
        pivot.x.turn({{0.,4405.5},{4.86,4405.5},{5.32,4405.9},{5.32,4407.6},{3.22,4407.6},
                   {3.22,4432.79},{5.2,4432.79},{5.2,4433.79},{4.59,4434.19},{0.,4434.19}},48);
    }
}
} // namespace
Parts fittings(){
    Parts p;
    p.reserve(40);
    receiver(p);head(p);
    return p;
}
void install(Model& m){
    auto note="Inferred lock and strike. Static released throat. Hidden support, dimensions and fasteners unmeasured";
    for(auto& p:fittings()){
        auto solid=profile::fromAxes(p.x,p.y,p.z,p.label).Transform(p.frame);
        if(solid.Decompose().size()!=1)throw std::runtime_error("Separated "+p.label);
        m.add(p.label.starts_with("Liftback")?"Closure trim":"Cargo",p.label,p.finish,solid,Print::Skip,note);
    }
    m.add("Cargo","Sill catch",Chrome,staple(),Print::Skip,note);
}

void returns(const std::string& name,std::vector<openings::Slot>& pads){
    if(name!="Tailgate latch ledge")return;
    // Local folded flanges on the model ledge. The rear turn enters the
    // existing sheet without reaching the seal or the bumper apertures.
    openings::Plane f({0,0,0},-Y);
    const auto section=roundCorners({{4399.8,720.1},{4453.4,720.1},{4471.2,727.},
        {4468.2,729.75},{4453.3,723.54},{4399.8,723.54}},.79,4);
    for(double y:{-91.,91.})pads.push_back({f,section,y-28.,y+28.});
}
void slots(const std::string& name,std::vector<openings::Slot>& cuts){
    openings::Plane face({0,0,0},X);
    if(name=="Liftback trim panel")
        cuts.push_back({face,rect(-39.,775.,39.,819.7,4.4,7),4440.,4468.});
    if(name=="Liftback inner pressing")
        for(double y:{-16.4,16.4})
            cuts.push_back({face,rect(y-4.74,803.35,y+4.74,808.65,1.18,5),4474.,4488.});
}
void holes(const std::string& name,std::vector<openings::Hole>& cuts){
    if(name=="Tailgate latch ledge")for(double y:{-wing,wing})
        cuts.push_back({{station,y,722.},Z,4.67,6.,48});
    if(name=="Liftback inner pressing"){
        for(double y:{-seat,seat})cuts.push_back({{4479.45,y,805.},X,4.19,5.,48});
        cuts.push_back({{4493.68,0.,837.85},X,4.18,5.,48});
    }
}
#ifdef P2_HAS_STEP
TopoDS_Shape stapleStep(){
    const double h=crown-bend,t=half-bend,q=bend/std::sqrt(2.);
    gp_Pnt a(station-half,0.,foot),b(station-half,0.,h),c(station-t,0.,crown);
    gp_Pnt d(station+t,0.,crown),e(station+half,0.,h),f(station+half,0.,foot);
    BRepBuilderAPI_MakeWire rail;
    rail.Add(BRepBuilderAPI_MakeEdge(a,b).Edge());
    rail.Add(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(b,gp_Pnt(station-t-q,0.,h+q),c).Value()).Edge());
    rail.Add(BRepBuilderAPI_MakeEdge(c,d).Edge());
    rail.Add(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(d,gp_Pnt(station+t+q,0.,h+q),e).Value()).Edge());
    rail.Add(BRepBuilderAPI_MakeEdge(e,f).Edge());
    gp_Circ ring(gp_Ax2(a,gp_Dir(0,0,1)),wire);
    auto rim=BRepBuilderAPI_MakeWire(BRepBuilderAPI_MakeEdge(ring).Edge()).Wire();
    TopoDS_Shape solid=BRepOffsetAPI_MakePipe(rail.Wire(),BRepBuilderAPI_MakeFace(rim).Face()).Shape();
    for(double x:{station-half,station+half}){
        auto head=[&](double z,double radius,double span){
            BRepAlgoAPI_Fuse op(solid,BRepPrimAPI_MakeCylinder(gp_Ax2(gp_Pnt(x,0,z),gp_Dir(0.,0.,1.)),radius,span).Shape());
            if(!op.IsDone()||op.HasErrors())throw std::runtime_error("Sill catch collar");
            solid=op.Shape();
        };
        head(717.32,5.32,3.1);
        head(727.03,5.26,1.94);
    }
    return solid;
}
#endif
} // namespace p2::tailCatch
