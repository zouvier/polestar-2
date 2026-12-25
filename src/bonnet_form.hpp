#pragma once
#include "p2/openings.hpp"

namespace p2::bonnet {
struct LidSeat {
    const char* name;
    double x,y,foot,face,slope,setback;
};
// Aft keyhole and forward opening on loose 31108730/31. Represent the
// working lands only. Bolt centres are fitted to this inner pressing.
inline constexpr LidSeat lidSeats[]={{"upper forward",1029.,763.5,910.,946.44,.126,1.04},
                         {"upper aft",1172.,760.,921.,966.51,.095,1.31}};

// Relief depths and apertures estimated from detached panels. X is aft.
void press(std::vector<Patch>& webs,const std::function<double(double,double)>& crown);
void apertures(std::vector<openings::Hole>&);
void windows(std::vector<openings::Slot>&);
} // namespace p2::bonnet
