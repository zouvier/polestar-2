#include "p2/uprights.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2::posts {
namespace {
// Local wrap sections at changes of direction. Follows the package
// of the two adjacent pressings. No weld layout or strength implied.
struct Transition {
    Patch f,b;
    Transition(std::string label):f{"Post transition "+label+" R",{},false},
                                   b{f.name+" inside",{},true}{}
    void row(){f.poles.emplace_back();b.poles.emplace_back();}
    void station(V pos,V delta){
        f.poles.back().push_back(pos);b.poles.back().push_back(pos+delta);
    }
    BodyPanel finish(){return {f.name,closeSheet(f,b)};}
};
constexpr double across[]{-1.,-.984,-.939,-.86,-.78,-.66,-.37,0.,.37,.66,.78,.86,.939,.984,1.};
BodyPanel knee(){
    // Close the open end ahead of the front seal. Recess the centre
    // of the return to keep the screen edge and forward cowl free.
    Transition t("A pillar");
    for(double f:across){
        t.row();
        double edge=ease((std::abs(f)-.81)/.15);
        double angle=ease((f+.72)/1.39);

        auto p=[&](double y,double z,double dy,double dz,double rise=0.,double flare=0.){
            double x=1327.8+(60.-flare)*f;
            t.station({x,y,z+rise*(1.-edge)},{0.,dy,dz});
        };
        p(669.,967.65,0.,1.55);
        p(677.,967.65,0.,1.55);
        p(687.,967.65,0.,1.55);
        p(701.,967.65,0.,1.55);
        p(708.,967.65,.05,1.55);
        p(711.,968.,-.34,1.5);
        p(714.,970.,-1.06,1.15,.3);
        p(716.,972.7,-1.03,1.13,.8);
        p(721.,974.2,-.16,1.53,1.2);
        p(729.,973.7,.22,1.52,1.8);
        p(741.,970.,.29,1.5,.9);
        p(749.+angle,968.1,.3,1.55,0.,1.);
        p(752.,967.9,.05,1.55,0.,3.);
    }
    return t.finish();
}
BodyPanel saddle(bool rear){
    // Taper the upper ear to follow the falling line over the hatch.
    // Return the inboard edge over the cut of the post.
    Transition t(rear?"C outer":"B outer");
    for(double f:across){
        t.row();
        double c=rear?3346.:2563.,half=rear?58.:61.;
        double x=c+half*f;
        double h=rear?1293.7:1354.7;
        double y=rear?624.:612.;
        double edge=ease((std::abs(f)-.65)/.29);
        auto p=[&](double a,double z,double dy,double dz,double reach=0.){
            double nx=x+reach*((rear?-12.:0.)+(rear?4.:14.)*f);
            t.station({nx,a+reach*1.8*edge,z},{0.,dy,dz});
        };
        p(y,h,0.,1.46);
        p(y-5.,h,0.,1.46);
        p(y-8.,h,0.,1.46);
        double k=rear?591.65:586.95;
        double hi=rear?1332.-12.*f:1401.;
        p(k+11.,h+.1,.19,1.44);
        p(k+7.,h+1.,.75,1.27);
        p(k+5.,h+3.3,1.29,.69,.12);
        p(k+4.,h+6.,1.46,.24,.2);
        p(k+3.,mix(h,hi,.41),1.46,.12,.36);
        p(k+1.,mix(h,hi,.61),1.46,.05,.55);
        p(k,mix(h,hi,.75),1.46,0.,.68);
        p(k,mix(h,hi,.89),1.46,0.,.86);
        p(k,hi,1.46,0.,1.);
    }
    return t.finish();
}
BodyPanel land(bool rear){
    Transition t(rear?"C inner":"B inner");
    for(double f:across){
        t.row();
        double x=(rear?3344.:2565.)+(rear?49.:55.)*f;
        double bottom=rear?1293.7:1354.7;
        double top=rear?1311.35-10.5*f:1364.1;
        double bias=rear?0.:.51*std::abs(f);
        auto p=[&](double y,double z,double dy,double dz){
            t.station({x,y,z},{0.,dy,dz});
        };
        p(rear?579.:578.,bottom,0.,1.43);
        p(575.,bottom,0.,1.43);
        p(569.,bottom,0.,1.43);
        p(566.,bottom+.15,.37,1.38);
        p(565.,bottom+.97,1.27,.71);
        p(564.85,mix(bottom,top,.26),1.44,0.);
        p(564.85,mix(bottom,top,.53),1.44,0.);
        p(565.1,top-1.9,1.39,-.2);
        p(565.8,top-.34,.79,-1.16);
        p(568.,top,0.,-1.43);
        p(572.,top-.22+bias,0.,-1.43);
        p(579.,top-.52+bias,0.,-1.43);
    }
    return t.finish();
}
} // namespace
std::vector<BodyPanel> joints(){
    return {knee(),saddle(false),saddle(true),land(false),land(true)};
}
} // namespace p2::posts
