#pragma once
#include "p2/shocks.hpp"

namespace p2::shock::flap {
// Estimated feet on the two sloping skins in the digital model. For each
// XZ offset the four Y stations face the felt (in/out), then the flap
// (in/out). Leave a small gap at the closest point on each footprint.
// The smooth pilot enters only the existing liner opening. The solid
// tub behind the screw remains independent. No thread or clamp model.
struct Land {P offset;double back,inner,outer,face;};
inline void seats(Stud& spacer,std::vector<Stud>& extra,const std::string& label,
                  double washer,double start,double end,bool forward){
    constexpr Land front[]{
        {{5.2,0.},548.97,553.33,562.58,566.04},
        {{-2.6,4.5},549.85,554.21,563.16,566.74},
        {{-2.6,-4.5},548.82,553.19,562.40,565.92}};
    constexpr Land rear[]{
        {{5.2,0.},559.17,563.43,574.94,579.09},
        {{-2.6,4.5},556.44,561.14,576.23,580.58},
        {{-2.6,-4.5},557.95,562.77,572.34,576.85}};
    Stud back{label+"flap backing seat",Brake,spacer.hole,{}};
    double foot=forward?545.7:553.4,land=forward?548.1:555.45,nose=forward?550.6:560.15;
    back.form.turn({{2.96,foot},{6.82,foot},{7.12,foot+.30},{7.12,land-.22},
                    {6.90,land},{3.33,land},{3.33,nose-.15},{3.22,nose},{2.96,nose}},80);
    // Keep the original head and waist. A separate face ring takes up
    // the space under the head without making the access panel captive.
    Stud face{label+"flap face seat",Seal,spacer.hole,{}};
    double base=washer-1.10;
    face.form.turn({{3.50,base},{7.12,base},{7.32,base+.2},
                    {7.32,washer-.32},{7.12,washer-.12},{3.50,washer-.12}},80);
    // Each pad lies over solid material across the 6.35 mm waist.
    constexpr double pad=1.10;
    for(const auto& p:(forward?front:rear)){
        back.form.pin(pad,land-.24,p.back,p.offset,36);
        spacer.form.pin(pad,p.inner,start+.24,p.offset,36);
        spacer.form.pin(pad,end-.24,p.outer,p.offset,36);
        face.form.pin(pad,p.face,base+.24,p.offset,36);
    }
    extra.push_back(back);
    extra.push_back(face);
}
} // namespace p2::shock::flap
