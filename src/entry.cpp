#include "p2/openings.hpp"
#include "p2/entry.hpp"
#include "p2/surface.hpp"
#include "p2/floor.hpp"
#include <algorithm>
#include <cmath>

namespace p2::entry {
namespace {
// Underside and exterior curves use separate control points so the
// upper step, the lower flange and the vertical wall all have depth.
struct Fold {
    Patch a,b;
    explicit Fold(const std::string& name):a{name,{},false},b{name+" inner",{},true}{}
    void line(double x){
        a.poles.emplace_back();b.poles.emplace_back();station=x;
    }
    void add(double y,double z,double dy,double dz){
        a.poles.back().push_back({station,y,z});
        b.poles.back().push_back({station,y+dy,z+dz});
    }
    BodyPanel close()const{return {a.name,closeSheet(a,b)};}
    double station=0.;
};
// Inner plastic rises towards the driver's hood release and wraps up
// behind the rear seat. The extent of each leg follows loose 31672314
// and 31672319 trim. The return profile is a design assumption.
BodyPanel scuff(bool rear){
    Fold p(rear?"Rear scuff trim R":"Front scuff trim R");
    Poly heights=rear?
        Poly{{2640,406},{2657,407},{2736,407},{2824,408},{2867,409},
             {2910,422},{2951,458},{2985,508},{3020,550},{3051,555},{3060,550}}:
        Poly{{1259,482},{1272,490},{1311,493},{1365,496},{1391,489},
             {1400,462},{1428,416},{1489,412},{1577,412},{1800,412},
             {2022,411},{2056,411},{2080,411}};
    for(auto [x,z]:heights){
        p.line(x);
        double y=rear?616.:603.+10.*ease((x-2014.)/62.);
        double outside=mix(650.,665.,ease((x-1365.)/120.));
        if(rear)outside=mix(664.,645.,ease((x-2930.)/90.));
        double floor=cabin::finish(x,y);
        // Follow the two smooth bends of the pan without cutting
        // through the local rise over the lateral battery bridge.
        if(!rear&&x>1700.&&x<2050.)floor=348.;
        double bottom=std::max(floor+5.,rear?306.:331.);
        double rise=z-bottom;
        p.add(y,bottom,2.8,-.3);
        p.add(y+1.,bottom+.24*rise,2.8,-.3);
        p.add(y+3.,bottom+.61*rise,2.8,-.2);
        p.add(y+5.,z-10.,2.8,-.4);
        p.add(y+6.,z-4.,2.6,-1.4);
        p.add(y+10.,z-.6,1.,-2.6);
        p.add(y+16.,z,0.,-2.8);
        p.add(outside-10.,z,0.,-2.8);
        p.add(outside-3.,z-.7,-.4,-2.8);
        p.add(outside,z-3.,-2.,-2.4);
        p.add(outside+1.,z-9.,-2.7,-.3);
        p.add(outside+1.6,z-20.,-2.7,-.1);
        p.add(outside+2.1,z-28.,-2.7,-.1);
    }
    return p.close();
}
// Painted outer landing over the hollow sill. Keep a continuous ledge
// under the brightwork and a folded downward outboard edge.
BodyPanel ledge(bool rear){
    Fold p(rear?"Rear entry ledge R":"Front entry ledge R");
    Poly top=rear?Poly{{2532,344},{2546,345},{2582,346},{2646,346},{2825,346},
                   {2930,346},{3012,347},{3033,351}}:
          Poly{{1476,341},{1498,345},{1543,346},{1594,346},{2040,346},{2165,346},
                   {2225,346},{2275,346},{2295,348}};
    for(auto [x,z]:top){
        p.line(x);
        double h=rear?330.:322.+5.*ease((x-1680.)/624.);
        p.add(696.,h,1.7,0.);
        p.add(696.,mix(h,z,.5),1.7,0.);
        p.add(697.,z-2.6,1.25,-.95);
        p.add(701.,z,.5,-1.5);
        p.add(713.,z,0.,-1.6);
        p.add(740.,z,0.,-1.6);
        p.add(754.,z-.2,0.,-1.6);
        p.add(759.,z-1.,-.55,-1.5);
        p.add(761.,z-3.8,-1.25,-.9);
        p.add(764.,mix(z,h,.45),-1.6,-.55);
        p.add(766.,h-1.,-1.6,-.2);
    }
    return p.close();
}
// Two separately formed interior covers over each belt post. The lower
// flares into the scuffs, with space behind the wall for the retractor.
// The offset step in the upper trim is visible on the 2024 donor.
BodyPanel beltPost(bool high){
    struct Row{double z,x0,x1,y,returning;};
    std::vector<Row> low{{336,2083,2637,616,26},{345,2083,2637,616,31},
        {369,2083,2637,618,34},{393,2083,2637,618,34},{409,2083,2637,617,34},
        {411,2106,2630,616,32},{414,2212,2570,617,31},{431,2265,2533,620,27},
        {464,2290,2516,624,22},{520,2314,2511,625,21},{606,2329,2516,626,20},
        {664,2339,2523,625,19},{691,2343,2528,624,20}};
    std::vector<Row> top{{694,2343,2528,624,20},{721,2346,2531,623,20},
        {768,2355,2537,620,21},{846,2367,2544,616,25},{925,2383,2549,611,24},
        {978,2399,2552,604,21},{1036,2414,2560,593,18},{1094,2425,2569,577,15},
        {1160,2440,2582,558,15},{1232,2452,2595,537,15},
        {1281,2459,2612,522,19},{1301,2450,2629,516,20},
        {1315,2432,2657,510,21},{1323,2424,2669,508,21}};
    Patch face{high?"Upper B post trim R":"Lower B post trim R",{},false};
    Patch reverse{face.name+" inside",{},true};
    for(auto s:high?top:low){
        auto& out=face.poles.emplace_back();
        auto& in=reverse.poles.emplace_back();
        for(P p:Poly{{0.,1.},{.01,.50},{.032,.15},{.065,.065},{.159,.024},{.32,0.},
                 {.50,0.},{.565,0.},{.611,0.},{.762,.012},{.88,.052},{.945,.088},
                 {.975,.21},{.99,.58},{1.,1.}}){
            double x=mix(s.x0,s.x1,p.x);
            double thumb=ease((s.z-721.)/49.)*ease((990.-s.z)/65.)*ease((p.x-.5)/.135)*ease((1.-p.x)/.103);
            double reveal=25.*ease((s.z-445.)/230.)*ease((1060.-s.z)/245.);
            double y=s.y+s.returning*p.y+9.6*thumb+reveal;
            double z=s.z;
            if(!high){
                double down=ease((x-2289.)/160.);
                z+=mix(4.,-41.,down)*ease((405.-s.z)/69.);
                y+=6.*ease((2422.-x)/91.)*ease((z-407.)/60.)*ease((675.-z)/88.);
            }
            out.emplace_back(x,y,z);
            double dir=p.x<.5?1.:-1.;
            in.emplace_back(x+dir*2.3*ease(p.y/.6),y+2.8-2.55*ease(p.y/.75),z);
        }
    }
    return {face.name,closeSheet(face,reverse)};
}
} // namespace
std::vector<Moulding> pressings(){
    std::vector<Moulding> result;
    auto duplicate=[&](BodyPanel p,Mat finish){
        result.push_back({p,finish});
        p.name.back()='L';
        for(auto& f:p.faces){
            f.flip=!f.flip;
            for(auto& row:f.poles)for(auto& point:row)point.y*=-1.;
        }
        result.push_back({std::move(p),finish});
    };
    for(bool rear:{false,true}){
        duplicate(scuff(rear),Sill);
        duplicate(ledge(rear),Paint);
    }
    duplicate(beltPost(true),Fabric);
    duplicate(beltPost(false),Sill);
    for(auto p:rearPosts())duplicate(p,p.name.starts_with("Upper")?Fabric:Sill);
    return result;
}
void add(Model& model){
    quarterDetails(model);
    constexpr auto note="Step and mouldings estimated from detached trim and earlier entry measurements. No locating datums";
    for(auto& p:pressings())model.add("Jambs",p.sheet.name,p.mat,openings::pierce(adaptiveBand(p.sheet.faces,.062),p.sheet.name),Print::Skip,note);
    // Earlier door-open views show an inlaid stripe outboard of
    // the bulb. Keep the strip and its dark backing independently.
    auto both=[&](std::string name,Mat mat,Solid shape){model.both("Jambs",name,mat,shape,Print::Skip,note);};
    both("Front sill backing",Seal,roundedPlate(rect(1578.,712.,2110.,750.,7.),346.6,350.2,1.5));
    both("Front sill insert",Alloy,roundedPlate(rect(1582.,716.,2106.,746.,4.),350.6,351.8,.45));
    for(int i:{-1,1}){
        double x=1844.+125.*i;
        both(i<0?"Entry stripe forward":"Entry stripe rear",Chrome,
             roundedPlate(rect(x-113.,730.6,x+113.,731.4,.35),352.,352.3,.095));
        Poly half{{-9.,0.},{-1.65,1.65},{0.,9.},{-.22,.22}};
        for(auto& p:half)p=P{1844.,731.}+p*double(i);
        both(i<0?"Entry mark aft":"Entry mark fore",Chrome,prism(half,352.,.35));
    }
}
} // namespace p2::entry
