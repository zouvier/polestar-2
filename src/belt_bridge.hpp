#pragma once
#include "p2/seat_tracks.hpp"

namespace p2::belt {
// Head restraint bridges move with the seat. Their pierced plates use
// the same sheared frame and horizontal sections as the stays.
constexpr double rakeX=.219;
constexpr double hinge=2274., level=411.;
inline double rail(double z){ return hinge+(z-level)*rakeX; }
constexpr double postX=-24.5,postOffset=51.;
template<class T> auto post(int side,double radius,double bottom,double top){
    return T::post({postX,side*postOffset},radius,bottom,top);
}
template<class T,class Emit> void bridges(const Emit& add){
    auto neck=[](double z){
        auto plate=T::box({postX,0.,z},{18.5,128.,3.});
        for(int s:{-1,1})plate=plate-post<T>(s,8.3,z-4.,z+4.);
        return T::shear(plate,rakeX,0.,{rail(0.),0.,0.});
    };
    add("Restraint lower bridge",Graphite,neck(935.));
    add("Restraint upper bridge",Graphite,neck(960.));
}
} // namespace p2::belt
