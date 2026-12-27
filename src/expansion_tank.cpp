#include "p2/expansion_tank.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2::cooling {
namespace {
// Estimated vehicle mm. One shared envelope for the two catalogue
// alternatives. The neck, beads and bolt seats are inspection geometry.
constexpr P neck{976.,258.};
constexpr double lugY=392.;
struct Mount {const char* name; double x,z,inside,outside;};
// Small existing openings in the right apron web. The two shoulder
// stations allow for the change in web slope over each bushing face.
constexpr Mount mounts[]={
    {"front",855.,788.,417.48,420.68},
    {"middle",914.,765.,417.79,420.49},
    {"rear",970.,805.,417.42,421.38}
};
constexpr double ears[]={852.,984.};
using Pieces=std::vector<Solid>;

Solid vertical(P p,double r,double a,double b){
    return Solid::Cylinder(b-a,r,r,{48}).Translate({p.x,p.y,a});
}

// A rounded rectangular mould with a fuller aft shoulder at the neck.
// The two raised flanges and their shallow reveal are integral to the
// body. The inside follows a smoother course past the joining plane.
Solid mould(bool inside){
    Bands loops;
    auto row=[&](double z,double rx,double ry,double dx=0.,double dy=0.){
        Loop line;
        for(int i=0;i<96;++i){
            auto u=polar(1.,2.*pi*i/96.);
            double k=std::pow(std::pow(std::abs(u.x),3.1)+
                              std::pow(std::abs(u.y),3.1),-1./3.1);
            line.emplace_back(923.+dx+rx*k*u.x,286.+dy+ry*k*u.y,z);
        }
        loops.push_back(std::move(line));
    };
    if(inside){
        row(671.3,32.,29.,-4.,3.);row(672.9,53.,47.,-4.,3.);
        row(677.1,70.,62.,-3.,2.);row(684.6,83.,74.,-2.,1.);
        row(694.2,91.,81.7,-1.);row(706.4,95.,86.2);
        row(718.,96.8,87.8);row(733.,95.4,86.2,1.);
        row(745.,91.,81.5,3.,-1.);row(754.,81.,71.,5.,-2.);
        row(760.,64.,56.,7.,-3.);row(763.,45.,37.,9.,-4.);
        row(764.7,21.,17.,10.,-5.);
    }else{
        row(668.,32.,29.,-4.,3.);row(669.7,53.5,47.5,-4.,3.);
        row(674.,71.,63.,-3.,2.);row(682.,85.,76.,-2.,1.);
        row(692.7,94.,84.5,-1.);row(706.,98.2,89.4);
        row(714.,99.4,90.5);row(714.7,100.6,91.6);
        for(P p:Poly{{104.,715.},{105.,715.8},{105.,717.6},{104.4,718.1},
                {102.4,718.4},{102.4,719.3},{104.4,719.6},{105.,720.1},
                {105.,721.9},{104.,722.7},{100.7,723.},{99.8,724.}})
            row(p.y,p.x,p.x-9.);
        row(733.5,98.6,89.4,1.);row(746.5,94.,84.3,3.,-1.);
        row(756.6,83.,73.,5.,-2.);row(763.1,65.,57.,7.,-3.);
        row(766.3,45.5,37.5,9.,-4.);row(768.,21.,17.,10.,-5.);
    }
    return loftRings(loops);
}

Solid filler(){
    auto station=revolved({{0.,749.},{29.,749.},{28.,761.},{26.,765.},
        {23.5,766.5},{23.5,768.6},{21.,770.},{20.6,772.},
        {22.,773.},{22.,774.6},{20.6,775.3},{20.6,778.6},
        {20.,780.},{18.,780.6},{0.,780.6}},80);
    return station.Rotate(90.).Translate({neck.x,neck.y,0.});
}
Solid cap(){
    // Scalloped grip, smooth inner pilot and closed roof. No implied
    // pressure hardware, threads, release motion or seal geometry.
    Bands bands;
    for(auto [r,z,t]:std::vector<std::array<double,3>>{
            {26.5,771.8,0.},{27.6,772.7,0.},{27.6,774.,0.},
            {26.5,774.9,0.},{25.6,776.,.7},{25.5,778.,1.},
            {25.1,789.,1.},{24.8,791.4,.87},{23.4,793.,.42},
            {21.,794.,0.},{17.,794.6,0.},{12.,795.,0.}}){
        auto& line=bands.emplace_back();
        for(int n=0;n<96;++n){
            double a=n*pi/48.;
            P p=polar(r+t*3.*ease(.5+.76*std::cos(8.*a)),a);
            line.emplace_back(p.x,p.y,z);
        }
    }
    auto hollow=revolved({{0.,770.},{23.6,770.},{22.6,774.},
        {22.6,780.9},{15.9,780.9},{15.9,774.},{15.,773.},
        {12.7,773.},{12.7,785.},{11.,786.5},{0.,786.5}},80);
    auto cover=loftRings(bands)-hollow.Rotate(90.);
    // Shallow raised thumb pad on the grip, independent of any markings.
    auto pad=roundedPlate(rect(-16.,-4.,16.,4.,3.),793.6,796.2,.9);
    return (cover+pad).Translate({neck.x,neck.y,0.});
}

// Axial coordinate zero is the open end, positive points out of the
// assembly. Keep a straight shank between the hose stop and end bead.
Solid spigot(double r,double base){
    return revolved({{0.,base},{r+4.,base},{r+2.,-24.},
        {r+3.,-22.5},{r+3.,-20.3},{r+2.3,-19.6},{r,-19.},
        {r,-6.8},{r+1.2,-5.6},{r+1.2,-3.4},{r-.2,-.6},
        {r-.8,0.},{0.,0.}},48);
}
Solid boss(double x){
    // A socket in the underside of each ear centres over the carrier.
    auto flange=roundedPlate(rect(x-11.,338.,x+11.,403.,7.),713.,719.,1.3);
    auto collar=vertical({x,lugY},10.4,709.5,724.5);
    Pieces parts{flange,collar};
    for(double dx:{-7.,7.}){
        auto web=sectionPrism({{338.,718.},{338.,738.},{357.,738.},
                               {391.,722.},{391.,718.}},-1.5,1.5);
        parts.push_back(web.Rotate(0.,0.,90.).Translate({x+dx,0.,0.}));
    }
    return unite(parts)-vertical({x,lugY},6.86,708.,714.1)
                       -vertical({x,lugY},3.6,712.,726.);
}
Solid body(){
    Pieces outer{mould(false),filler(),
        spigot(7.,-62.).Rotate(180.).Translate({961.,166.,744.}),
        spigot(10.,-66.).Rotate(0.,0.,-90.).Translate({1055.,251.,694.})};
    for(double x:ears)outer.push_back(boss(x));
    // Reserve a blind, keyed level-device land below the joint. It has
    // no contact pins, wire, sensor internals or assigned connector.
    outer.push_back(sectionPrism(rect(873.,681.,899.,701.,4.),148.,222.));
    outer.push_back(sectionPrism(rect(871.,679.,901.,703.,5.),159.,163.));
    auto pocket=sectionPrism(rect(876.5,685.,895.5,697.,2.),146.,166.)
               +box({886.,156.,697.},{6.,20.,3.});
    auto fill=vertical(neck,16.6,734.,783.);
    auto side=cylinderY(4.8,164.,245.,961.,744.,48);
    auto lower=vertical({0.,0.},7.6,973.,1057.).Rotate(0.,90.).Translate({0.,251.,694.});
    return unite(outer)-mould(true)-pocket-fill-side-lower;
}

Solid cradle(){
    // Pierced web and two short shelves. The flanged bosses sit between
    // removable fasteners and the three independent web bushings.
    auto face=sectionPrism(roundCorners({{836.,704.},{836.,728.},{842.,789.},
          {848.,800.},{862.,800.},{911.,780.},{962.,816.},{979.,816.},
          {1000.,723.},{1000.,704.}},6.),404.,409.);
    Pieces outer{face},holes;
    holes.push_back(sectionPrism(roundCorners({{850.,723.},{855.,769.},
             {899.,748.},{897.,723.}},7.),402.,411.));
    holes.push_back(sectionPrism(roundCorners({{929.,723.},{928.,756.},
             {964.,781.},{977.,723.}},7.),402.,411.));
    for(auto a:mounts){
        outer.push_back(cylinderY(9.6,407.,414.25,a.x,a.z,48));
        holes.push_back(cylinderY(3.55,402.,415.,a.x,a.z,48));
    }
    for(double x:ears){
        P p{x,lugY};
        outer.push_back(roundedPlate(rect(x-15.,378.,x+15.,409.,5.),702.,709.25,1.4));
        outer.push_back(vertical(p,8.6,694.,707.));
        outer.push_back(vertical(p,6.48,708.,713.65));
        for(double dx:{-11.,11.}){
            auto rib=sectionPrism({{382.,703.},{405.,690.},{408.,690.},
                                   {408.,705.},{382.,705.}},-1.55,1.55);
            outer.push_back(rib.Rotate(0.,0.,90.).Translate({x+dx,0.,0.}));
        }
        holes.push_back(vertical(p,3.26,696.5,715.));
    }
    return unite(outer)-unite(holes);
}
Solid bushing(Mount a){
    // The web opening is a 24-sided polygon with a nominal radius of
    // 5.4 mm. Both shoulders straddle it. No elastic insertion simulated.
    auto b=revolved({{3.24,414.55},{7.2,414.55},{7.85,415.2},
        {7.85,a.inside-.35},{7.5,a.inside},{4.97,a.inside},
        {4.97,a.outside},{7.2,a.outside},{7.2,422.65},
        {6.15,423.95},{3.24,423.95}},48);
    return b.Translate({a.x,0.,a.z});
}
// Smooth fastener envelopes with a shouldered flange and recessed hex.
// The two display lengths and bearing faces refer only to these seats.
Solid screw(double depth){
    auto blank=revolved({{0.,-depth},{2.38,-depth},{3.,.68-depth},
        {3.,0.},{6.7,0.},{7.,.3},{7.,1.3},{6.2,1.9},{5.4,1.9},
        {5.4,5.6},{4.95,6.1},{0.,6.1}},48);
    auto key=revolved({{0.,2.65},{2.85,2.65},{2.85,5.65},{3.3,6.2},{0.,6.2}},6);
    return blank-key;
}
} // namespace

void addExpansionTank(Model& m){
    auto add=[&](std::string detail,Mat finish,Solid shape){
        m.add("Cooling","Expansion tank "+detail+"R",finish,std::move(shape),Print::Skip,
              "Estimated right apron package. Tank revision unresolved. Unmeasured mounts, ports and cap under the front covers");
    };
    add("",NeutralPlastic,body());
    add("cap ",Black,cap());
    add("cradle ",Graphite,cradle());
    for(auto a:mounts){
        std::string root=std::string("web ")+a.name;
        add(root+" bushing ",Seal,bushing(a));
        add(root+" screw ",Chrome,screw(20.).Rotate(180.).Translate({a.x,403.75,a.z}));
    }
    for(double x:ears){
        add(x<900.?"front ear screw ":"rear ear screw ",Chrome,
            screw(27.5).Rotate(90.).Translate({x,lugY,724.75}));
    }
}
} // namespace p2::cooling
