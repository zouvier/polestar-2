#include "bonnet_catch.hpp"
#include <cmath>
#include <stdexcept>
#ifdef P2_HAS_STEP
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepOffsetAPI_MakePipe.hxx>
#include <GC_MakeArcOfCircle.hxx>
#include <gp_Circ.hxx>
#include <TopoDS_Face.hxx>
#include <TopoDS_Wire.hxx>
#endif

namespace p2::bonnetCatch {
namespace {
using Frame=manifold::mat3x4;
using Parts=std::vector<Piece>;
using profile::axis;
using profile::Recipe;
// Right lock frame follows the existing deck and initial path. X aft,
// Y outboard, Z toward the lid. All stations and interfaces estimated.
const V U=normalize(V{std::sqrt(1.-.16*.16),0.,.16}),Y{0.,1.,0.},W=cross(U,Y);
const V O{366.75,425.,787.8};
V point(double x,double y,double z){return O+x*U+y*Y+z*W;}
Frame at(double x=0.,double y=0.,double z=0.){return {U,Y,W,point(x,y,z)};}
Piece& part(Parts& kit,std::string label,Mat finish,Frame frame=at()){
    return kit.emplace_back(Piece{std::move(label),finish,frame,{},{},{}});
}
void pocket(Recipe& r,Poly p,double a,double b){
    r.cut.push_back({profile::Feature::Extrusion,std::move(p),{},a,b});
}
void screw(Recipe& r,double head,double end,double radius){
    double d=head<end?1.:-1.;
    r.turn({{0.,head-d*4.5},{5.38,head-d*4.5},{6.12,head-d*3.87},{6.12,head},
            {radius,head},{radius,end-.63*d},{radius-.62,end},{0.,end}},48);
    pocket(r,ellipse({},{2.68,2.68},6),std::min(head-d*5.,head-d*1.9),std::max(head-d*5.,head-d*1.9));
}
// The lower support sheets remain intact. Seat the case on a tangent
// land, with a seam. Neither the joining method nor the lands are known.
Piece& seat(Parts& p,std::string label,double x,double y,double dx,double dy,
            double face,double outer,double r,double bore,bool upper){
    V along=normalize(U*dx+Y*dy);
    auto& s=part(p,label,Brake,{along,cross(W,along),W,point(x,y,0.)});
    auto run=std::hypot(dx,dy)*(r+1.);
    double lim=face+(upper?1.:-1.)*4.;
    s.z.pin(r,std::min(outer,lim),std::max(outer,lim),{},64);
    if(bore>0.)s.z.bore(axis(bore,std::min(outer,lim)-1.,std::max(outer,lim)+1.),{},56);
    pocket(s.y,{{-r-1.,face-run},{r+1.,face+run},{r+1.,lim},{-r-1.,lim}},-r-1.,r+1.);
    return s;
}

constexpr double half=24.5,top=20.9,bottom=-33.6,bend=7.2,wire=3.43,stemR=3.16,stem=39.;
Solid loop(){
    std::vector<V> rail;
    for(int i=0;i<4;++i){
        double x=(i==0||i==3)?half-bend:bend-half;
        double z=(i<2)?top-bend:bottom+bend;
        for(int j=0;j<=24;++j){
            auto a=(i+j/24.)*.5*pi;
            rail.push_back(point(x+bend*std::cos(a),0.,z+bend*std::sin(a)));
        }
    }
    auto pin=cylinderY(stemR,top+1.,stem,0.,0.,56).Rotate(90.).Transform(at());
    return tube(rail,wire,56,true)+pin;
}

// 32219364 and 31688397 show a closed wire and opposing ears.
// The centre stem, lugs and end pins are visible. Fold sections,
// internal joints and seating lands are inferred. No independent action.
const double b=.11,a=std::sqrt(1.-b*b);
const V back=a*U+b*W,normal=cross(back,Y);
Frame base(double x=0.,double y=0.,double z=0.){
    return {back,Y,normal,point(0.,y,33.)+x*back+(29.+z)*normal};
}
void upper(Parts& p){
    // 32219364 RH and 31688397 LH show a diagonal base, forward
    // slot, end pivots and a central stem. The two plates move
    // together in this study. No spring, cable or actuator implied.
    auto& saddle=part(p,"Hood striker saddle",Brake,base());
    saddle.zFirst=true;
    saddle.z.extrude(rect(-71.,-18.4,59.,18.4,3.),-2.5,0.);
    for(double x:{-27.,25.})
        pocket(saddle.z,rect(x-8.,-6.5,x+8.,6.5,1.8),-4.,1.);
    for(double s:{-1.,1.}){
        bool front=s<0.;
        auto [x,y]=strikerFixings[front?0:1];
        std::string tag=front?"front":"rear";
        saddle.z.extrude(rect(x-9.5,std::min(-13.*s,-45.5*s),x+9.5,std::max(-13.*s,-45.5*s),8.5),-2.5,0.);
        if(front){
            for(double d:{-1.45,1.45})
                saddle.z.bore(axis(3.71,-4.,1.),{x+d,-y},48);
            pocket(saddle.z,rect(x-1.45,-y-3.71,x+1.45,-y+3.71),-4.,1.);
        }else saddle.z.bore(axis(3.71,-4.,1.),{x,-y},48);
        screw(part(p,"Hood striker "+tag+" screw",Graphite,base(x,y)).z,-2.76,9.25,3.09);

        // A flanged receiving nut sits on the far face of the pressing.
        // Both ears now pass their screws through the actual inner wall.
        // The fastener form, running clearance and retention are illustrative.
        auto& pad=part(p,"Hood striker "+tag+" seat",Brake,base(x,y)).z;
        pad.pin(8.,1.94,3.62,{},64);
        pad.extrude(ellipse({0.,0.},{6.55,6.55},6),3.22,8.16);
        pad.bore(axis(3.48,-1.,10.),{},56);
        saddle.y.extrude(roundCorners({{-46.,-1.},{-46.,-14.},{-39.,-23.},{-31.,-23.},{-21.,-12.},
                  {32.,-12.},{45.,-30.8},{58.1,-30.8},{58.1,-1.}},2.3),s*17.4-1.1,s*17.4+1.1);
    }

    auto& tray=part(p,"Hood striker carrier",Brake,base());
    tray.zFirst=true;
    tray.z.extrude(rect(-76.,-14.7,39.,14.7,14.),-29.,-26.5);
    tray.z.bore(axis(11.2,-31.,-25.),{-62.,0.},64);
    tray.z.bore(axis(5.98,-31.,-25.),{},64);
    tray.y.extrude(roundCorners({{34.,-26.5},{38.,-26.5},{45.,-29.6},{56.,-29.6},
                      {56.,-31.9},{44.,-31.9},{37.,-29.},{34.,-29.}},1.),-14.8,14.8);
    for(double s:{-1.,1.}){
        tray.y.extrude(roundCorners({{-46.,-28.},{-46.,-24.},{-38.,-10.8},{-30.,-10.8},
                  {-18.,-23.},{35.,-23.},{48.,-18.8},{58.,-18.8},{58.,-30.8},{46.,-30.8},
                  {37.,-28.}},1.8),s*14.4-1.12,s*14.4+1.12);
    }
    auto& collar=part(p,"Hood striker stem insert",Alloy,base()).z;
    collar.turn({{4.16,-30.75},{7.5,-30.75},{7.5,-29.3},{5.58,-29.3},
                 {5.58,-26.2},{7.5,-26.2},{7.5,-24.65},{4.16,-24.65}},64);
    for(double s:{-1.,1.}){
        double x=s<0.?-34.:52.,z=s<0.?-17.:-25.;
        for(auto* plate:{&saddle,&tray})
            plate->y.bore(axis(3.52,-22.,22.),{x,z},48);
        auto& pin=part(p,s<0.?"Hood striker front pin":"Hood striker rear pin",Graphite,base(x,0.,z)).y;
        pin.turn({{0.,-20.75},{4.9,-20.75},{5.32,-20.33},{5.32,-18.81},{3.15,-18.81},
                  {3.15,18.81},{5.32,18.81},{5.32,20.33},{4.9,20.75},{0.,20.75}},48);
    }

    // The guide is independent of the lock. Its retaining surfaces
    // are estimates based on the visible slits, not a mould drawing.
    auto& cover=part(p,"Hood striker cover",Seal,base());
    cover.y.extrude(roundCorners({{-84.,-.12},{-84.,-24.},{-77.,-28.},{-65.,-34.8},
                 {-51.,-34.8},{-43.,-36.8},{-32.,-36.8},{-26.,-34.8},
                 {59.,-34.8},{64.,-28.},{64.,-.12}},2.5),-24.,24.);
    pocket(cover.y,{{-81.75,4.},{-81.75,-22.65},{-76.,-26.},{-65.,-32.35},
                   {-51.,-32.35},{-43.,-34.35},{-32.,-34.35},{-26.,-32.35},
                   {58.,-32.35},{61.75,-27.},{61.75,4.}},-21.65,21.65);
    pocket(cover.z,rect(-34.,-6.45,34.,6.45,5.),-40.,-25.);
    pocket(cover.z,rect(-77.5,-13.8,-46.,13.8,12.),-40.,-24.);
    for(double s:{-1.,1.}){
        double x=s<0.?-63.:16.;
        pocket(cover.z,rect(x-11.,-26.,x+11.,26.,1.8),-3.75,3.);
        pocket(cover.x,rect(s*10.-6.,-8.,s*10.+6.,-4.,.9),-86.,-80.);
        saddle.y.extrude(roundCorners({{-85.,-7.6},{-67.,-7.6},{-67.,-1.},{-70.,-1.},
                      {-70.,-4.4},{-85.,-4.4}},.72,4),s*10.-4.9,s*10.+4.9);
    }
    pocket(cover.x,rect(-6.,-8.,6.,-4.,.9),61.,66.);
    saddle.y.extrude(roundCorners({{55.,-7.6},{65.,-7.6},{65.,-4.4},{58.,-4.4},
                           {58.,-1.},{55.,-1.}},.72,4),-4.9,4.9);
}


struct Ear {const char* tag;double x,y,slot;};
constexpr Ear ears[]={{"outer",-2.,49.,0.},{"aft",24.,-36.,0.},{"forward",-31.,-43.,1.25}};
// 31688338 on a printed grid supplies the three-ear pattern and the
// paired cheek envelope. Mirror the envelope only. The left-hand
// sensor, springs, release linkage and unequal mechanisms are omitted.
void lower(Parts& p){
    auto& lock=part(p,"Latch case",Brake);
    auto& carrier=part(p,"Latch carrier",Graphite);
    carrier.zFirst=true;
    auto& guide=part(p,"Latch pocket",Graphite).z;
    auto& well=part(p,"Hood latch surround",Seal);
    well.zFirst=true;
    // A folded return connects the two cheeks. The throat is open
    // throughout the motion. The fork does not rotate or hold the lid.
    lock.y.extrude(rect(-11.,-46.,11.,-17.,1.8),31.,34.);
    for(double s:{-1.,1.}){
        lock.x.extrude(roundCorners({{-37.,0.},{-37.,-46.},{-16.,-66.},{18.,-66.},
                {40.,-55.},{42.,-6.},{39.,0.}},3.),s*11.-1.14,s*11.+1.14);
    }
    pocket(lock.x,roundCorners({{-9.,4.},{-7.2,-36.5},{-5.2,-42.},{5.2,-42.},{7.2,-36.5},{9.,4.}},3.),-15.,15.);
    lock.z.extrude(rect(-12.,-56.,7.,-27.,5.),-2.36,0.);
    lock.z.extrude(rect(10.,26.,33.,45.,5.),-2.36,0.);
    lock.z.extrude(rect(-39.,28.,-10.,51.,6.),-2.36,0.);
    // Two fixed plates straddling the longitudinal bar.
    auto& jaw=part(p,"Latch jaw",Graphite);
    jaw.x.extrude(roundCorners({{-12.,-38.},{-7.,-49.},{24.,-56.},{36.,-47.},
                {36.,-29.},{22.,-13.},{11.,-8.},{-9.,-22.}},3.),-3.5,3.5);
    pocket(jaw.x,roundCorners({{-8.5,1.},{-5.9,-34.2},{-4.,-40.1},{4.,-40.1},
                {5.9,-34.2},{9.5,1.}},3.),-5.,5.);
    auto& pawl=part(p,"Latch pawl",Black);
    pawl.x.extrude(roundCorners({{-30.,-43.},{-23.,-53.},{-11.,-50.},{-14.,-38.},
                {-11.,-18.},{-21.,-22.}},2.),-2.5,2.5);
    for(double s:{-1.,1.}){
        double y=s*22.,z=s>0.?-38.3:-43.7;
        (s>0.?pawl:jaw).x.pin(6.45,-9.53,9.53,{-y,z},48);
        for(auto* plate:{&lock,s>0.?&pawl:&jaw})
            plate->x.bore(axis(3.75,-15.,15.),{-y,z},48);
        auto& pivot=part(p,s>0.?"Latch outer spindle":"Latch inner spindle",Alloy,at(0.,y,z)).x;
        pivot.turn({{0.,-14.2},{4.78,-14.2},{5.45,-13.6},{5.45,-12.43},{3.37,-12.43},
                    {3.37,12.43},{5.45,12.43},{5.45,13.6},{4.78,14.2},{0.,14.2}},48);
    }

    // The keyed opening belongs to shoulder trim 31688394/95, not
    // to the lock screws. Keep the visible mask and recess separate.
    // The retaining lips are a model split, not a claimed factory seam.
    guide.extrude(rect(-75.15,-35.15,48.15,35.15,15.),5.38,7.34);
    Poly cut=roundCorners({{-74.,-5.},{-69.,-5.},{-69.,-14.},{-61.,-20.},{-56.,-20.},
        {-53.,-28.},{-24.,-28.},{-24.,-33.},{-14.,-33.},{-14.,-28.},{-6.,-28.},
        {4.,-9.},{24.,-9.},{30.,-6.},{32.,0.},{30.,6.},{24.,9.},{4.,9.},
        {-6.,28.},{-14.,28.},{-14.,33.},{-24.,33.},{-24.,28.},{-53.,28.},
        {-56.,20.},{-61.,20.},{-69.,14.},{-69.,5.},{-74.,5.}},2.,4);
    pocket(guide,cut,4.,8.);
    well.z.extrude(rect(-77.7,-38.,51.,38.,17.5),3.71,23.5);
    pocket(well.z,rect(-75.5,-35.5,48.5,35.5,15.3),5.1,7.64);
    pocket(well.z,rect(-74.25,-34.25,47.25,34.25,14.1),7.36,24.);
    pocket(well.z,rect(-72.9,-32.,45.,32.,13.),2.,6.);
    pocket(well.y,{{-81.,22.8},{55.,18.5},{55.,26.},{-81.,26.}},-41.,41.);
    struct Clip {double x,s,top,bottom;};
    for(auto q:{Clip{-54.,1.,18.22,12.08},Clip{-54.,-1.,20.27,14.21},
                Clip{10.,1.,16.28,9.69},Clip{10.,-1.,18.01,11.84}}){
        auto lip=rect(q.x-4.9,-q.s*40.-3.65,q.x+4.9,-q.s*40.+3.65,1.);
        well.z.extrude(lip,q.top,q.top+1.36);
        well.z.extrude(lip,q.bottom-1.36,q.bottom);
    }
    // An estimated local carrier bears the three lugs below the trim.
    auto& plate=carrier.z;
    plate.extrude(roundCorners({{-70.,-53.},{7.,-57.},{7.,-40.},{-16.,-38.5},{-16.,-11.},
                 {-43.,-11.},{-43.,11.},{-16.,11.},{-16.,45.},{16.,45.},{16.,26.},
                 {34.,26.},{34.,54.},{-70.,54.}},3.),-5.3,-2.64);
    for(auto& e:ears){
        plate.pin(6.12,-11.9,-4.5,{e.x,-e.y},48);
        plate.bore(axis(3.42,-13.,0.),{e.x,-e.y},48);
        // Forward inboard hole is elongated across the car on both donors.
        lock.z.bore(axis(3.81,-4.,1.),{e.x,-e.y-e.slot},48);
        if(e.slot>0.){
            lock.z.bore(axis(3.81,-4.,1.),{e.x,-e.y+e.slot},48);
            pocket(lock.z,rect(e.x-3.81,-e.y-e.slot,e.x+3.81,-e.y+e.slot,0.),-4.,1.);
        }
        auto& fastener=part(p,"Latch "+std::string(e.tag)+" screw",Alloy,at(e.x,e.y)).z;
        fastener.turn({{0.,-13.},{2.48,-13.},{3.05,-12.38},{3.05,.26},{6.12,.26},
                       {6.12,1.24},{5.74,1.52},{0.,1.52}},48);
        fastener.extrude(ellipse({},{4.97,4.97},6),1.,3.34);
    }
    // Existing free 330 / 399 opening. The pad at the tie bar is an
    // inferred bearing surface. No changes to either receiving sheet.
    carrier.y.extrude(roundCorners({{-69.,-4.1},{-62.,-4.1},{-62.,-35.},{-35.,-35.},
             {-35.,-43.8},{-69.,-43.8}},1.4),-35.,-17.);
    carrier.y.extrude(roundCorners({{-69.,-4.1},{-63.,-4.1},{-63.,-39.},{-92.,-49.},
             {-104.,-49.},{-104.,-43.},{-94.,-43.},{-69.,-32.}},1.8),-5.,11.);
    plate.bore(axis(8.1,-6.,-2.),{-45.25,26.},56);
    plate.bore(axis(4.12,-46.,-33.),{-45.25,26.},56);
    plate.bore(axis(3.43,-51.,-41.),{-96.,-3.},48);
    auto& shoe=seat(p,"Latch tie seat",-96.,3.,-.178,-.133,-55.08,-49.26,6.5,0.,false);
    shoe.z.pin(3.01,-50.,-40.3,{},48);
    shoe.z.pin(4.18,-41.35,-39.92,{},48);
    seat(p,"Latch bridge bush",-45.25,-26.,-.156,.056,-47.82,-44.07,7.6,4.03,false);
    seat(p,"Latch bridge collar",-45.25,-26.,-.156,.056,-50.78,-57.1,7.4,3.98,true);
    auto& stud=part(p,"Latch bridge screw",Brake,at(-45.25,-26.)).z;
    stud.turn({{0.,-58.1},{3.1,-58.1},{3.58,-57.4},{3.58,-34.72},{6.65,-34.72},
               {6.65,-33.22},{5.63,-32.5},{0.,-32.5}},56);
    stud.extrude(ellipse({},{5.25,5.25},6),-33.5,-29.4);
}
} // namespace

std::vector<Piece> fittings(){
    Parts p;p.reserve(32);
    upper(p);lower(p);
    return p;
}
V barMidpoint(bool left){
    auto p=point(0.,0.,bottom);
    if(left)p.y=-p.y;
    return p;
}
V deckNormal(){return W;}
Frame strikerFrame(double x,double y){return base(x,y);}
void install(Model& m){
    auto note="Paired hood lock study, fixed released fork. Seats, hidden interfaces and dimensions inferred";
    for(auto& p:fittings()){
        auto shape=profile::fromAxes(p.x,p.y,p.z,p.label).Transform(p.frame);
        if(shape.Decompose().size()!=1)throw std::runtime_error("Disconnected "+p.label);
        m.both(p.label.starts_with("Hood striker")?"Hood fittings":"Front compartment",
               p.label,p.finish,shape,Print::Skip,note);
    }
    m.both("Hood fittings","Hood striker",Chrome,loop(),Print::Skip,note);
}

#ifdef P2_HAS_STEP
TopoDS_Shape loopStep(){
    auto pt=[](double x,double z){
        auto q=point(x,0.,z);
        return gp_Pnt(q.x,q.y,q.z);
    };
    // Round section, four tangent returns, central stem. Same
    // stations and wire diameter as the mesh.
    double k=bend/std::sqrt(2.),r=half-bend,t=top-bend,b=bottom+bend;
    BRepBuilderAPI_MakeWire rail;
    auto line=[&](gp_Pnt a,gp_Pnt c){rail.Add(BRepBuilderAPI_MakeEdge(a,c).Edge());};
    auto arc=[&](gp_Pnt a,gp_Pnt mid,gp_Pnt c){
        rail.Add(BRepBuilderAPI_MakeEdge(GC_MakeArcOfCircle(a,mid,c).Value()).Edge());
    };
    auto start=pt(half,t);
    arc(start,pt(r+k,t+k),pt(r,top));
    line(pt(r,top),pt(-r,top));
    arc(pt(-r,top),pt(-r-k,t+k),pt(-half,t));
    line(pt(-half,t),pt(-half,b));
    arc(pt(-half,b),pt(-r-k,b-k),pt(-r,bottom));
    line(pt(-r,bottom),pt(r,bottom));
    arc(pt(r,bottom),pt(r+k,b-k),pt(half,b));
    line(pt(half,b),start);
    gp_Circ ring(gp_Ax2(start,gp_Dir(W.x,W.y,W.z)),wire);
    auto rim=BRepBuilderAPI_MakeWire(BRepBuilderAPI_MakeEdge(ring).Edge()).Wire();
    auto loop=BRepOffsetAPI_MakePipe(rail.Wire(),BRepBuilderAPI_MakeFace(rim).Face()).Shape();
    auto rod=BRepPrimAPI_MakeCylinder(gp_Ax2(pt(0.,top+1.),gp_Dir(W.x,W.y,W.z)),
                                    stemR,stem-top-1.).Shape();
    BRepAlgoAPI_Fuse join(loop,rod);
    if(!join.IsDone()||join.HasErrors())throw std::runtime_error("Keeper stem join failed");
    return join.Shape();
}
#endif
} // namespace p2::bonnetCatch
