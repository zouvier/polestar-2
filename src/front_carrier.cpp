#include "p2/carrier.hpp"
#include "p2/wheelhouses.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>

namespace p2::carrier {
namespace {
using openings::Plane;
double rise(double x,double lo,double hi){return ease((x-lo)/(hi-lo));}
double land(double x,double a,double b,double c,double d){return rise(x,a,b)*rise(x,d,c);}
double bead(double x,double w){return ease(1.-std::abs(x)/w);}
double nose(double y){return 226.+83.*sqr(y/644.);}
double level(double y){return 737.-43.*sqr(y/644.);}
// The 31688080 donor has a shaped, open underside. One side widens
// for the secondary release. Cheeks at the ends step in front of the
// individual lamp supports.
BodyPanel upper(){
    Patch p{"Front upper tie bar",{},false},q{p.name+" return",{},false};
    std::vector<double> stations;
    for(double s:{-1.,1.})for(double y:{0.,19.,23.,27.,31.,41.,63.,81.,97.,
        110.,116.,121.,130.,148.,154.,160.,188.,205.,216.,224.,232.,
        244.,258.,273.,280.,292.,308.,318.,329.,344.,363.,376.,392.,
        405.,414.,421.,429.,442.,458.,464.,471.,478.,493.,513.,538.,
        571.,578.,586.,593.,606.,619.,624.,632.,641.,646.}){
        if(s>0.||y!=0.)stations.push_back(s*y);
    }
    std::sort(stations.begin(),stations.end());
    for(double y:stations){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        double k=std::abs(y),edge=rise(k,591.,646.);
        double release=land(-y,307.,328.,397.,421.);
        double ul=land(k,421.,457.,574.,593.);
        double lo=nose(y)-30.8-17.*release+9.*edge;
        double hi=nose(y)+31.8+18.*release-19.*edge;
        double z=level(y)-.8*release-1.8*ul;
        for(double r:{27.,116.,155.,224.,281.,471.,586.})z+=3.5*bead(k-r,8.5);
        auto add=[&](double x,double h,double dx,double dh){
            a.emplace_back(x,y,z+h);b.emplace_back(x+dx,y,z+h+dh);
        };
        double apron=16.+4.*ul+4.*release-6.*edge;
        add(lo,-apron,2.1,0.);
        add(lo,-.69*apron,2.1,0.);
        add(lo+.3,-4.5,2.08,-.38);
        add(lo+2.,-1.35,1.37,-1.61);
        add(lo+4.7,-.25,.45,-2.04);
        add(lo+7.,0.,0.,-2.1);
        for(double t:{.26,.39,.53,.67,.736})
            add(mix(lo,hi,t),.8*bead(t-.44,.3),0.,-2.1);
        add(hi-7.,0.,0.,-2.1);
        add(hi-4.,-.31,-.71,-2.);
        add(hi-1.4,-2.,-1.62,-1.37);
        add(hi-.25,-4.,-2.06,-.32);
        add(hi,-.7*apron,-2.1,0.);
        add(hi,-apron,-2.1,0.);
    }
    return {p.name,closeSheet(p,q)};
}
struct Station{double y,x,z,width,drop;};
BodyPanel lampStrip(std::string name,std::vector<Station> section){
    Patch p{name+" R",{},false},q{p.name+" return",{},false};
    for(auto c:section){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        auto add=[&](double x,double z,double dx,double dz){
            a.emplace_back(c.x+x,c.y,c.z+z);
            b.emplace_back(c.x+x+dx,c.y,c.z+z+dz);
        };
        double w=c.width*.5;
        add(-w,-c.drop,2.31,0.);
        add(-w,-.67*c.drop,2.31,0.);
        add(-w+.2,-4.5,2.28,-.46);
        add(-w+1.8,-1.7,1.56,-1.71);
        add(-w+4.5,-.27,.42,-2.24);
        add(-w+6.,0.,0.,-2.3);
        add(-.39*w,.4,0.,-2.3);
        add(.24*w,.4,0.,-2.3);
        add(w-6.,0.,0.,-2.3);
        add(w-4.5,-.25,-.44,-2.28);
        add(w-1.7,-1.7,-1.62,-1.63);
        add(w-.25,-4.5,-2.28,-.43);
        add(w,-.68*c.drop,-2.31,0.);
        add(w,-c.drop,-2.31,0.);
    }
    return {p.name,closeSheet(p,q)};
}
BodyPanel brow(){
    return lampStrip("Front headlamp bridge",{
        {373.,335.,732.,54.,16.},{397.,335.,732.,54.,17.},{425.,335.,735.,53.,21.},
        {441.,335.,736.,53.,23.},{466.,336.,736.,52.,26.},{489.,338.,734.,54.,27.},
        {505.,342.,732.,55.,25.},{524.,346.,731.,56.,24.},{549.,351.,733.,54.,23.},
        {568.,356.,734.,52.,21.},{594.,363.,737.,51.,19.},{610.,371.,737.,52.,18.},
        {627.,378.,739.,50.,18.},{646.,384.,741.,47.,18.},{668.,392.,744.,46.,18.},
        {707.,405.,745.,43.,18.},{724.,414.,744.,42.,17.},{750.,419.,744.,43.,16.},
        {767.,422.,743.,43.,16.},{780.,427.,742.,43.,16.},{793.,439.,741.,49.,16.},
        {806.,456.,740.,57.,16.},{819.,475.,737.,67.,16.},
        {834.,487.,735.,74.,16.},{856.,495.,732.,75.,16.}});
}
BodyPanel shoulder(){
    return lampStrip("Front lamp lower rail",{
        {493.,295.,570.,51.,11.},{518.,292.,570.,53.,11.},
        {539.,292.,570.,53.,10.},{566.,295.,571.,45.,11.},{586.,301.,571.,45.,12.},
        {605.,308.,569.,48.,13.},{624.,311.,568.,41.,11.},{638.,317.,563.,39.,10.},
        {650.,325.,551.,39.,12.},{669.,337.,539.,37.,10.},{718.,371.,523.,35.,11.},
        {739.,388.,518.,35.,12.},{763.,406.,513.,36.,11.},{784.,426.,512.,39.,11.},
        {797.,437.,511.,45.,12.},{818.,447.,511.,49.,10.},{843.,456.,511.,56.,10.}});
}
struct Pier{double z,x,y,w,reach;};
BodyPanel prop(std::string name,const std::vector<Pier>& path){
    Patch p{name+" R",{},false},q{p.name+" backing",{},false};
    for(auto s:path){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        auto add=[&](double x,double y,double dx,double dy){
            a.emplace_back(s.x+x,s.y+y,s.z);
            b.emplace_back(s.x+x+dx,s.y+y+dy,s.z);
        };
        double w=s.w*.5;
        add(s.reach,-w,0.,2.5);
        add(.76*s.reach,-w,0.,2.5);
        add(6.,-w+.21,.48,2.46);
        add(2.,-w+2.,1.77,1.77);
        add(.25,-w+6.,2.46,.48);
        add(0.,-w+9.,2.48,0.);
        add(0.,-.41*w,2.48,0.);
        add(2.48,-.3*w,2.48,0.);
        add(2.48,.21*w,2.48,0.);
        add(0.,.37*w,2.48,0.);
        add(0.,w-9.,2.48,0.);
        add(.25,w-6.,2.46,-.48);
        add(2.,w-2.,1.77,-1.77);
        add(6.,w-.21,.48,-2.46);
        add(.76*s.reach,w,0.,-2.5);
        add(s.reach,w,0.,-2.5);
    }
    return {p.name,closeSheet(p,q)};
}
BodyPanel ear(){
    return prop("Front lamp outboard stanchion",{
        {514.,443.,817.,45.,27.},{528.,446.,821.,38.,27.},{548.,449.,829.,37.,27.},
        {586.,458.,834.,36.,26.},{611.,475.,836.,40.,26.},{636.,484.,836.,43.,26.},
        {650.,486.,835.,46.,26.},{660.,486.,834.,46.,26.},{672.,486.,830.,43.,26.},
        {701.,484.,824.,36.,24.},{718.,480.,830.,35.,19.}});
}
BodyPanel rib(){
    return prop("Front lamp inboard stanchion",{
        {555.,319.,497.,59.,44.},{571.,321.,498.,57.,44.},
        {581.,323.,498.,52.,44.},{594.,325.,499.,48.,41.},{608.,327.,501.,44.,38.},
        {623.,328.,501.,40.,37.},{644.,329.,502.,38.,37.},{655.,330.,504.,37.,36.},
        {678.,331.,508.,39.,28.},{698.,329.,507.,45.,24.},{708.,326.,505.,54.,23.}});
}
struct Corner {
    const char* name;
    double x,y,r,head,free,spread;
    Poly outline;
};
const std::vector<Corner> anchors{
    {"upper inner",340.,508.,4.5,733.54,712.5,16.,
       {{325.,709.3},{329.,709.3},{331.,724.6},{355.,724.6},
        {355.,728.3},{327.5,728.3}}},
    {"upper outer",481.,830.,5.6,737.78,718.9,12.4,
       {{465.,731.1},{498.,731.1},{498.,719.2},{494.,719.2},
        {494.,727.5},{465.,727.5}}},
    {"lower inner",291.,522.,5.4,576.25,555.,15.,
       {{277.,572.},{318.,572.},{320.,599.},{316.,599.},
        {314.,575.8},{277.,575.8}}},
    {"lower outer",433.,820.,4.3,517.2,497.,12.5,
       {{424.,512.6},{441.2,512.6},{446.,541.},{443.5,541.},
        {438.9,516.},{424.,516.}}}
};
} // namespace

std::vector<BodyPanel> pressings(){
    std::vector<BodyPanel> out{upper()};
    for(auto& p:{brow(),shoulder(),ear(),rib()}){
        out.push_back(p);out.push_back(housing::opposite(p));
    }
    return out;
}
void slots(const std::string& name,std::vector<openings::Slot>& cuts){
    double s=name.ends_with(" L")?-1.:1.;
    auto bore=[&](double x,double y,double r){
        cuts.push_back({Plane{{x,s*y,642.},{0.,0.,1.}},ellipse({},{r,r},36),-167.,134.});
    };
    auto eye=[&](double y,double z,double r){
        cuts.push_back({Plane{{440.,s*y,z},{1.,0.,0.}},ellipse({},{r,r},36),-144.,85.});
    };
    if(name.starts_with("Lamp corner ")&&name.find("bracket")!=std::string::npos){
        for(auto& k:anchors)if(name.find(k.name)!=std::string::npos)bore(k.x,k.y,k.r);
    }
    if(name.starts_with("Headlamp cross saddle ")){
        bore(nose(447.)-1.3,447.,4.35);
        bore(337.,455.,4.45);
    }
    if(name.starts_with("Front headlamp bridge ")){
        for(P a:Poly{{330.,399.},{340.,508.},{361.,594.},{401.,704.},{481.,830.}})
            bore(a.x,a.y,a.y==830.?7.2:5.2);
        cuts.push_back({Plane{{337.,s*455.,734.},{0.,0.,1.}},rect(-8.,-11.,8.,11.,3.),-39.,23.});
        cuts.push_back({Plane{{382.,s*643.,742.},{0.,0.,1.}},rect(-6.,-9.,6.,9.,3.),-36.,21.});
    }
    if(name.starts_with("Front lamp lower rail ")){
        for(P a:Poly{{291.,522.},{299.,581.},{340.,673.},{408.,763.},{433.,820.}})
            bore(a.x,a.y,a.y==522.?6.6:4.9);
    }
    if(name.starts_with("Front lamp outboard stanchion ")){
        eye(833.,585.,5.8);eye(835.,647.,5.2);eye(829.,689.,4.1);
    }
    if(name.starts_with("Front lamp inboard stanchion ")){
        eye(499.,587.,6.1);eye(501.,633.,4.7);eye(507.,686.,5.8);
    }
    if(name=="Front upper tie bar"){
        auto cut=[&](double x,double y,Poly p){
            cuts.push_back({Plane{{x,y,717.},{0.,0.,1.}},std::move(p),-79.,74.});
        };
        cut(nose(-363.),-363.,rect(-28.,-33.,28.,33.,6.,6));
        cut(nose(0.),0.,rect(-10.1,-8.,10.1,8.,2.2));
        cut(nose(0.)+17.,0.,rect(-4.,-6.,4.,6.,1.9));
        for(double s:{1.,-1.}){
            for(double q:{47.,133.,255.,296.,447.,501.,539.,613.}){
                double r=q==501.||q==296.?7.4:q==613.?6.7:4.6;
                cut(nose(q)+(q==133.?7.:q==613.?-6.:-1.3),s*q,ellipse({},P{r,r},32));
            }
            cut(nose(520.)-12.,520.*s,rect(-4.,-5.,4.,5.,1.));
            cut(nose(569.)+6.,569.*s,rect(-8.,-5.,8.,5.,1.7,3));
        }
    }
}
// The offset yellow paddle, the lever passing through the cover, two
// cheeks and a turned pivot can be removed individually. The pin and
// seats are inferred. No lock internals or cable actuation are assumed.
std::vector<Detail> fittings(){
    std::vector<Detail> out;
    auto part=[&](std::string name,Mat mat)->profile::Recipe&{
        return out.emplace_back(Detail{std::move(name),mat,{}}).shape;
    };
    P axis{258.,684.};
    auto& blade=part("Hood safety lever",Black);
    blade.extrude(roundCorners({
        {257.,795.5},{256.,724.},{251.,696.},{240.,693.},{229.,686.},
        {229.,679.},{254.,672.},{265.,675.},{269.,684.},{266.,700.},
        {266.,796.9}},3.2,5),-365.,-359.);
    blade.bore(profile::axis(4.47,-367.,-357.),axis);
    blade.bore(profile::axis(2.91,-367.,-357.),{237.,684.});
    for(int i=0;i<2;++i){
        auto& cheek=part(i?"Hood safety clevis inner":"Hood safety clevis outer",Brake);
        double a=i?-357.8:-370.6;
        cheek.extrude(roundCorners({{217.,716.},{219.,708.},{246.,677.},{253.,671.},
               {264.,671.},{275.,688.},{291.,698.},{292.,717.},{277.,717.},
               {265.,697.},{250.,697.},{236.,716.}},3.5,5),a,a+3.4);
        cheek.bore(profile::axis(4.5,a-2.,a+5.),axis);
    }
    auto& pin=part("Hood safety pivot",Alloy);
    pin.pin(3.87,-374.7,-351.3,axis,48);
    pin.pin(6.42,-374.7,-371.6,axis,48);
    pin.pin(5.38,-353.7,-351.3,axis,48);
    // A dropped saddle lets the flanges on each rail continue past one
    // another. Bores in the lower seats register with the two top rails.
    for(double s:{-1.,1.}){
        auto hand=s<0.?std::string(" L"):std::string(" R");
        // Stamped transition feet turn the four vertical ribs into
        // horizontal seats. One screw per saddle, free on the far side.
        for(const auto& corner:anchors){
            std::string label="Lamp corner "+std::string(corner.name);
            auto& lug=part(label+" bracket"+hand,Graphite);
            auto y=s*corner.y;
            lug.extrude(roundCorners(corner.outline,1.6,5),y-corner.spread,y+corner.spread);
            auto& bolt=part(label+" adjuster"+hand,Brake);
            out.back().upright=true;
            double z=corner.head;
            P c{corner.x,-y};
            bolt.pin(corner.r-.84,corner.free,z+1.,c,48);
            double cap=corner.r<4.4?5.65:corner.r+3.5;
            bolt.pin(cap,z,z+2.2,c,48);
            bolt.pin(cap-.7,z+1.75,z+5.9,c,48);
            Poly driver;
            for(int i=0;i<6;++i)driver.push_back(c+polar(3.8,.18+i*pi/3.));
            bolt.cut.push_back({profile::Feature::Extrusion,std::move(driver),{},z+3.,z+7.});
        }
        auto& saddle=part("Headlamp cross saddle"+hand,Graphite);
        double a=s*451.;
        saddle.extrude(roundCorners({{251.,710.5},{277.,710.5},{288.,687.},
            {312.,687.},{324.,731.},{350.,731.},{350.,727.5},{326.6,727.5},
            {314.6,683.5},{285.7,683.5},{274.7,707.},{251.,707.}},1.7,5),a-18.,a+18.);
        for(double edge:{-17.,14.}){
            saddle.extrude(roundCorners({{252.,707.8},{276.,707.8},{287.,684.7},
                {313.,684.7},{325.5,728.6},{349.,728.6},{349.,724.},{343.,719.},
                {319.,677.},{282.,677.},{253.,698.}},2.,4),a+edge,a+edge+3.);
            saddle.bore(profile::axis(4.7,a+edge-1.,a+edge+4.),{276.,693.});
            saddle.bore(profile::axis(3.9,a+edge-1.,a+edge+4.),{329.5,706.});
        }
        for(int side=0;side<2;++side){
            P c=side?P{337.,-455.*s}:P{nose(447.)-1.3,-447.*s};
            double z=side?736.77:717.33;
            auto label=side?"Headlamp saddle rear":"Headlamp saddle front";
            auto& stud=part(std::string(label)+" pin"+hand,Alloy);
            out.back().upright=true;
            stud.pin(3.65,z-18.3,z+1.,c,44);
            stud.pin(side?11.4:8.9,z,z+1.8,c,52);
            Poly top;
            for(int k=0;k<6;++k)top.push_back(c+polar(6.91,k*pi/3.+.32));
            stud.extrude(top,z+1.45,z+6.82);
            stud.bore(profile::axis(2.8,z+4.21,z+8.),c,28);
            auto& lower=part(std::string(label)+" socket"+hand,Brake);
            out.back().upright=true;
            double h=side?726.7:706.1;
            lower.pin(7.64,h-5.4,h,c);
            lower.pin(9.,h-1.54,h,c);
            lower.bore(profile::axis(4.1,h-8.,h+2.),c);
        }
    }
    return out;
}
void add(Model& m){
    for(auto& detail:fittings()){
        auto solid=profile::mesh(detail.shape);
        if(detail.upright)solid=solid.Rotate(90.,0.,0.);
        m.add("End supports",detail.name,detail.finish,openings::pierce(solid,detail.name),Print::Skip,
              "Reconstructed support and release geometry. Unverified seats and dimensions");
    }
}
} // namespace p2::carrier
