#pragma once
#include "p2/rolling.hpp"
#include <cmath>

namespace p2::brakeMount {
// All interfaces here are model datums. The dismounted assemblies do
// not establish hole gauges, fit, hardware or a thread specification.
// XZ relative to hub, Y outward relative to wheel face, RH construction.
// Same final binary grid as the calipers. It removes residual roundoff
// at shared coplanar edges (at most 4.66e-10 mm per coordinate).
inline Solid located(Solid s){
    return s.Warp([](V& p){
        for(int i=0;i<3;++i)p[i]=std::round(p[i]*0x1p30)*0x1p-30;
    });
}
inline P axis(bool front,bool high){
    if(front)return high?P{-74.,100.}:P{-105.,-54.};
    const double z=high?66.:-66.;
    return polar(std::hypot(94.,z),std::atan2(z,94.)+36.*deg);
}
inline double seat(bool front){return front?-98.:-87.;}
inline double shoulder(bool front){return front?20.1:21.4;}
inline constexpr double rearPlateIn=rolling::flangePlane-1.35;
inline constexpr double rearPlateOut=rolling::flangePlane-.24;
inline constexpr double frontPocket=-66.;
struct Site {
    P hole,root;
    double start,base;
    const char* name;
};
// Three small forward-carrier seats also visible with the shield removed.
// Anchors are inferred from 31681838 views, with relief for the bearing.
inline constexpr Site sites[]{
    {{-38.,126.},{-42.,84.},-119.,-110.,"high"},
    {{110.,3.},{64.,9.},-114.,-134.,"aft"},
    {{-38.,-96.},{-50.,-52.},-113.,-112.,"low"}
};

// A continuous shallow ridge and matching recess let the cutaway show
// geometric engagement. The turns and gaps are visual hypotheses only.
// Use opposite local phases on the two sides before vehicle mirroring.
using Stack=std::vector<std::vector<V>>;
inline void course(Stack& net,double y,double radius,double depth=0.,double phase=0.,int n=36){
    auto& row=net.emplace_back();
    for(int i=0;i<n;++i){
        const double a=2.*pi*i/n;
        const P p=polar(radius+depth*(.5+.5*std::cos(phase-a)),a);
        row.push_back({p.x,y,p.y});
    }
}
inline double headPlane(bool front){return front?-27.35:-27.8;}
inline Stack followerRows(bool front,bool female,bool left){
    // A stepped pilot engages the counterbored upright. The opposite lip
    // is seated in the back of the caliper ear. No loose washer in the gap.
    Stack rows;
    auto land=[&](double r,double y){course(rows,y,r);};
    const int turns=front?6:7;
    const double step=2.29;
    const double end=1.+turns*step;
    const double last=shoulder(front);
    const double head=headPlane(front);
    if(female){
        land(8.22,-3.45);land(7.48,-3.45);land(7.26,-3.23);land(7.26,-.14);
        land(6.64,.44);
    }else{
        land(6.82,head-1.3);land(6.82,-4.6);land(6.03,-3.94);land(6.03,.44);
    }
    for(int i=0;i<=turns*12;++i){
        double t=i/12.,fade=ease(2.*std::min(t,turns-t));
        course(rows,1.+t*step,6.03+(female?.45:0.),.877*fade,(left?-1.:1.)*2.*pi*t);
    }
    if(female){
        land(6.48,last+1.46);land(7.03,last+2.);land(10.11,last+2.);
        land(10.43,last+1.68);land(10.43,last+.44);land(10.22,last+.23);
        land(8.63,last+.23);land(8.63,-3.04);
        return rows;
    }
    land(6.03,end+1.6);land(5.15,end+2.48);
    return rows;
}
inline Solid follower(bool front,bool female,bool left){
    auto rows=followerRows(front,female,left);
    if(female)return loftRings(rows,false);
    const double head=headPlane(front);
    auto stem=loftRings(rows);
    auto lip=revolved({{0.,head-2.63},{10.72,head-2.63},{11.02,head-2.3},
                       {11.02,head-.46},{10.64,head},{0.,head}},48);
    auto hex=revolved({{0.,head-9.24},{8.,head-9.24},{9.73,head-8.24},
                       {9.73,head-2.34},{0.,head-2.34}},6);
    return stem+lip+hex;
}
// The small shield screws project inwards. Keep the negative in the
// casting until the last cut, so that mirroring does not reverse one set.
inline Stack shieldRows(bool cavity,bool left){
    Stack net;
    auto land=[&](double y,double r){course(net,y,r,0.,0.,24);};
    if(cavity){
        land(-87.26,1.67);land(-86.,3.42);land(-83.,3.42);
    }else{
        land(-83.7,2.2);land(-83.2,2.55);
    }
    for(int j=0;j<=84;++j){
        double t=j/12.,fade=ease(2.*std::min(t,7.-t));
        course(net,-81.66+t*1.81,cavity?2.9:2.55,.68*fade,(left?-1.:1.)*2.*pi*t,24);
    }
    if(cavity){
        land(-68.54,3.54);land(-66.91,3.54);land(-66.26,4.18);land(-61.,4.18);
    }else{
        land(-68.45,3.08);land(-63.88,3.08);
    }
    return net;
}
inline Solid shieldStem(bool cavity,bool left){
    return loftRings(shieldRows(cavity,left));
}
inline Poly socketProfile(bool front){
    auto s=shoulder(front);
    return {{0.,-22.},{9.46,-22.},{9.46,-.72},{9.,-.2},{9.,s},
                     {10.86,s},{10.86,s+17.},{0.,s+17.}};
}
inline Solid socket(P c,bool front){
    return revolved(socketProfile(front),48).Translate({c.x,seat(front),c.y});
}
inline void fastening(Model& m,const Axle& a,bool high,bool bush){
    const bool f=a.isFront;
    const P c=axis(f,high);
    const auto o=rolling::origin(a)+V{c.x,seat(f),c.y};
    const std::string label=f?"Front ":"Rear ";
    const std::string level=high?"upper ":"lower ";
    std::string base=bush?label+"caliper inboard "+level+"mount sleeve":
                          label+"Upright "+level+"caliper pin";
    for(bool left:{false,true}){
        auto q=follower(f,bush,left).Translate(o);
        m.add(bush?"Brakes":"Suspension",base+(left?" L":" R"),bush?Brake:Chrome,
              left?mirror(q):q,Print::Skip,
              "Estimated seated lug hardware. Sleeve and ridge geometry illustrative only");
    }
}
} // namespace p2::brakeMount
