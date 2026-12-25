#include "p2/wheelhouses.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2::housing {
namespace {
using openings::Plane;
double ramp(double x,double a,double b){return ease((x-a)/(b-a));}
double bump(double x,double a,double b,double c,double d){return ramp(x,a,b)*ramp(x,d,c);}
// Looking inward toward the right pressure vent. The paired left frame
// is reflected in the centre plane. 31369380 is the photographic guide.
Plane station(){
    return {{4152.,721.,471.},{.203,1.,0.}};
}
Plane flip(Plane p){
    p.origin=mirrorY(p.origin);p.u=mirrorY(p.u);p.v=mirrorY(p.v);p.normal=mirrorY(p.normal);
    return p;
}
Poly perimeter(double d){
    // Deeper radius at the bottom than at the top. V increases upwards.
    return roundCorners({{-107.+d,78.-d},{107.-d,78.-d},{92.-d,-50.+.29*d},
              {86.-d,-65.+.65*d},{69.-.62*d,-78.+d},{-69.+.62*d,-78.+d},
              {-86.+d,-65.+.65*d},{-92.+d,-50.+.29*d}},16.-.50*d,6);
}
BodyPanel seat(){
    const Plane f=station();
    Patch p{"Rear quarter vent panel R",{},false};
    for(double u:{-139.,-136.,-129.,-126.,-123.,-118.,-114.,-109.,-104.,-92.,-75.,-54.,
            -39.,-14.,18.,43.,59.,86.,100.,110.,114.,118.,124.,129.,134.,140.,145.,150.}){
        auto& row=p.poles.emplace_back();
        for(double k:{-146.,-141.,-137.,-129.,-121.,-110.,-98.,-92.,-87.,-81.,-75.,-65.,-33.,15.,
                 58.,71.,80.,86.,91.,97.,112.,144.,201.,252.,290.,302.,310.,317.,322.}){
            double a=ramp(k,-100.,272.);
            double lead=ramp(u,100.,154.);
            double v=k+lead*14.*ramp(k,-76.,-146.);
            double x=u+48.*lead*ramp(k,91.,269.);
            double ridge=ramp(std::abs(u),110.,122.)+ramp(std::abs(k),82.,94.);
            double z=4.1*(1.-sqr(1.-clamp(ridge)))+13.*a*ramp(k,131.,259.);
            z-=3.5*bump(k,106.,127.,232.,257.)*bump(u,-91.,-66.,61.,90.);
            z+=4.*bump(u,-138.,-125.,-119.,-112.)*bump(k,-130.,-115.,236.,271.);
            z-=4.6*bump(k,-142.,-136.,-129.,-121.);
            z+=9.*ramp(k,296.,322.)+26.*ramp(k,104.,177.)*ramp(u,-46.,-115.);
            row.push_back(f.at({x,v},z));
        }
    }
    return {p.name,closeSheet(p,f.normal*(-1.75))};
}
// Wheelhouse-to-hatch web. The long diagonal return passes under the
// loading aperture. The cavity behind the inner wall is left accessible
// around the lamp, the retractor and the left charge inlet.
BodyPanel web(){
    struct S{double x,y,z,top,lift;};
    static const S rows[]{
        {3391.,634.,698.,1063.,-24.},{3396.,632.,700.,1077.,-26.},
        {3409.,628.,709.,1084.,-27.},{3420.,621.,713.,1107.,-19.},
        {3441.,610.,723.,1146.,-16.},{3460.,603.,728.,1180.,-11.},
        {3473.,597.,735.,1199.,-10.},{3481.,597.,738.,1206.,-7.},
        {3499.,601.,741.,1214.,-14.},{3511.,608.,744.,1224.,-16.},
        {3538.,612.,750.,1244.,-8.},{3551.,612.,751.,1264.,2.},
        {3568.,606.,753.,1262.,12.},{3612.,591.,755.,1248.,27.},
        {3646.,582.,756.,1232.,35.},{3678.,574.,778.,1221.,48.},
        {3710.,572.,793.,1210.,51.},{3741.,576.,778.,1198.,49.},
        {3772.,582.,727.,1188.,45.},{3806.,591.,694.,1172.,37.},
        {3843.,603.,674.,1159.,24.},{3888.,608.,637.,1146.,15.},
        {3913.,618.,608.,1136.,8.},{3930.,640.,601.,1132.,12.},
        {3947.,662.,578.,1127.,13.},{3962.,679.,578.,1120.,6.},
        {3977.,694.,580.,1113.,0.},{3990.,708.,583.,1109.,-7.},
        {4004.,716.,587.,1106.,-16.},{4019.,717.,590.,1090.,-21.},
        {4026.,717.,592.,1084.,-23.},{4031.,718.,593.,1082.,-23.}
    };
    Patch p{"Rear quarter web R",{},false};
    for(auto row:rows){
        auto [x,y,z,top,lift]=row;
        auto& out=p.poles.emplace_back();
        for(double t:{0.,.014,.026,.047,.068,.096,.141,.176,.208,.257,.304,.337,
               .373,.416,.455,.493,.54,.575,.591,.608,.626,.648,.685,.743,.812,
               .831,.864,.893,.907,.925,.937,.947,.967,.985,1.}){
            double w=y+lift*ramp(t,.28,1.);
            double h=mix(z,top,t);
            double sweep=x-.38*(h-810.);
            w+=7.2*bump(t,.06,.127,.847,.925)*ramp(x,3940.,3827.);
            w-=4.6*bump(t,.848,.888,.911,.952);
            w+=3.8*bump(t,.018,.051,.117,.192);
            w-=8.2*bump(sweep,3718.,3744.,3763.,3791.)*bump(t,.15,.247,.74,.89);
            w+=9.8*bump(sweep,3446.,3478.,3504.,3531.)*bump(t,.14,.21,.53,.635);
            w+=10.*bump(t,.52,.625,.687,.76)*bump(x,3468.,3517.,3659.,3701.);
            w-=6.*bump(t,.335,.406,.514,.58)*bump(x,3801.,3839.,3887.,3917.);
            out.emplace_back(x,w,h);
        }
    }
    return {p.name,closeSheet(p,V{0.,-1.8,0.})};
}
// Inner lamp carrier with a formed foot, separate from the web, tail
// channel, vent mounting panel and the detachable optical assembly.
BodyPanel lampPan(){
    Patch p{"Rear quarter lamp support R",{},false};
    struct S{double x,y,z,h,d;};
    for(auto r:std::vector<S>{{4033.,720.,607.,1078.,-19.},{4038.,720.,621.,1077.,-19.},
         {4052.,721.,675.,1071.,-18.},{4074.,724.,721.,1063.,-15.},
         {4120.,721.,768.,1053.,-2.},{4179.,718.,778.,1044.,1.},
         {4202.,717.,782.,1039.,2.},{4235.,712.,796.,1033.,4.},
         {4268.,702.,793.,1028.,5.},{4287.,694.,779.,1020.,4.},
         {4311.,679.,764.,1016.,6.},{4344.,657.,754.,1009.,4.},
         {4366.,641.,750.,990.,-1.},{4376.,631.,746.,965.,-1.},
         {4380.,628.,745.,950.,-1.}}){
        auto& row=p.poles.emplace_back();
        double heel=bump(r.x,4055.,4140.,4308.,4380.);
        for(auto a:Poly{{0.,0.},{.018,6.},{.042,13.},{.076,15.},{.101,15.},
                {.124,13.},{.166,1.3},{.213,0.},{.31,0.},{.348,-4.},{.374,-6.},
                {.53,-6.},{.662,-5.},{.71,0.},{.778,2.},{.816,3.},{.957,0.},{1.,0.}}){
            double z=mix(r.z,r.h,a.x);
            double y=r.y+r.d*a.x+a.y*heel;
            row.emplace_back(r.x,y,z);
        }
    }
    return {p.name,closeSheet(p,V{0.,-1.85,0.})};
}
std::vector<Poly> cage(){
    std::vector<Poly> ports;
    for(int j=0;j<3;++j){
        double z=24.5-42.*j;
        for(int i=-4;i<=4;++i){
            double x=i*17.2;
            double a=x-7.48,b=x+7.48,flare=j==0?8.:j==1?3.:-2.2;
            if(i==-4)a-=flare;
            if(i==4)b+=flare;
            if(std::abs(i)==4&&j==2){
                double s=i>0?1.:-1.;
                ports.push_back(roundCorners({{s*61.6,z},{s*62.4,z},{s*72.4,z+9.2},
                      {s*73.2,z+38.},{s*61.6,z+38.}},1.1,3));
            }else ports.push_back(rect(a,z,b,z+38.,1.08,3));
        }
    }
    return ports;
}
} // namespace
std::vector<BodyPanel> quarterSteel(){
    return {seat(),web(),lampPan()};
}
void ports(const std::string& name,std::vector<openings::Slot>& out){
    bool left=name.ends_with(" L");
    auto stamp=[&](double x,double z,Poly outline){
        Plane f{{x,670.,z},{0.,1.,0.}};
        if(left)f=flip(f);
        out.push_back({f,std::move(outline),-148.,131.});
    };
    if(name.starts_with("Rear quarter web ")){
        stamp(3918.,942.,roundCorners({{-88.,-55.},{-71.,-78.},{40.,-85.},{89.,-60.},
              {85.,-15.},{45.,51.},{-39.,83.},{-80.,67.}},18.,7));
        stamp(3510.,902.,roundCorners({{-21.,-36.},{15.,-41.},{21.,35.},{-17.,38.}},7.,4));
        stamp(3577.,1094.,rect(-37.,-29.,37.,29.,7.));
        for(auto p:Poly{{3456.,933.},{3517.,982.},{3543.,848.},{3592.,932.},
                         {3645.,1051.},{3603.,1172.},{3728.,862.},{3772.,1077.},
                         {3807.,770.},{3918.,788.},{3996.,847.},{3890.,1078.}})
            stamp(p.x,p.y,ellipse({0.,0.},{6.1,6.1},32));
        stamp(3669.,953.,ellipse({0.,0.},{22.,22.},56));
    }else if(name.starts_with("Rear quarter lamp support ")){
        stamp(4123.,926.,roundCorners({{-52.,-35.},{40.,-64.},{54.,30.},
              {27.,56.},{-51.,64.}},10.,6));
        stamp(4294.,909.,rect(-25.,-36.,25.,36.,11.,5));
        for(auto p:Poly{{4066.,860.},{4198.,873.},{4231.,966.},{4341.,835.},
                         {4342.,962.},{4261.,838.}})
            stamp(p.x,p.y,ellipse({0.,0.},{7.4,7.4},32));
    }else if(name.starts_with("Rear quarter vent panel ")){
        auto f=station();
        if(left)f=flip(f);
        out.push_back({f,perimeter(5.9),-17.,17.});
        for(auto x:{-106.,102.})for(double z:{-112.,115.,266.}){
            out.push_back({f,ellipse({x,z},{4.7,4.7},28),-30.,48.});
        }
    }
}
std::vector<Grille> vents(){
    std::vector<Grille> result;
    auto add=[&](std::string label,Mat mat,Plane f,Poly outline,double a,double b,std::vector<Poly> slots={}){
        for(bool left:{false,true})result.push_back({"Rear pressure "+label+(left?" L":" R"),mat,
                 left?flip(f):f,outline,a,b,slots});
    };
    const auto f=station();
    add("vent seal",Seal,f,perimeter(.4),.75,3.55,{perimeter(5.)});
    add("vent bezel",WheelWell,f,perimeter(0.),4.13,7.31,{perimeter(12.3)});
    add("vent cage",Graphite,f,perimeter(7.3),-17.8,3.41,cage());
    for(int i=0;i<3;++i){
        double w=86.-5.55*i,z=65.2-42.*i;
        auto h=f;
        double r=-9.9*deg;
        h.origin=f.at({0.,z},7.97);
        h.v=std::cos(r)*f.v+std::sin(r)*f.normal;
        h.normal=std::cos(r)*f.normal-std::sin(r)*f.v;
        Poly b={{-w,0.},{w,0.},{w-2.9,-37.1},{w-3.5,-40.8},{-w+3.5,-40.8},{-w+2.9,-37.1}};
        if(i==2)b={{-w,0.},{w,0.},{w-1.7,-23.},{w-7.1,-33.},{w-18.,-40.7},
             {-w+18.,-40.7},{-w+7.1,-33.},{-w+1.7,-23.}};
        add("relief flap "+std::to_string(i+1),Sill,h,roundCorners(b,1.7,4),0.,1.47);
    }
    return result;
}
} // namespace p2::housing
