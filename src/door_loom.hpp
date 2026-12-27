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
// The empty jacket pocket faces the nearest open feed in lift::passages.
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

    auto& keeper=add("keeper",Graphite,mount).z;
    auto rail=[&](double x0,double y0,double x1,double y1,double radius){
        keeper.extrude(rect(x0,-y1,x1,-y0,radius,5),-5.56,.56);
    };
    rail(-75.,10.47,-72.53,15.22,.39);
    rail(-76.31,9.69,-71.22,11.21,.27);
    rail(-74.6,13.59,-60.41,15.47,.61);
    rail(-61.31,11.91,-60.41,14.8,.32);
}
} // namespace p2::latch::loom
