#pragma once
#include "p2/hinges.hpp"

namespace p2::latch::loom {
// Estimated low-voltage packaging only. The right-hand latch frame and the
// two open carrier feeds already exist. Neither the connector family nor
// the actual route, equipment, cable section or retention is established.
using Frame=manifold::mat3x4;
using profile::Feature;
using posts::Fitting;

struct Feed {
    double x,z;
};
// The biased jacket pocket faces the nearest open feed in lift::passages.
// Front feed 4, rear feed 3. Do not use the capped glass service openings.
inline void branch(std::vector<Fitting>& parts,bool rear){
    const Feed port=rear?Feed{3054.,768.}:Feed{2188.,757.};
    auto mount=posts::catchFrame(rear);
    auto add=[&](std::string name,Mat mat,Frame f)->Fitting&{
        return parts.emplace_back(Fitting{
            (rear?"Rear door lock loom ":"Front door lock loom ")+name,true,mat,f,{},{},{}});
    };
    // In the latch frame X runs into the socket. Y is outboard. The
    // core bears on the inboard wall. The final pocket cut in the socket
    // also clears its inner rib. Only the external catch survives.
    auto& plug=add("plug",NeutralPlastic,mount);
    auto face=[&](double a,double b,double y0,double z0,double y1,double z1,double radius){
        plug.x.extrude(rect(-y1,z0,-y0,z1,radius,6),a,b);
    };
    face(-83.5,-69.4,.42,-10.9,12.18,14.2,2.45);
    face(-71.2,-68.64,.12,-12.40,12.52,15.70,2.85);
    face(-69.6,-62.02,2.48,-10.47,9.84,13.77,1.6);
    // Moulded grip bands and two recessed side lands outside the socket.
    for(double x:{-82.4,-79.8,-77.2})
        face(x,x+1.25,-.41,-10.22,2.05,13.52,1.);
    for(double z:{-7.45,10.75})
        plug.x.cut.push_back({Feature::Extrusion,rect(-9.35,z-1.46,-3.25,z+1.46,1.,5),{},-84.,-74.});

    // Side-entry keeper. The T groove opens above the head. Its opposite
    // end is blind. The hook rides behind the existing external catch.
    auto slot=[&](double x0,double y0,double x1,double y1){
        plug.z.cut.push_back({Feature::Extrusion,rect(x0,-y1,x1,-y0),{},-5.82,17.});
    };
    slot(-76.55,9.44,-70.98,11.21);
    slot(-75.25,10.47,-72.28,13.4);
    // Align the heel with the actual carrier opening in elevation. The
    // rear mount tilts much more steeply than the front. Machine the
    // pocket on this bias, leaving the socket end in its own frame.
    const V heel=mount[3]-mount[0]*75.5+mount[1]*6.3+mount[2]*1.65;
    const V axis=normalize(heel-V{port.x,heel.y,port.z});
    const V normal=cross(axis,mount[1]);
    Poly pocket;
    for(auto q:rect(-15.,-3.37,.28,3.37)){
        auto d=axis*q.x+normal*q.y;
        pocket.push_back({-75.5+dot(mount[0],d),1.65+dot(mount[2],d)});
    }
    plug.y.cut.push_back({Feature::Extrusion,pocket,{},4.,8.87});
    // The front cable turns inboard through the grip wall before it
    // reaches the end of the slot. Remove only material from the back
    // of the existing shell, leaving the socket, catch and tongue alone.
    constexpr double inset=2.65;
    if(!rear){
        Poly throat;
        for(auto q:rect(-inset-3.58,-3.36,-inset+2.55,3.36,.32,4)){
            auto d=axis*q.x+normal*q.y;
            throat.push_back({-75.5+dot(mount[0],d),1.65+dot(mount[2],d)});
        }
        plug.y.cut.push_back({Feature::Extrusion,throat,{},-1.,4.5});
    }

    auto& keeper=add("keeper",Graphite,mount).z;
    auto rail=[&](double x0,double y0,double x1,double y1,double radius){
        keeper.extrude(rect(x0,-y1,x1,-y0,radius,5),-5.56,.56);
    };
    rail(-75.,10.47,-72.53,15.22,.39);
    rail(-76.31,9.69,-71.22,11.21,.27);
    rail(-74.6,13.59,-60.41,15.47,.61);
    rail(-61.31,11.91,-60.41,14.8,.32);

    // Estimated front and rear harness exits. The bare jacket ends at
    // the strain boot. Its covered part continues to a visible cut on
    // the cabin side of the open grommet. The cuff marks a change in
    // covering only. Conductor assignments and hardware remain unknown.
    const double span=std::hypot(heel.x-port.x,heel.z-port.z);
    const double reach=rear?57.:48.;
    const double offset=span-reach;
    const double radius=rear?14.:8.;
    const double seat=rear?heel.y-radius-.75:756.15;
    const Frame route{axis,normal,-mount[1],heel};
    auto& lead=add("lead",Seal,route);
    Poly path;
    if(rear){
        path.push_back({0.,0.});
        for(int i=0;i<=28;++i)
            path.push_back(P{-reach+radius,radius}+polar(radius,-(28+i)*pi/56.));
        lead.x.turn({{0.,-29.},{3.98,-29.},{4.40,-28.3},{4.40,-25.},
            {4.96,-24.6},{4.96,-23.4},{4.47,-23.1},{4.47,-21.},
            {5.16,-20.6},{5.16,-19.4},{4.66,-19.1},{4.66,-17.},
            {5.42,-16.6},{5.42,-14.2},{4.92,-13.6},{0.,-13.6}},44);
    }else{
        // Cabin-facing collar bears on the moulded grip bands. Two
        // opposing bends and their common tangent take the
        // jacket around the lift guide and back to the carrier boot.
        path.push_back({-inset,3.10});
        P a{-inset-radius,3.50},b{-reach+radius,heel.y-seat-.75};
        double angle=std::asin(2.*radius/length(b-a))-std::atan2(b.y-a.y,a.x-b.x);
        for(int i=0;i<=32;++i)
            path.push_back(a+polar(radius,(pi*.5+angle)*i/32.));
        for(int i=0;i<=32;++i)
            path.push_back(b+polar(radius,-pi+(pi*.5+angle)*(32-i)/32.));
        lead.y.extrude(rect(-inset-5.32,6.71,-inset+4.10,8.56,.46,6),-4.57,4.57);
    }
    path.push_back({-reach,heel.y-seat});
    lead.y.extrude(stroke(path,4.6),-3.1,3.1);

    // A slip-in sleeve with a split skirt, an open transverse bridge
    // and a shoulder on the outer grommet land. No simulated preload.
    auto& clip=add("feed clip",Black,{axis,mount[1],normal,{port.x,0.,port.z}});
    const double r=rear?16.2:19.8;
    clip.y.turn({{r-6.50,738.9},{r-3.32,738.9},{r+.98,743.10},
        {r+3.17,743.10},{r+3.17,744.37},{r+2.56,745.22},
        {r-3.35,745.22},{r-6.50,742.14}},84);
    for(double u:{-.52*r,.52*r})
        clip.y.cut.push_back({Feature::Extrusion,rect(u-.90,-r-2.,u+.90,r+2.),{},738.,742.});
    clip.y.extrude(rect(-r+4.70,-4.85,r-4.70,4.85,1.5,6),739.7,742.8);

    // A shallow pair of opposite bends carries the sleeve under the
    // latch lead and back through the centre of the grommet.
    double turn=rear?13.:7.5;
    double mid=seat-turn-.80;
    Poly neck{{0.,-735.}};
    for(int i=0;i<=24;++i)
        neck.push_back(P{turn,-mid+turn}+polar(turn,-(48-i)*pi/48.));
    for(int i=0;i<=24;++i)
        neck.push_back(P{offset-turn,-mid-turn}+polar(turn,(24-i)*pi/48.));
    neck.push_back({offset,-seat});
    clip.z.extrude(stroke(neck,6.8),-4.12,4.12);
    clip.z.extrude(rect(offset-4.65,-seat,offset+4.65,-seat+2.65,.70,6),-5.05,5.05);
    clip.z.extrude(rect(-4.52,-738.,4.52,-734.2,.86,6),-5.02,5.02);
    clip.z.extrude(rect(-2.3,-735.7,2.3,-731.5),-3.1,3.1);
}
} // namespace p2::latch::loom
