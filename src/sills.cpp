#include "p2/sills.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>

namespace p2::sills {
namespace {
// Detached black shell. Both exposed cuts have a divider, two cross
// webs, a rounded inside corner and a falling shoulder on the outside.
// Width, height, offsets within the pressings and all gauges inferred.
// The same die section runs fore and aft. Only the wrappers change.
struct Fold {
    Patch front,back;
    double x=0.;
    Fold(const std::string& title):front{title,{},false},back{title+" reverse",{},true}{}
    void line(double u){
        x=u;front.poles.emplace_back();back.poles.emplace_back();
    }
    void point(double y,double z,double dy,double dz){
        front.poles.back().emplace_back(x,y,z);
        back.poles.back().emplace_back(x,y+dy,z+dz);
    }
    BodyPanel sheet(){return {front.name,closeSheet(front,back)};}
};
// The shallow top join sits below all three uprights. The lower fold
// stands clear of both the cover and the pack perimeter extrusion.
struct Station{double x,y,top,tip;};
constexpr Station sections[]{
    {1280.,810.,319.,194.},{1299.,810.,319.,190.},{1344.,810.8,319.,189.},
    {1395.,811.55,319.,189.},{1421.,811.85,319.,189.},{1448.,811.85,322.,189.},
    {1489.,811.85,332.,190.},{1578.,811.94,335.,192.},{1699.,812.37,335.,192.},
    {1882.,812.9,335.,192.},{1999.,813.7,335.,192.},{2180.,814.4,335.,192.},
    {2251.,815.,335.,192.},{2293.,815.1,329.,192.},{2329.,815.4,327.,192.},
    {2351.,815.43,327.,192.},{2435.,815.6,327.,192.},{2480.,815.8,327.,192.},
    {2533.,815.96,330.,192.},{2566.,815.96,335.,192.},{2697.,815.25,335.,192.},
    {2780.,814.54,335.,192.},{2880.,812.68,335.,192.},{2971.,810.5,335.,192.},
    {3023.,809.81,332.,192.},{3052.,808.7,321.,192.},{3084.,808.6,320.,192.},
    {3138.,808.6,320.,190.},{3151.,808.6,320.,191.},{3170.,808.6,320.,194.}
};
}
BodyPanel outer(){
    // Keep the original clip-bearing component ID. The independently
    // removable sill moulding and its supports remain outboard of it.
    Fold p("Inner sill R");
    for(auto [x,y,z,b]:sections){
        p.line(x);
        p.point(756.6,b,-1.5,0);
        p.point(756.6,b+.58*(200.-b),-1.5,0);
        p.point(756.6,201.,-1.5,0.56);
        p.point(757.2,202.,-.57,1.42);
        p.point(760.,202.45,0.,1.55);
        p.point(781.,202.45,0.,1.55);
        p.point(y-7.,202.47,-.28,1.53);
        p.point(y-3.,203.7,-.87,1.23);
        p.point(y,208.,-1.41,.61);
        p.point(y,215.,-1.54,0.);
        p.point(y,236.,-1.54,0.);
        p.point(y,251.,-1.54,0.);
        p.point(y-.5,255.,-1.5,-.4);
        p.point(y-4.2,259.,-1.37,-.72);
        p.point(y-4.5,265.,-1.5,0.);
        p.point(y-4.5,277.,-1.5,0.);
        p.point(801.7,286.,-1.25,-.83);
        p.point(792.,296.,-.99,-1.17);
        p.point(777.,306.,-.67,-1.36);
        p.point(759.,314.,-.44,-1.46);
        p.point(744.,317.7,-.28,-1.48);
        p.point(736.,318.,-.1,-1.4);
        p.point(734.5,318.,-.67,-1.31);
        p.point(733.5,318.35,-1.45,-.43);
        p.point(733.5,318.65+.38*(z-319.),-1.5,0.);
        p.point(733.5,z,-1.5,0.);
    }
    return p.sheet();
}
BodyPanel inner(){
    Fold p("Sill inboard wall R");
    for(auto [x,y,z,b]:sections){
        p.line(x);
        p.point(752.91,b,1.45,0);
        p.point(752.91,b+.52*(199.-b),1.45,0);
        p.point(752.91,200.,1.45,0.35);
        p.point(752.35,202.1,.63,1.34);
        p.point(750.,202.52,0.,1.48);
        p.point(725.,202.52,0.,1.48);
        p.point(701.,202.54,.21,1.47);
        p.point(696.,202.72,.63,1.31);
        p.point(693.,206.,1.26,.77);
        p.point(691.1,212.,1.49,.25);
        p.point(691.1,237.,1.5,0.);
        p.point(691.1,263.,1.5,0.);
        p.point(691.1,287.,1.5,0.);
        p.point(691.1,307.,1.49,-.06);
        p.point(691.5,314.,1.46,-.45);
        p.point(694.6,317.8,.64,-1.35);
        p.point(701.,318.35,.11,-1.5);
        p.point(718.,318.35,0.,-1.5);
        p.point(726.,318.1,.45,-1.44);
        p.point(728.8,318.,1.09,-1.07);
        p.point(729.64,318.32,1.46,-.48);
        p.point(729.64,318.65+.38*(z-319.),1.5,0.);
        p.point(729.64,z,1.5,0.);
        (void)y;
    }
    return p.sheet();
}

// The local sketch plane is (-Y,Z). The long direction turns to X
// on installation. Use six distinct window tools on a single profile.
profile::Recipe reinforcement(){
    profile::Recipe p;
    auto ring=[](Poly a){
        for(auto& q:a)q.x=-q.x;
        return a;
    };
    p.extrude(ring(roundCorners({{695.,211.},{696.,208.},{701.,206.5},
         {795.,206.5},{797.6,209.},{797.6,264.5},{795.1,271.4},
         {791.9,286.},{784.5,293.},{765.,304.1},{751.,309.},
         {714.,314.},{702.,314.},{697.,312.},{695.,308.}},4.,5)),1294.,3158.);
    auto window=[&](Poly loop){
        p.cut.push_back({profile::Feature::Extrusion,ring(loop),{},1289.,3163.});
    };
    for(auto [y0,y1]:Poly{{698.,745.4},{747.75,795.1}}){
        window(rect(y0,209.4,y1,232.6,2.3,5));
        if(y1<775.)window(rect(y0,235.,y1,269.4,1.8,4));
        else window(roundCorners({{y0,235.},{y1,235.},{y1,263.},{y1-1.35,269.4},
                                   {y0,269.4}},1.95,4));
    }
    window(roundCorners({{698.,271.8},{745.4,271.8},{745.4,306.2},
          {713.,310.6},{702.,310.6},{698.,308.}},2.4,5));
    window(roundCorners({{747.75,271.8},{792.1,271.8},{789.,284.5},{783.,290.3},
          {764.,301.3},{750.,306.1},{747.75,306.1}},1.85,5));
    return p;
}
void drain(const std::string& part,std::vector<openings::Hole>& out){
    // A low aperture in the outer lower cell is visible at each cut.
    // Keep one inferred pair, not a guessed pitch of mounting holes.
    if(part.starts_with("Sill six cell extrusion ")||part.starts_with("Inner sill ")){
        double sign=part.ends_with(" L")?-1.:1.;
        out.push_back({{2205.,sign*778.,206.},{0.,0.,1.},6.3,7.,56});
    }
}
void add(Model& model){
    auto shape=profile::mesh(reinforcement()).Rotate(0.,0.,-90.);
    for(bool right:{true,false}){
        std::string name=std::string("Sill six cell extrusion ")+(right?"R":"L");
        model.add("Aperture supports",name,Alloy,openings::pierce(right?shape:mirror(shape),name),
            Print::Skip,"Six longitudinal cells observed at two cuts. Section, gauges and installed reach inferred");
    }
}
double chord(const std::string& name){
    if(name.starts_with("Inner sill ")||name.starts_with("Sill inboard "))return .033;
    if(name.starts_with("Wheel arch jamb")||name.find("facing")!=std::string::npos)return .056;
    return 0.;
}
} // namespace p2::sills
