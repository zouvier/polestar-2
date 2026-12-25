#include "liner_clips.hpp"
#include "p2/mouldings.hpp"
#include "p2/openings.hpp"
#include "p2/surface.hpp"
#include <cmath>
#include <stdexcept>

namespace p2 {
Moulding opposite(Moulding right){
    auto& wall=right.wall;
    if(!wall.name.ends_with(" R"))throw std::logic_error("Expected a right hand moulding");
    wall.name.back()='L';
    auto flip=[](BodyPanel& panel){
        for(auto& f:panel.faces){
            for(auto& row:f.poles)for(auto& p:row)p=mirrorY(p);
            f.flip=!f.flip;
        }
    };
    flip(wall);
    for(auto& rib:right.ribs)flip(rib);
    return right;
}
Solid moulded(const Moulding& m){
    auto shape=adaptiveBand(m.wall.faces,.046);
    if(!m.ribs.empty()){
        std::vector<Solid> ribs{shape};
        for(auto& r:m.ribs)ribs.push_back(adaptiveBand(r.faces,.043));
        shape=unite(ribs);
    }
    shape=openings::pierce(shape,m.wall.name);
    if(shape.Decompose().size()!=1)throw std::runtime_error("Detached rib in "+m.wall.name);
    return shape;
}
// Common local lands between the liner and blade. No OEM X station
// has been established for either fastener set.
double deflectorSeat(bool front,double y){
    y=std::abs(y);
    if(front)return 471.72-.05*(y-665.)+5.6*ease((619.-y)/48.);
    return 3207.3-.032*(y-729.);
}
namespace {
// Ahead of the tyres. Distinct from the optional accessory mudguards
// fitted on the trailing edge of the wheel opening. X, Y and Z are a
// trial installation. The photo grid only constrains local proportions.
double rearX(double y){return deflectorSeat(false,y)+.52;}
double ledge(double y){return 182.2+5.8*ease((y-706.)/112.);}
double frontX(double y){
    return deflectorSeat(true,y)-.48;
}
struct Strip {double y0,z0,y1,z1;};
Moulding rear(){
    // Silhouette of a 32260659 example. The lower edge is narrower
    // than the mounting land. The shelf and its two lugs are integral.
    std::string name="Rear air deflector R";
    Patch p{name,{},false};
    for(auto s:std::vector<Strip>{{658,139,658,204},{659,134,659,209},{662,129,664,211},
               {668,126,691,213},{680,125,718,218},{710,124.8,728,218},{732,124,740,211},
               {750,123,765,212},{771,122,773,213},{786,121,779,217},{802,120,802,229},
               {814,120,811,234},{821,123,821,236},{824,128,831,237},{826,138,842,238},
               {829,145,848,238}}){
        auto& row=p.poles.emplace_back();
        for(double t:{0.,.08,.23,.46,.71,.93,1.}){
            double y=mix(s.y0,s.y1,t),z=mix(s.z0+11.,s.z1,t);
            row.emplace_back(rearX(y)+3.9*ease((190.-z)/60.),y,z);
        }
    }
    Moulding piece{{name,closeSheet(p,V{3.6,0,0})},{}};
    Patch rail{"Shelf",{},false};
    for(double y:{666.,670.,691.,716.,738.,762.,779.,794.,801.}){
        auto& row=rail.poles.emplace_back();
        for(double t:{0.,.333,.667,1.})
            row.emplace_back(rearX(y)+1.-16.7*t,y,ledge(y)+.77*t);
    }
    piece.ribs.push_back({rail.name,closeSheet(rail,V{0,0,3.2})});
    for(double center:{724.,789.}){
        Patch tab{"Catch",{},false};
        for(double y:{center-5.,center-4.,center+4.,center+5.}){
            auto& row=tab.poles.emplace_back();
            for(auto s:Poly{{-4.5,2.},{-8.,3.6},{-11.,6.7},{-14.,6.9},{-17.,6.4}})
                row.emplace_back(rearX(y)+s.x,y,ledge(y)+s.y);
        }
        piece.ribs.push_back({tab.name,closeSheet(tab,V{0,0,2.2})});
    }
    return piece;
}
// Two low tabs on the reverse of 32260659. The liner ends above
// those tabs. Carry a turned shoe from the inner through-hole and
// return it beneath both tongues. The identity, attachment and exact
// section of the adjoining trim are not established by the donor.
Moulding rearShoe(){
    std::string label="Rear deflector shelf R";
    Patch p{label,{},false},q{label,{},false};
    for(double y:{674.,675.,680.,692.,706.,718.,729.,738.,750.,768.,786.,800.,803.,804.}){
        auto& a=p.poles.emplace_back();
        auto& b=q.poles.emplace_back();
        auto point=[&](double x,double z,double dx,double dz){
            a.emplace_back(rearX(y)+x,y,ledge(y)+z);
            b.push_back(a.back()+V(dx,0,dz));
        };
        double crown=ease((y-705.)/12.)*ease((752.-y)/13.);
        double wing=1.-ease((y-678.)/12.)*ease((802.-y)/14.);
        point(-12.68,4.29,0.,1.36);
        point(-13.48,4.29,0.,1.36);
        point(-17.92,4.29,0.,1.36);
        point(-21.2,4.21,.23,1.74);
        point(-23.1,4.47,1.17,1.46);
        point(-24.1,5.69,1.89,.54);
        point(-24.1,8.6,1.92,-.17);
        point(-23.8,11.48,1.42,-1.35);
        point(-22.3,12.31,.57,-1.99);
        point(-18.4,12.35,0.,-2.07);
        point(-12.5,12.35,0.,-2.07);
        point(-8.2,12.51,.48,-2.11);
        point(-7.1,14.,1.83,-1.44);
        point(-7.1,15.3,2.05,-.4);
        point(-7.1,16.8,2.05,0.);
        point(-7.1,20.1+crown*7.,2.05,0.);
        point(-7.1,21.6+crown*12.-wing,2.05,0.);
    }
    return {{label,closeSheet(p,q)},{}};
}
Moulding front(){
    // The US detail shows a short inboard end separated in elevation
    // from the deep outboard foot. A shoulder blends them into one
    // blade as seen on a loose 31694435. Leave the break in the foot.
    std::string name="Front air deflector R";
    Patch p{name,{},false};
    for(auto s:std::vector<Strip>{{566,134,568,189},{567,123,569,195},{573,118,575,202},
                    {584,117,586,204},{598,118,598,205},{603,123,603,208},
                    {604,154,604,209},{608,163,608,210},{619,164,619,211},
                    {629,159,631,215},{634,136,639,218},{639,129,644,221},
                    {651,127,663,223},{685,127,692,222},{723,128,728,222},
                    {765,130,769,226},{811,131,803,231},{831,131,828,229},
                    {846,132,844,224},{850,136,849,214},{851,145,851,209}}){
        auto& row=p.poles.emplace_back();
        for(double t:{0.,.08,.21,.43,.61,.78,.94,1.}){
            double y=mix(s.y0,s.y1,t),z=mix(s.z0,s.z1,t);
            double bow=ease((194.-z)/45.)*(3.4+1.2*ease((y-738.)/85.)-18.8*ease((641.-y)/42.));
            row.emplace_back(frontX(y)-bow,y,z);
        }
    }
    Moulding piece{{name,closeSheet(p,V{-3.8,0,0})},{}};
    // Lap the tail of the splash shield from above, with a short step
    // to stay clear of its rolled corner. The apron remains removable.
    Patch lip{"Lap",{},false};
    for(auto s:Poly{{602.,174.9},{607.,174.75},{622.,174.65},{648.,175.35},
                    {677.,176.87},{716.,178.31},{751.,179.67},{778.,180.9},
                    {799.,182.7},{804.,184.2},{808.,186.8}}){
        auto& row=lip.poles.emplace_back();
        double root=frontX(s.x)-1.2,tip=436.8+8.*ease((s.x-792.)/16.);
        for(auto m:Poly{{0.,1.35},{.055,.59},{.14,0.},{.45,-.27},{.85,-.23},{1.,.21}})
            row.emplace_back(mix(tip,root,m.x),s.x,s.y+m.y);
    }
    piece.ribs.push_back({lip.name,closeSheet(lip,V{0,0,2.75})});
    // Turn the outer cheek back along the bow. The bottom is rounded
    // and has an open reverse, not a thick wedge in side elevation.
    Patch cheek{"Foot return",{},false};
    for(auto s:Poly{{134.,7.},{135.,12.},{138.,16.8},{145.,17.7},{154.,16.7},
                    {161.,13.5},{168.,8.2},{177.,6.1},{192.,5.9},{201.,5.}}){
        auto& row=cheek.poles.emplace_back();
        double y=845.1-5.2*ease((s.x-141.)/58.);
        double x=frontX(y)-4.6*ease((192.-s.x)/64.);
        for(auto m:Poly{{.0,.9},{.22,.24},{.43,0.},{.72,0.},{.94,-.34},{1.,-1.7}})
            row.emplace_back(x-1.55-m.x*s.y,y+m.y,s.x);
    }
    piece.ribs.push_back({cheek.name,closeSheet(cheek,V{0,3.15,0})});
    return piece;
}
void fixtures(std::vector<linerTrim::Part>& out,bool front){
    std::string label=front?"Front":"Rear";
    int n=0;
    for(auto h:openings::holes(label+" air deflector R")){
        std::string name=label+" deflector "+std::to_string(++n);
        V pos=h.origin;
        pos.x=deflectorSeat(front,pos.y)+(front?4.46:4.59);
        auto put=[&](const std::string& tag,Mat finish)->profile::Recipe&{
            return out.emplace_back(linerTrim::Part{name+tag,finish,{{0,1,0},{-1,0,0},{0,0,1},pos},{},{},{}}).y;
        };
        linerTrim::screw(put(" screw",Brake),0.);
        auto& r=put(" retainer",Graphite);
        if(!front&&n==2){
            // The moulded return in Lower sill already has a coaxial
            // 11 mm aperture. Extend the split nose past its back face.
            double shoulder=pos.x-3196.5;
            r.turn({{2.94,.89},{3.64,.89},{3.76,1.46},{3.76,9.09},
                    {6.55,9.09},{6.55,shoulder-.23},{5.16,shoulder-.23},
                    {5.16,shoulder+2.98},{6.21,shoulder+3.29},{6.21,shoulder+3.77},
                    {4.17,shoulder+6.56},{2.94,shoulder+6.56}},48);
            r.cut.push_back({profile::Feature::Extrusion,rect(-.61,-8.,.61,8.),{},shoulder+.32,21.});
        }else{
            double stop=front?9.36:11.67;
            double stem=front?3.5:3.72;
            r.turn({{2.94,.89},{stem-.11,.89},{stem,1.46},{stem,stop},
                    {6.37,stop},{6.37,stop+1.17},{5.03,stop+1.87},
                    {5.03,15.08},{4.23,15.67},{2.94,15.67}},48);
        }
    }
}
} // namespace
// Loose 30640602 envelope. The six-lobe recess is illustrative. The
// shank and its receiver are separate smooth profiles without threads.
void linerTrim::screw(profile::Recipe& r,double seat){
    Poly body{{0,-3.5},{4.8,-3.5},{7.1,-2.6},{7.4,-2.},
              {7.4,-.3},{7.1,0.},{3.02,0.},{2.71,.37},
              {2.71,14.},{1.7,15.5},{0,15.5}};
    for(auto& p:body)p.y+=seat;
    r.turn(std::move(body),48);
    Poly socket;
    for(int i=0;i<60;i++)socket.push_back(polar(2.18+.37*std::cos(pi*i/5.),pi*i/30.));
    r.cut.push_back({profile::Feature::Extrusion,std::move(socket),{},seat-4.,seat-1.4});
}
std::vector<linerTrim::Part> linerTrim::fixtures(){
    std::vector<Part> result;
    for(bool front:{true,false})p2::fixtures(result,front);
    return result;
}
std::vector<Moulding> airGuides(){
    auto f=front(),r=rear(),s=rearShoe();
    return {f,opposite(f),r,opposite(r),s,opposite(s)};
}
void addAirGuides(Model& m){
    for(auto& piece:airGuides()){
        bool fore=piece.wall.name.starts_with("Front");
        bool bracket=piece.wall.name.starts_with("Rear deflector shelf");
        m.add("Wheel wells",piece.wall.name,Seal,moulded(piece),Print::Skip,
            bracket?"Conjectural shoe engaging the two guide tongues. No OE dimensions":
            fore?"Aero blade from in-situ photographs. Hole locations and section assumed":
            "Early donor photo grid suggests ~93 mm lateral and ~21 mm vertical hole spacing. Trial installation");
    }
    for(auto& h:linerTrim::fixtures())
        m.both("Wheel wells",h.label,h.finish,
               profile::fromAxes(h.x,h.y,h.z,h.label).Transform(h.frame),Print::Skip,
               "Trial seat and sleeve. Liner screw envelope only, application and engagement unknown");
}
} // namespace p2
