#include "p2/restraints.hpp"
#include "p2/seat_tracks.hpp"
#include "seat_trim.hpp"
#include "p2/seat.hpp"
#include "p2/floor.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2 {
namespace seat {
// Visual trim subdivisions only. No rail, restraint or seat datum is
// recoverable from the published silhouettes and cabin photos.
constexpr auto sketch="Seat study from MY24 photos. No anchorage or fixing dimensions";


double power(double p,double n){return std::copysign(std::pow(std::abs(p),n),p);}
// Station is X for a cushion and Z for a back. Blend sections along
// the length, including shallow valleys where the fabric changes panels.
Solid pad(const Stations& input,bool bottom,double exponent){
    Loop centres;Poly radius;
    for(auto [x,y,z,u,v]:input){
        centres.emplace_back(x,y,z);radius.emplace_back(u,v);
    }
    auto line=openSpline(centres,3);
    auto axes=openSpline(radius,3);
    Bands rings;
    for(size_t i=0;i<line.size();++i){
        auto& rim=rings.emplace_back();
        for(int k=0;k<48;k++){
            double t=k*pi/24.;
            double a=axes[i].x*power(std::cos(t),exponent);
            double b=axes[i].y*power(std::sin(t),exponent);
            rim.push_back(line[i]+(bottom?V{0,a,b}:V{a,b,0}));
        }
    }
    return loftRings(rings);
}

// A ribbon with two returned selvedges. The projection of the desired
// transverse axis onto each normal plane allows a slight twist.
Solid web(const Loop& poles,V across,double width,double thickness){
    auto rail=openSpline(poles,6);
    Bands rings;
    for(size_t i=0;i<rail.size();i++){
        auto tangent=normalize(rail[std::min(i+1,rail.size()-1)]-rail[i?i-1:0]);
        auto normal=normalize(cross(tangent,across)),u=cross(normal,tangent);
        auto& ring=rings.emplace_back();
        for(auto q:rect(-width/2.,-thickness*.5,width/2.,thickness*.5,thickness*(1.15/3.),3))
            ring.push_back(rail[i]+q.x*u+normal*(q.y+.68*sqr(q.x/(width/2.))));
    }
    return loftRings(rings);
}
void frontSeats(Model& m){
    tracks::install(m);
    trim(m);
    restraints::install(m);
}
void rearSeats(Model& m){
    auto row=[&](std::string name,Mat mat,Solid s){m.add("Rear seats",name,mat,s,Print::Skip,sketch);};
    auto pair=[&](std::string name,Mat mat,Solid s){m.both("Rear seats",name,mat,s,Print::Skip,sketch);};
    // Vertical trim ahead of the bench ends beside the centre
    // tunnel. The rear pockets go underneath the rolled front edge.
    auto returnEdge=roundCorners({{2632.,292.},{2647.,292.},{2650.,297.},
        {2643.,302.},{2654.,377.},{2663.,410.},{2680.,411.},{2682.,417.2},
        {2658.,417.2},{2645.,378.},{2631.,300.}},3.5);
    pair("Bench base",Sill,sectionPrism(returnEdge,173.,545.));
    // Follow the two high battery shoulders without filling the
    // recessed outer corners. Crown and lumbar pads remain removable.
    Bands rings;
    for(auto s:openSpline(Loop{{2596,335,481},{2602,405,494},{2611,450,497},
              {2620,482,506},{2633,500,524},{2640,519,531},{2655,534,540},{2668,546,543},{2700,564,544},
              {2754,587,544},{2898,584,544},{2982,574,544},{3007,555,541}},10)){
        auto& rim=rings.emplace_back();
        auto underside=[&](double y){
            double low=mix(418.,431.,ease((s.x-2920.)/80.));
            // The outboard foam hollows return over the shoulder.
            low+=39.*ease((s.x-2694.)/28.)*ease((2944.-s.x)/28.)*
                 ease((std::abs(y)-492.)/28.)*ease((566.-std::abs(y))/20.);
            low+=22.*(1.-ease((s.x-2596.)/47.));
            const double bow=.48*sqr(y/562.)*ease((s.x-2596.)/8.)*ease((3007.-s.x)/8.);
            const double turn=4.6*ease((171.-std::abs(y))/44.)*ease((s.x-2638.)/44.)
                            *ease((2763.-s.x)/42.);
            return bow+std::max(low,cabin::finish(s.x,y)+6.8+turn);
        };
        for(int j=-83;j<=83;++j){
            double y=(s.y-8.)*j/83.;
            rim.emplace_back(s.x,y,underside(y));
        }
        auto end=[&](double side){
            double y=side*s.y;
            for(P p:Poly{{4.,.02},{1.,.07},{0.,.22},{0.,.54},{1.,.81},
                         {4.,.92},{10.,.98},{22.,1.}})
                rim.emplace_back(s.x,y-side*p.x,mix(underside(y),s.z-4.,p.y));
        };
        end(1.);
        for(int j=27;j>=-27;--j)rim.emplace_back(s.x,(s.y-22.)*j/28.,s.z-4.*sqr(j/28.));
        size_t start=rim.size();
        end(-1.);
        std::reverse(rim.begin()+start,rim.end());
    }
    row("Bench",Sill,loftRings(rings).Warp([](V& p){
        for(int i=0;i<3;++i)p[i]=std::round(p[i]*0x1p30)*0x1p-30;
    }));
    benchTrim(m);backrests(m);
}
} // namespace seat
void addSeats(Model& m){seat::frontSeats(m);seat::rearSeats(m);}
} // namespace p2
