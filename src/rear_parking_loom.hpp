#pragma once
#include "p2/surface.hpp"
#include "p2/rear_wall.hpp"
#include <algorithm>
#include <stdexcept>

namespace p2::assist::rear_parking_loom {
// Rear bumper study in the closed model. One complete harness callout in
// GR-474394 shows a supported upper run and an offset loose lead. SJ 1001860P
// p.95 distinguishes the six rear sensors but gives no lengths or clip seats.
// All routing, dimensions and attachments below are illustrative estimates.
constexpr double radius=4.52; // Match the existing side branch envelope.
constexpr double rise=12.4;
constexpr double spineX=4510.,spineZ=580.;
constexpr double tapY=-439.;
constexpr V vertical{0.,0.,1.};
constexpr V turnA{4494.,580.,578.},turnB{spineX,529.,spineZ},turnC{spineX,478.,spineZ};

// Fit the right shoulder from adjacent rings of the existing curved side lead.
// The first bore passes over that lead. The other stops inside the sleeve.
// Keep both original sensor runs intact, including their existing plug exits.
struct Shoulder {
    V centre{4275.312,736.021,536.396};
    V along=normalize(V{21.747,-6.907,.846});
    V up=normalize(vertical-along*along.z);
    V outlet(double d) const {return centre+up*rise+along*d;}
    Solid sleeve() const {
        auto shell=prism(rect(-6.92,-6.92,6.92,rise+6.92,6.36,8),-10.5,21.);
        auto relief=revolved({{0.,9.4},{6.24,9.4},{6.24,11.25},{6.85,11.54},{6.85,12.6},
            {6.24,12.91},{6.24,14.1},{6.75,14.4},{6.75,15.42},{6.24,15.72},
            {6.24,16.8},{5.82,17.25},{0.,17.25}},40).Rotate(90.).Translate({0.,rise,0.});
        auto existing=Solid::Cylinder(24.,5.12,5.12,{40}).Translate({0.,0.,-12.});
        auto entry=Solid::Cylinder(28.,5.06,5.06,{40}).Translate({0.,rise,-8.48});
        return ((shell+relief)-existing-entry).Transform({cross(up,along),up,along,centre});
    }
};

inline Loop bridgePoles(const Shoulder& f){
    // The inner recess has about 22 mm depth to the tube centre. Keep the
    // crossing above the reinforcement and below the plate lamp cassette.
    Loop p{f.outlet(-7.8),f.outlet(5.),f.outlet(20.),f.outlet(33.),
           {4370.,696.,550.},{4401.,676.,554.},{4437.,654.,561.},{4468.,623.,571.},
           turnA,turnB,turnC,
           {spineX,407.,spineZ},{spineX,305.,spineZ},{spineX,170.,spineZ}};
    auto right=p;
    p.push_back({spineX,0.,spineZ});
    for(auto i=right.rbegin();i!=right.rend();++i)p.push_back(mirrorY(*i));
    return p;
}

// Open retaining lip, lightened web and a stand-off foot. In local X toward
// the skin, the estimated pad plane is d + dy*Y + dz*Z. No holes in the host.
inline Solid saddle(double d,double dy,double dz){
    auto pad=prism(rect(-10.,-8.,10.,8.,2.7,5),-2.45,2.45)
        .Transform({{dy,1.,0.},{dz,0.,1.},{1.,0.,0.},{d,0.,0.}});
    auto web=sectionPrism({{6.1,-2.9},{d-1.2-dz*5.45,-5.45},
                           {d-1.2+dz*5.45,5.45},{6.1,2.9}},-4.4,4.4);
    auto slot=sectionPrism(rect(9.55,-1.85,d-6.85,1.85,1.55,5),-6.,6.);
    auto hoop=cylinderY(7.24,-7.2,7.2,0.,0.,44)-cylinderY(5.1,-9.,9.,0.,0.,44);
    auto clip=hoop-box({-6.,0.,0.},{9.,18.,6.4});
    return (pad+web+clip)-slot;
}

inline Solid shoulderSaddle(){
    // Cubic knot at the outer restraint. Evaluate the local frame from
    // the adjacent poles, with a separate slope for the painted return.
    auto t=normalize(turnA-turnC),u=normalize(cross(t,vertical));
    auto centre=(turnA+turnB*4.+turnC)/6.;
    return saddle(32.98,-.012,.46).Transform({u,t,cross(u,t),centre});
}

inline Solid takeoff(){
    auto collar=cylinderY(7.6,-13.,13.,0.,0.,48);
    auto foot=revolved({{0.,0.},{7.15,0.},{7.15,9.8},{6.38,10.6},{6.38,12.},
        {7.08,12.4},{7.08,13.5},{6.38,13.9},{6.38,15.25},{6.92,15.6},{6.92,16.65},
        {6.38,17.},{6.38,18.5},{5.95,19.},{0.,19.}},44).Rotate(90.);
    auto mouth=Solid::Cylinder(14.,5.06,5.06,{40}).Translate({0.,0.,7.2});
    return ((collar+foot)-cylinderY(5.06,-14.,14.,0.,0.,44)-mouth).Translate({spineX,tapY,spineZ});
}

// Estimated removable rear-to-floor junction. The catalogue names both
// housings under 94/541. Neither that entry nor SJ 1001860P p. 95 locates
// them. The left wing, exit direction and dimensions are packaging choices.
// Local +X runs aft along the model bumper separation vector, +Y is right.
struct Transition {
    // The datum sits inside the slot. Sleeve only the wire crossing.
    // The ends of the existing long opening remain open.
    const V entry{4363.5,-605.,677.8};
    const V aft=normalize(V{693.,0.,-82.}),right{0.,1.,0.},up=cross(aft,right);
    V at(double t) const {return entry+aft*t;}
    Solid place(const Solid& part) const {return part.Transform({aft,right,up,entry});}

    // Leave the foot and bridge collar in place. Open only the aft
    // side of the blind jacket guide, retaining its seat and side walls.
    // During display separation the lead lifts out through this slot.
    const V tap{spineX,tapY,spineZ};
    Solid guide() const {
        return takeoff()-box(tap+V{5.,0.,14.2},{10.,10.08,14.});
    }

    // Vertical at the guide, then tangent across to the left and
    // back along the shell axis. No conductor or terminal model.
    Loop tailPath() const {
        constexpr double rad=52.,b=74.;
        const double t=(tap.x-entry.x)/aft.x;
        const V bend=at(t);
        Loop p{tap+7.84*vertical,{tap.x,tapY,bend.z-rad}};
        if(bend.z-rad<tap.z+19.||tapY-entry.y<rad+b||t-b<53.1)
            throw std::logic_error("Insufficient room for rear loom bends");
        for(int i=1;i<=26;++i){
            double u=i*pi/52.;
            p.push_back({bend.x,tapY-rad*(1.-std::cos(u)),bend.z-rad+rad*std::sin(u)});
        }
        for(int i=0;i<=46;++i){
            double u=i*pi/92.;
            p.push_back(at(t-b+b*std::cos(u))+right*(b*(1.-std::sin(u))));
        }
        p.push_back(at(53.1));
        return p;
    }
    Loop floorPath() const {
        constexpr double r=34.;
        const double sweep=pi/2.+std::atan2(-aft.z,aft.x);
        Loop p{at(27.35)};
        const V start=at(-13.),centre=start-up*r;
        for(int i=0;i<=30;++i){
            double u=i*sweep/30.;
            p.push_back(centre+(up*std::cos(u)-aft*std::sin(u))*r);
        }
        p.push_back({p.back().x,entry.y,559.});
        return p;
    }
    // Axial stations refer to the same plane on the two mating shells.
    static Solid extrude(Poly yz,double a,double b){
        return prism(yz,a,b-a).Transform({{0,1,0},{0,0,1},{1,0,0},{0,0,0}});
    }
    static Solid shell(double w,double h,double r,double a,double b){
        return extrude(rect(-w,-h,w,h,r,8),a,b);
    }
    static Solid neck(double r,double a,double b){
        return Solid::Cylinder(b-a,r,r,{48}).Rotate(0.,90.,0.).Translate({a,0.,0.});
    }
    static Solid key(double a,double b,double gap){
        return shell(11.5+gap,7.2+gap,3.+gap,a,b)
             +extrude(rect(-7.3-gap,6.,-3.4+gap,8.85+gap,.75+gap,5),a,b);
    }
    Solid cap() const {
        // Preserve the tail-cap identity as the bumper half. The lip
        // stops against the socket mouth, with an open, hollow tongue.
        auto grip=shell(14.9,10.6,3.8,43.4,56.)+neck(6.95,55.,67.);
        return place((grip+key(32.25,44.,0.))-shell(9.6,5.35,1.7,31.,45.6)
                     -neck(4.98,52.55,68.));
    }
    static Solid stem(double gap,double a,double b){
        return neck(7.25+gap,a,b)+extrude(rect(-2.-gap,6.,2.+gap,8.45+gap,.65+gap,5),a,b);
    }
    Solid socket() const {
        // Captive neck has two shoulders and an anti-rotation flat key.
        auto land=neck(9.15,9.7,12.4)+stem(0.,11.8,22.6)+neck(9.15,22.,30.);
        return place((land+shell(15.,11.55,4.,29.45,43.))-key(31.7,44.,.45)
                     -neck(4.98,9.,27.9));
    }
    // Both the local grommet and the lower clip fit the same panel. Its
    // outer face increases monotonically in Y along the rows and in Z
    // across them here. Match the 118 x 24 wing slot in rear::piercings.
    static void conform(const Patch& face,V& p){
        double u0=0.,u1=face.spansU(),v0=0.,v1=face.spansV();
        for(int i=0;i<23;++i){
            double u=(u0+u1)/2.;
            (face.at(u,0.).y<p.y?u0:u1)=u;
        }
        for(int i=0;i<21;++i){
            double v=(v0+v1)/2.;
            (face.at(u0,v).z<p.z?v0:v1)=v;
        }
        p.x+=face.at(u0,v0).x;
    }
    static Patch panel(){
        auto wall=rear::wall();
        auto host=std::find_if(wall.begin(),wall.end(),[](const auto& p){
            return p.name=="Cargo back tie panel";
        });
        if(host==wall.end())throw std::logic_error("Rear loom requires cargo back tie panel");
        return host->faces.at(0);
    }
    Solid edgeClip(const Patch& face) const {
        // The installed jacket descends to the hem at the cargo floor.
        // Use the space between the two pressings for the bottom return.
        const double cx=floorPath().back().x;
        auto frame=[](double lo,double hi,double bot,double top){
            return box({(lo+hi)*.5,0.,(bot+top)*.5},{hi-lo,10.,top-bot});
        };
        auto foot=frame(-5.3,-3.05,559.,572.)+frame(.8,3.05,559.,572.)
                 +frame(-5.3,3.05,559.,560.5);
        auto grip=foot.RefineToLength(1.).Warp([&](V& q){
            q.y+=entry.y;
            conform(face,q);
        });
        auto ring=(Solid::Cylinder(10.,7.05,7.05,{48})
                  -Solid::Cylinder(12.,5.02,5.02,{48}).Translate({0.,0.,-1.})
                  -box({-6.,0.,5.},{6.,6.4,14.})).Translate({cx,entry.y,563.});
        auto web=box({.5,entry.y,567.},{1.,5.,3.5}).RefineToLength(1.).Warp([&](V& q){
            double f=q.x;
            q.x=-4.2;
            conform(face,q);
            q.x=(cx+5.9)*(1.-f)+q.x*f;
        });
        return grip+web+ring;
    }
    Solid grommet(const Patch& face) const {
        const double ey=entry.y,width=12.;
        auto follow=[&](V& q){conform(face,q);};
        auto flange=rect(ey-width,662.,ey+width,692.,5.,10);
        auto waist=rect(ey-width+.6,665.5,ey+width-.6,688.5,3.,10);
        auto boot=(extrude(flange,-5.8,-2.95)+extrude(waist,-4.,2.)+
                   extrude(flange,.7,3.6)).RefineToLength(3.).Warp(follow);
        // The collar blends into the flexible outer lip. The neck
        // socket has a through passage and a recessed shoulder at each end.
        auto boss=neck(10.64,-3.,21.55);
        return (boot+place(boss))-place(neck(5.02,-24.,22.))
            -place(neck(9.62,9.2,12.85))-place(stem(.45,12.,23.))
            -place(neck(9.62,21.55,36.));
    }
};

inline void append(Model& m){
    const Shoulder f;
    auto add=[&](const std::string& name,Mat finish,const Solid& part,bool pair=false){
        const std::string label="Rear parking harness "+name;
        const std::string note="Estimated rear loom for the optional layout on SJ 1001860P p. 95. "
                               "GR-474394 covers the assembly. Routing, mounts and vehicle connection unverified.";
        if(pair)m.both("Rear bumper",label,finish,part,Print::Skip,note);
        else m.add("Rear bumper",label,finish,part,Print::Skip,
                   name=="tail cap"?note+" Estimated left bumper shell at 94/541. No terminal model.":note);
    };
    add("bridge",Seal,tube(openSpline(bridgePoles(f),10),radius,20));
    add("shoulder sleeve",Graphite,f.sleeve(),true);
    auto inner=saddle(21.6,0.,-.053);
    add("centre saddle",Sill,inner.Translate({spineX,0.,spineZ}));
    add("inner saddle",Sill,inner.Translate({spineX,250.,spineZ}),true);
    add("outer saddle",Sill,shoulderSaddle(),true);
    const Transition link;
    const auto face=Transition::panel();
    add("takeoff",Graphite,link.guide());
    add("tail",Seal,tube(link.tailPath(),radius,24));
    add("tail cap",Graphite,link.cap());
    const std::string basis="Estimated 94/541 floor-side packaging at the left tie panel. "
                            "Display axis, location, shell, support and route unverified. "
                            "Short branch to the lower panel hem at the floor. No terminal, pinout or equipment assignment.";
    m.add("Cargo","Rear floor loom socket",NeutralPlastic,link.socket(),Print::Skip,basis);
    m.add("Cargo","Rear floor loom grommet",Seal,link.grommet(face),Print::Skip,basis);
    m.add("Cargo","Rear floor loom branch",Seal,tube(link.floorPath(),radius,24),Print::Skip,basis);
    m.add("Cargo","Rear floor loom edge clip",Sill,link.edgeClip(face),Print::Skip,basis);
}
} // namespace p2::assist::rear_parking_loom
