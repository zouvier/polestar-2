#pragma once
#include "p2/surface.hpp"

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

// The offset lead ends at a blank study cap. The diagram does not locate
// the actual body interface. No socket, conductors or module are inferred.
inline Solid takeoff(){
    auto collar=cylinderY(7.6,-13.,13.,0.,0.,48);
    auto foot=revolved({{0.,0.},{7.15,0.},{7.15,9.8},{6.38,10.6},{6.38,12.},
        {7.08,12.4},{7.08,13.5},{6.38,13.9},{6.38,15.25},{6.92,15.6},{6.92,16.65},
        {6.38,17.},{6.38,18.5},{5.95,19.},{0.,19.}},44).Rotate(90.);
    auto mouth=Solid::Cylinder(14.,5.06,5.06,{40}).Translate({0.,0.,7.2});
    return ((collar+foot)-cylinderY(5.06,-14.,14.,0.,0.,44)-mouth).Translate({spineX,tapY,spineZ});
}

constexpr V tip{4494.,-512.,663.};
inline Loop tailPoles(){
    // Vehicle left is a study choice from an inside view of the detached
    // bumper. Hold the initial and final poles coaxial with the two seats.
    return {{spineX,tapY,spineZ+7.84},{spineX,tapY,594.},{spineX,tapY,604.},
        {spineX,tapY,616.},{4507.,-443.,634.},{4502.,-454.,649.},
        {4497.,-470.,660.},{tip.x,-488.,tip.z},{tip.x,-498.,tip.z},{tip.x,-505.,tip.z},tip};
}

inline Solid blank(){
    return revolved({{0.,-10.6},{6.7,-10.6},{7.5,-9.8},{7.5,4.4},{7.,4.9},
        {6.16,4.9},{6.16,6.3},{6.83,6.6},{6.83,7.8},{6.16,8.1},{6.16,9.35},
        {6.76,9.65},{6.76,10.75},{6.16,11.05},{6.16,12.5},{5.81,12.85},
        {5.06,12.85},{5.06,-.68},{0.,-.68}},40).Translate(tip);
}

inline void append(Model& m){
    const Shoulder f;
    auto add=[&](const std::string& name,Mat finish,const Solid& part,bool pair=false){
        const std::string label="Rear parking harness "+name;
        const std::string note="Estimated rear loom for the optional layout on SJ 1001860P p. 95. "
                               "GR-474394 covers the assembly. Routing, mounts and vehicle connection unverified.";
        if(pair)m.both("Rear bumper",label,finish,part,Print::Skip,note);
        else m.add("Rear bumper",label,finish,part,Print::Skip,
                   name=="tail cap"?note+" The blank cap marks the end of the study. Connector 94/541 is unlocated.":note);
    };
    add("bridge",Seal,tube(openSpline(bridgePoles(f),10),radius,20));
    add("shoulder sleeve",Graphite,f.sleeve(),true);
    auto inner=saddle(21.6,0.,-.053);
    add("centre saddle",Sill,inner.Translate({spineX,0.,spineZ}));
    add("inner saddle",Sill,inner.Translate({spineX,250.,spineZ}),true);
    add("outer saddle",Sill,shoulderSaddle(),true);
    add("takeoff",Graphite,takeoff());
    add("tail",Seal,tube(openSpline(tailPoles(),8),radius,20));
    add("tail cap",Graphite,blank());
}
} // namespace p2::assist::rear_parking_loom
