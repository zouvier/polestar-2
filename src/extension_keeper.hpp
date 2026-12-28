#pragma once
#include "p2/impact.hpp"

namespace p2::extension {
// Display hypothesis only. No identified production attachment. The
// head, tip, first wall and separate lower-cell openings stay put.
inline constexpr auto note="Estimated front extension pin and removable fork. "
    "Groove, engagement, access and display path inferred from the model. "
    "No part assignment, fork lock or verified fit.";
inline bool keeper(const std::string& name){
    return name=="Front extension forward keeper L"||name=="Front extension forward keeper R"||
           name=="Front extension aft keeper L"||name=="Front extension aft keeper R";
}
inline void addKeepers(std::vector<impact::Part>& parts){
    // The sketch's second coordinate points down. The open legs slide
    // around the reduced waist, bearing outside the 5.35 radius opening.
    Poly throat{{-4.,5.5},{-4.,4.7},{-3.4,3.8}};
    for(int i=0;i<=24;++i)throat.push_back(polar(3.4,pi+i*pi/24.));
    throat.insert(throat.end(),{{3.4,3.8},{4.,4.7},{4.,5.5}});
    profile::Recipe fork;
    fork.extrude(rect(-7.5,-5.9,7.5,4.7,1.,5),577.9,580.35);
    fork.cut.push_back({profile::Feature::Extrusion,throat,{},577.,581.});
    for(double s:{1.,-1.})for(double x:{304.,356.}){
        std::string label=x==304.?"Front extension forward keeper":"Front extension aft keeper";
        parts.push_back({label+(s>0.?" R":" L"),Alloy,{{x,0.,505.},{0.,s,0.}},fork});
    }
}

// Only the new forks have a staged correction. Rise clear before the
// pin shoulder arrives, then take turns at the inboard window (318,526).
// Same inspection translations on both sides, with Y reflected.
inline Json path(const std::string& name){
    bool first=name.starts_with("Front extension forward ");
    double s=name.ends_with(" L")?-1.:1.;
    double dx=first?14.:-38.,dy=s*(first?-116.:-105.);
    return {{"rate",{0.,100.}},{"knots",Json::array({
        {0.,0.,0.,0.},{.25,0.,0.,10.25},{first?2.:5.,0.,0.,20.4},
        {first?4.:8.,dx,0.,20.4},{first?14.:18.,dx,dy,20.4},
        {24.,0.,dy,20.4},{100.,0.,dy,20.4}
    })}};
}
} // namespace p2::extension
