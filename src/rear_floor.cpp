#include "p2/floor.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>

namespace p2::cabin {
namespace {
// Separate steel and moulded insert in the shared space between the rear
// rails. The cut shell shows a raised X on the LH side and a pocket on
// the right. The shelf dimensions are approximate design checks only.
// This comes from photographs. No rear datum, gauge or weld is known.
double step(double a,double b,double p){return ease((p-a)/(b-a));}
double pad(double x,double a,double b,double c,double d){
    return step(a,b,x)*step(d,c,x);
}
double bead(double x,double width){
    return step(width,.39*width,std::abs(x));
}
double top(double x,double y,bool lining){
    const double w=std::abs(y);
    double elbow=step(-102.,50.,y);
    // The upper plateau passes over the EDU. Its rear edge turns
    // forward as it goes around the deep part of the stamping.
    double rise=step(3654.,3761.,x);
    double border=step(392.,312.,w);
    double h=558.5+rise*border*(39.-step(3742.,3811.,x)*elbow*60.);
    h+=17.4*pad(x,3443.,3482.,3676.,3730.)*step(227.,163.,w);
    h+=pad(x,3423.,3449.,3466.,3489.)*border*6.;
    // An asymmetric draw and rounded inner corners in plan. Avoid a
    // sharp vertical fold at the ends by returning over several rows.
    double a=step(270.,389.,w);
    double front=3820.-50.*elbow+12.*a;
    double drop=step(front,front+109.,x);
    double tail=step(4388.-14.*a,4318.-14.*a,x);
    double reach=step(420.,326.,w);
    if(lining){
        double side=step(382.,313.,w);
        double near=step(3910.-24.*elbow+17.*a,4030.-34.*elbow+17.*a,x);
        double under=side*near*step(4365.-26.*a,4266.-26.*a,x);
        double land=step(389.,430.,w);
        double z=623.+8.5*land;
        z-=66.*step(3843.-85.*elbow,3931.-41.*elbow,x)*side;
        z+=69.*step(4263.,4350.,x)*side;
        z-=11.*bead(x+27.*elbow-3892.,18.)*step(325.,234.,w);
        z+=23.*pad(x,4058.,4103.,4220.,4272.)*pad(w,196.,273.,307.,345.);
        z=mix(z,355.,under);
        // A second lip across the front of the compartment and two
        // small stays beside the handle. Keep the offsets coarse here.
        return z+7.*bead(x-3925.,17.)*step(295.,222.,w)
                +4.5*pad(x,4090.,4120.,4222.,4271.)*pad(w,255.,339.,360.,398.);
    }
    double recessed=tail*drop*reach;
    double u=x-3797.,v=y+168.;
    double stamp=pad(u,-120.,-92.,60.,103.)*pad(v,-151.,-127.,108.,133.);
    h+=8.4*stamp*std::max(bead(v+u*1.34,21.),bead(v-u*1.34,23.));
    h+=4.4*pad(x,3432.,3466.,3667.,3683.)*bead(w-294.,15.);
    h=mix(h,331.,recessed);
    // Crossed tooling beads in the forward right recess, then a
    // shorter transverse pair in the low pan.
    h+=recessed*(6.8*std::max(bead(y-187.,18.),bead(x-4048.,19.))
        +4.8*bead(y+165.,21.)+5.6*bead(x-4215.,20.));
    return h;
}
BodyPanel basin(bool lining){
    Patch p{lining?"Lower tub":"Cargo floor pan",{},false},q{p.name+" underside",{},false};
    std::vector<double> xs{3361.,3368.,3387.,3419.,3434.,3448.,3461.,3474.,3490.,3520.,3572.,
        3610.,3641.,3663.,3681.};
    for(int k=0;k<29;++k)xs.push_back(3690.+14.*k);
    for(double x:{4110.,4150.,4184.,4203.,4213.,4221.,4233.,4247.,4266.,4285.,4303.,
            4320.,4332.,4346.,4356.,4365.,4378.,4385.,4389.})xs.push_back(x);
    if(!lining){xs.push_back(4399.);xs.push_back(4406.);}
    std::vector<double> ys{-442.,-429.,-420.,-403.,-391.,-379.,-363.,-342.,-328.,-315.};
    for(int k=0;k<45;++k)ys.push_back(-308.+14.*k);
    for(int k=9;k>=0;--k)ys.push_back(-ys[k]);
    for(double x:xs){
        auto& outer=p.poles.emplace_back();auto& inner=q.poles.emplace_back();
        for(double y:ys){
            if(lining)y+=26.*step(412.,442.,std::abs(y))*(y>0?1.:-1.);
            double z=top(x,y,lining);
            // Increase the vertical offset through the steep flanks.
            // The shared X/Y knots make both skins explicit graphs
            // even where the shelf curves around a corner.
            double dx=(top(x+.5,y,lining)-top(x-.5,y,lining));
            double dy=(top(x,y+.5,lining)-top(x,y-.5,lining));
            double dz=(lining?4.25:1.8)*std::hypot(1.,dx,dy);
            outer.emplace_back(x,y,z);inner.emplace_back(x,y,z-dz);
        }
    }
    return {p.name,closeSheet(p,q)};
}
BodyPanel gutter(){
    Patch p{"Cargo side flange R",{},false};
    for(double x:{3361.,3370.,3408.,3434.,3454.,3488.,3518.,3570.,3617.,3679.,3715.,3769.,
             3789.,3806.,3824.,3851.,3887.,3931.,3951.,3974.,3990.,4020.,4065.,4122.,4201.,4234.,
             4257.,4266.,4315.,4340.,4364.,4381.,4398.,4406.}){
        auto& row=p.poles.emplace_back();
        double edge=538.+47.*step(3909.,4077.,x)+94.*step(3994.,4093.,x)-124.*step(4200.,4377.,x);
        double groove=pad(x,3388.,3435.,4179.,4223.);
        for(auto c:Poly{{443.2,0},{449.,0},{456.,0},{461.,1.6},{466.,3.5},{470.,3.8},
                {474.,3.4},{478.,.2},{482.,0},{500.,0},{512.,0},{523.,0},{532.,1.6},{538.,2.5}}){
            double y=c.x+(edge-538.)*step(494.,538.,c.x);
            row.emplace_back(x,y,558.5+groove*c.y);
        }
    }
    return {p.name,closeSheet(p,V{0,0,-1.75})};
}
BodyPanel opposite(BodyPanel p){
    p.name.back()='L';
    for(auto& face:p.faces){
        for(auto& row:face.poles)for(auto& v:row)v=mirrorY(v);
        face.flip=!face.flip;
    }
    return p;
}
} // namespace
BodyPanel lowerTub(){return basin(true);}
std::vector<BodyPanel> rearDeck(){
    auto edge=gutter();
    std::vector<BodyPanel> parts{basin(false),edge,opposite(edge),benchPan()};
    for(auto& p:seatTransition())parts.emplace_back(std::move(p));
    return parts;
}
void addDeck(Model& model){
    for(auto& p:rearDeck())
        model.add("Aperture supports",p.name,Paint,openings::pierce(adaptiveBand(p.faces,.087),p.name),Print::Skip,
                  "Separate cargo pressings from cut shell views. Profiles, heights and attachment details inferred");
}
} // namespace p2::cabin
