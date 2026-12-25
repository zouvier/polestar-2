#include "p2/shocks.hpp"
#include <cmath>

namespace p2::shock {
namespace {
// Approximate static stack. Angles and heights are local to the strut.
// XZ of a machining sketch becomes (aft, -outward) when turned upright.
using Parts=std::vector<Unit>;
using profile::Recipe;
using profile::Feature;
using profile::axis;
Unit& turned(Parts& out,std::string name,Mat mat,Poly p,int n=96){
    auto& u=out.emplace_back(Unit{name,mat,{},{}});
    u.axial.turn(std::move(p),n);
    return u;
}
Poly polygon(P o,double r,int n,double phase=0.){
    Poly outline;
    for(int i=0;i<n;++i)outline.push_back(o+polar(r,phase+2.*pi*i/n));
    return outline;
}
void lowerLeg(Parts& out){
    // Low accessible adjuster and captive stem below the split knuckle.
    auto& dial=turned(out,"Damper adjuster",Gold,{{0.,-29.},{8.8,-29.},{9.95,-28.1},
        {9.95,-19.7},{8.9,-19.},{6.2,-19.},{6.2,-16.9},{3.1,-16.9},{3.1,2.},{0.,2.}},120);
    for(int i=0;i<36;++i)
        dial.axial.bore(axis(.59,-31.,-17.5),polar(10.16,2.*pi*i/36.),12);
    turned(out,"Adjuster collar",Alloy,{{4.,-16.},{7.2,-16.},{8.,-15.2},{8.,-10.},
        {16.7,-10.},{17.8,-8.5},{17.8,-4.},{15.5,-2.},{15.5,.8},{4.,.8}});
    turned(out,"Damper foot",Graphite,{{4.2,1.6},{21.7,1.6},{24.5,3.7},{24.5,11.3},
        {23.55,12.7},{21.6,14.2},{21.,27.},{16.5,27.},{16.5,31.},{4.2,31.}});
    turned(out,"Strut guide band",Chrome,{{17.6,28.},{23.4,28.},{24.3,28.8},
        {24.3,35.},{23.,36.},{17.6,36.}});
    // The service diagram places the base of the barrel above the
    // driveshaft. Raise the compact adjuster stack with the new saddle.
    for(auto& u:out){
        for(auto* batch:{&u.axial.add,&u.axial.cut})
            for(auto& feature:*batch)
                for(auto& point:feature.outline)point.y+=128.;
    }
    turned(out,"Inverted damper",Black,{{0.,164.8},{26.4,164.8},{28.2,165.9},
        {28.2,224.},{27.65,225.2},{27.65,234.},{29.8,236.},{30.6,242.},
        {30.6,265.},{31.4,267.},{31.4,271.},{29.3,272.8},{29.3,309.},
        {28.4,310.},{23.05,310.},{23.05,291.},{0.,291.}});
    turned(out,"Strut sleeve",Sill,{{28.85,225.4},{29.35,225.4},{29.35,233.8},{28.85,233.8}});
    auto& lug=out.emplace_back(Unit{"Roll link bracket",Black,{},{}});
    lug.axial.turn({{31.41,238.},{33.85,238.},{34.25,239.},{34.25,261.},{31.51,261.}},96);
    lug.transverse.extrude(roundCorners({{31.,242.},{45.,217.},{63.,216.},{69.,228.},
                              {69.,251.},{35.,259.},{32.,258.}},4.),-4.,4.);
    lug.transverse.bore(axis(6.8,-9.,9.),{55.2,232.5});
    auto& loop=out.emplace_back(Unit{"Brake hose bracket",Graphite,{},{}});
    loop.axial.turn({{30.1,224.7},{32.4,224.7},{32.4,235.7},{30.1,235.7}},96);
    loop.transverse.extrude(roundCorners({{-30.6,226.7},{-40.,222.7},{-54.,222.7},
                   {-57.,231.7},{-53.,240.7},{-38.,240.7},{-30.6,234.7}},3.),-2.,2.);
    loop.transverse.bore(axis(5.2,-6.,6.),{-46.,231.7});
}
void springBase(Parts& out){
    auto& seat=turned(out,"Coil lower seat",Black,{{32.2,267.},{38.,267.},
        {42.,272.},{48.,276.},{69.,280.},{76.,283.},{81.,291.},{81.,295.},
        {78.4,295.},{75.2,290.},{70.3,287.},{57.,287.},{44.,283.},{39.,280.},
        {34.2,277.},{32.2,277.}},128);
    for(int i=0;i<8;++i){
        auto c=polar(53.,(i+.5)*pi/4.);
        seat.axial.bore(axis(4.1,269.,291.),c,28);
    }
    turned(out,"Coil lower pad",Seal,{{54.,288.},{70.6,288.},{73.6,290.8},{75.5,296.},
        {73.5,296.},{71.5,293.},{56.,293.},{51.,298.},{49.,296.},{49.,292.}});
    turned(out,"Strut piston",Chrome,{{0.,292.},{21.4,292.},{22.1,295.},{22.1,397.},
        {20.6,404.},{12.2,404.},{12.2,505.},{8.1,509.},{8.1,573.},{7.3,574.},{0.,574.}});
    Poly folds{{32.,299.},{37.,299.},{39.,301.},{39.,306.},{36.5,307.}};
    for(int i=0;i<17;i++){
        double z=308.+7.4*i;
        for(auto p:Poly{{36.,0.},{41.1,2.25},{41.1,4.5},{36.,6.7}})
            folds.emplace_back(p.x,p.y+z);
    }
    folds.insert(folds.end(),{{36.,437.},{33.7,441.},{29.6,441.},{29.6,436.5}});
    for(int i=16;i>=0;--i){
        double z=308.+7.4*i;
        for(auto p:Poly{{32.4,6.55},{36.8,4.1},{36.8,2.74},{32.4,.4}})
            folds.emplace_back(p.x,p.y+z);
    }
    turned(out,"Dust bellows",Seal,std::move(folds),72);
    turned(out,"Strut jounce stop",Gold,{{13.4,408.},{23.,408.},{26.,411.},{26.,419.},
        {23.,421.},{26.,424.},{26.,437.},{23.,440.},{27.8,442.},{27.8,457.},
        {30.6,458.},{30.6,466.},{26.,468.},{13.4,468.}});
    turned(out,"Coil upper pad",Seal,{{52.,461.},{56.5,456.},{71.,456.},{73.,452.},
        {75.,452.},{75.,458.},{72.,461.}});
    turned(out,"Coil upper seat",Black,{{32.,462.},{48.2,462.},{54.3,462.4},
        {72.,462.4},{76.4,461.},{78.2,461.},{76.4,465.},{73.5,466.2},{54.5,466.2},
        {50.3,471.4},{32.,471.4}});
}
// The six visible sites on two donor cuts disagree with equal 120 degree
// spacing. This is the reconstruction sketch, looking up the strut axis.
// The radius and the phase still need a physical survey.
const Poly towerSites{polar(65.,40.*deg),polar(65.,180.*deg),polar(65.,290.*deg)};
Poly mountOutline(double inset){
    // External tangents between the circular base and three rounded ears.
    // Using the same inset for both preserves the tangent directions.
    const auto core=polar(4.,70.*deg);
    struct Ear{P c;double first,last;};
    std::vector<Ear> ears;
    for(const auto c:towerSites){
        auto d=c-core;
        double a=std::atan2(d.y,d.x);
        while(!ears.empty()&&a<ears.back().first)a+=2.*pi;
        double t=std::acos((60.-13.)/length(d));
        ears.push_back({c,a-t,a+t});
    }
    Poly path;
    auto arc=[&](P c,double r,double lo,double hi,double angle){
        int n=std::max(1,int(std::ceil((hi-lo)/(angle*deg))));
        for(int i=0;i<=n;i++)path.emplace_back(c+polar(r-inset,mix(lo,hi,i/double(n))));
    };
    for(size_t i=0;i<ears.size();i++){
        auto p=ears[i];
        arc(p.c,13.,p.first,p.last,5.);
        arc(core,60.,p.last,i+1<ears.size()?ears[i+1].first:ears.front().first+2.*pi,3.);
    }
    return path;
}
void upper(Parts& out){
    // Nominal service-part envelope only. A cutaway can distinguish
    // the races and the separate upper spring pan and resilient block.
    auto& bearing=turned(out,"Thrust bearing",Graphite,{{17.5,472.5},{32.,472.5},
        {33.2,474.},{33.2,480.},{32.2,481.},{33.1,484.},{33.1,491.},{37.,494.},
        {50.9,495.},{53.5,497.},{53.5,501.7},{51.7,502.4},{51.7,507.4},
        {53.5,508.},{53.5,514.8},{51.9,516.5},{38.4,516.5},{34.,513.5},
        {22.,494.},{17.5,490.}},112);
    for(int i=0;i<32;i++)
        bearing.axial.bore(axis(2.05,506.8,519.),polar(41.8,i*pi/16.),16);
    turned(out,"Strut insulator",Seal,{{13.25,492.},{17.,492.},{22.1,496.3},
        {30.5,511.},{33.,516.4},{33.,519.4},{20.5,519.4},{20.5,528.},
        {9.35,528.},{9.35,509.},{13.25,506.}});
    // The cover turns down around a separate backing. The flanged
    // inserts meet the shanks, independently of both plate outlines.
    auto& cap=out.emplace_back(Unit{"Tower plate",Black,{},{}});
    cap.axial.extrude(mountOutline(0.),523.5,537.);
    cap.axial.cut.push_back({Feature::Extrusion,mountOutline(2.8),{},522.,533.55});
    cap.axial.bore(axis(17.,532.,540.),{},88);
    for(auto c:towerSites)cap.axial.bore(axis(7.67,532.,540.),c,56);
    auto& back=out.emplace_back(Unit{"Tower backing",Graphite,{},{}});
    back.axial.extrude(mountOutline(3.2),520.45,533.10);
    back.axial.bore({{0.,519.},{22.,519.},{22.,530.},{17.,532.},{17.,535.},{0.,535.}},{},88);
    for(auto c:towerSites)back.axial.bore(axis(7.67,517.,535.),c,56);
    int slot=0;
    for(auto c:towerSites){
        auto& insert=out.emplace_back(Unit{"Tower insert "+std::to_string(++slot),Alloy,{},{}});
        insert.axial.add.push_back({Feature::Turning,{{4.5,518.65},{8.7,518.65},
            {9.05,519.},{9.05,519.95},{7.15,519.95},{7.15,536.7},{4.5,536.7}},c,0.,0.,56});
    }
    auto& tower=turned(out,"damper tower",Paint,{{91.4,409.},{94.2,409.},{95.1,416.},
        {95.1,480.},{94.1,490.},{91.7,494.},{91.7,521.},{89.6,531.6},
        {84.8,537.9},{78.5,541.2},{49.3,541.2},{45.6,544.8},{33.75,544.8},
        {33.75,541.8},{44.6,541.8},{48.3,538.3},{78.,538.3},{82.7,535.6},
        {86.8,530.3},{88.8,520.6},{88.8,493.3},{91.1,489.},{92.,480.},{92.,416.}},144);
    tower.sheet=true;
    for(auto c:towerSites)
        tower.axial.bore(axis(5.5,532.,548.),c,48);
    turned(out,"Mount centre collar",Seal,{{9.1,537.45},{36.8,537.45},{38.8,538.4},
        {38.8,540.3},{36.1,540.7},{31.4,540.7},{30.4,541.9},{30.4,545.},
        {26.,548.5},{16.,551.},{9.1,551.}});
    turned(out,"Strut head washer",Chrome,{{9.05,552.},{17.,552.},{17.,554.},{9.05,554.}});
    auto& nut=out.emplace_back(Unit{"Strut rod nut",Brake,{},{}});
    nut.axial.extrude(polygon({},14.2,6),555.,565.);
    nut.axial.turn({{0.,564.},{11.,564.},{11.,567.},{10.,568.5},{0.,568.5}},56);
    nut.axial.bore(axis(9.,554.,570.),{},64);
    int k=0;
    for(auto c:towerSites){
        auto& screw=out.emplace_back(Unit{"Tower screw "+std::to_string(++k),Brake,{},{}});
        screw.axial.pin(3.95,518.,544.,c,48);
        screw.axial.pin(10.2,542.,544.45,c,56);
        screw.axial.extrude(polygon(c,7.55,6),544.15,549.2);
    }
}
} // namespace
std::vector<Unit> front(){
    Parts out;
    lowerLeg(out);springBase(out);upper(out);
    return out;
}
void addFront(Model& m){
    addUnits(m,true);
    std::vector<V> path;
    int n=260;
    for(int i=0;i<=n;++i){
        double t=double(i)/n;
        double h=t-.49*std::sin(2*pi*t)/(2*pi);
        double r=65.-3.*ease((std::abs(t-.5)-.27)/.23);
        P p=polar(r,t*2.*pi*3.64-1.07);
        path.emplace_back(p.x,p.y,mix(301.3,447.8,h));
    }
    m.both("Suspension","Front Road coil",Black,tube(path,7.12,16).Transform(frame(true)),
           Print::Skip,"Approximate installed spring envelope. Free length, rate, end seats and wire size unknown");
}
} // namespace p2::shock
