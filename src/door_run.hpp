#pragma once
#include "p2/hinges.hpp"
#include <cmath>

namespace p2::posts::doorRun {
// Cabin face of a moving carrier, in installed mm. These packaging estimates
// stop above the drive height. No assumed splice, seal or connector.
inline constexpr double lineY=717.5, seamY=731.5, faceY=732.;
inline void saddle(Fitting& part){
    // Cable rests against the back of a fork with a split entry. Both
    // returns overlap the cable in elevation, leaving .42 to the tips.
    // A flat mounting pad lands on the cover without a drilled hole.
    part.y.extrude(rect(-8.9,-6.25,8.9,6.25,2.25,6),12.65,faceY-lineY);
    part.y.extrude(rect(-6.45,-4.45,6.45,4.45,1.37,5),10.75,13.17);
    auto& loop=part.x;
    Poly section{{-11.56,-3.87},{-9.35,-3.87},{-6.1,-4.76},{-3.92,-5.0},
        {2.8,-5.0},{4.32,-3.61},{4.32,-2.6},{3.49,-1.64},{2.72,-1.64},
        {2.72,-3.48},{-2.30,-3.48},{-2.30,3.48},{2.72,3.48},{2.72,1.64},
        {3.49,1.64},{4.32,2.6},{4.32,3.61},{2.8,5.0},{-3.92,5.0},
        {-6.1,4.76},{-9.35,3.87},{-11.56,3.87}};
    loop.extrude(section,-5.12,5.12);
    loop.cut.push_back({profile::Feature::Extrusion,
        rect(-9.56,-2.17,-4.36,2.17,1.2,6),{},-6.,6.});
    // Split the entry into two sets of lips. No compliance model.
    part.y.cut.push_back({profile::Feature::Extrusion,rect(-.88,-5.6,.88,5.6),{},-5.,.44});
}

inline void append(std::vector<Fitting>& parts,bool rear){
    // Match the existing feed's oblique 4.60 x 6.20 cut, including the
    // different rear bias. +u aft, +Y outward, +h up on the right door.
    const V base=rear?V{3054.,0.,768.}:V{2188.,0.,757.},out{0.,1.,0.};
    auto mount=catchFrame(rear);
    V heel=mount[3]-75.5*mount[0]+6.3*mount[1]+1.65*mount[2];
    V u=normalize(heel-base-heel.y*out),h=cross(u,out);
    auto make=[&](std::string tail,Mat finish,V a,V c,V origin)->Fitting&{
        std::string head=rear?"Rear door carrier ":"Front door carrier ";
        return parts.emplace_back(Fitting{head+tail,true,finish,{a,out,c,origin},{},{},{}});
    };
    auto& run=make("jacket",Seal,u,h,base);

    // Axial straight, tapered relief with a short raised band, quarter
    // circle, then a straight tangent. Drawn in (u,-Y). Match the entire
    // cut before the relief flares and taper back to the normal section.
    const double r=rear?11.:10.35;
    auto cheek=[&](double side){
        Poly path{{side*2.3,-seamY},{side*2.3,-730.76},
                  {side*3.61,-730.05},{side*3.61,-729.23}};
        for(int i=0;i<=36;++i){
            double t=i/36.;
            double extra=1.04*(1.-t)*(1.-t)*(1.+2.*t);
            if(i>=5&&i<=7)extra+=.37;
            path.push_back(P{-r,-lineY-r}+polar(r+side*(2.30+extra),t*pi/2.));
        }
        path.push_back({-19.,-lineY+side*2.30});
        return path;
    };
    Poly elbow=cheek(1.),other=cheek(-1.);
    elbow.insert(elbow.end(),other.rbegin(),other.rend());
    run.z.extrude(elbow,-3.1,3.1);

    // Turn the trailing bias into an X-parallel run above the lift
    // drive. Stay below the trim web return and clear of both speakers.
    const double tangent=rear?24.:119.,radius=rear?56.:1490.;
    const double finish=rear?2787.:1971.;
    const double theta=std::atan2(u.z,u.x);
    const int samples=rear?20:8;
    Poly line{{-17.,0.}};
    for(int i=0;i<=samples;++i){
        double a=std::abs(theta)*i/samples;
        line.push_back({-tangent-radius*std::sin(a),
                        std::copysign(radius*(1.-std::cos(a)),theta)});
    }
    const V level=base+line.back().x*u+line.back().y*h;
    line.push_back(line.back()+P{u.x,h.x}*(finish-level.x));
    run.y.extrude(stroke(line,6.2),lineY-2.3,lineY+2.3);

    int index=0;
    auto seat=[&](double x){
        bool inclined=x>level.x;
        double z=inclined?base.z+(x-base.x)*u.z/u.x:level.z;
        auto& clip=make("saddle "+std::to_string(++index),Graphite,
                         inclined?u:V{1.,0.,0.},inclined?h:V{0.,0.,1.},{x,lineY,z});
        saddle(clip);
    };
    if(rear)for(double x:{2988.,2903.,2812.})seat(x);
    else for(double x:{2134.,2080.,2001.})seat(x);
}
} // namespace p2::posts::doorRun
