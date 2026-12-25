#include "p2/wheelhouses.hpp"
#include "p2/surface.hpp"
#include <cmath>

namespace p2::housing {
namespace {
using openings::Plane;
double ramp(double x,double a,double b){return ease((x-a)/(b-a));}
double lobe(double x,double a,double b,double c,double d){return ramp(x,a,b)*ramp(x,d,c);}
double rise(double x,double w){return ease(1.-std::abs(x)/w);}
// Inner web near the longitudinal member. The nearly vertical land
// is deliberately distinct from the outboard lip on the wheel tub.
BodyPanel apron(){
    struct Station{double x,base,h,y;};
    Patch p{"Front apron web R",{},false},q{p.name+" backing",{},false};
    for(auto s:std::vector<Station>{{405.,538.,64.,458.},{414.,538.,114.,452.},
            {424.,538.,135.,442.},{444.,538.,147.,428.},{456.,538.,167.,423.},
            {475.,538.,179.,421.},{486.,538.,188.,421.},{508.,538.,196.,423.},
            {531.,538.,199.,423.},{554.,539.,203.,423.},{579.,540.,207.,423.},
            {590.,540.,211.,423.},{622.,541.,223.,423.},{655.,542.,234.,423.},
            {671.,542.,239.,423.},{688.,543.,242.,423.},{700.,543.,248.,423.},
            {716.,544.,256.,423.},{747.,545.,258.,423.},{767.,545.,262.,423.},
            {794.,547.,266.,423.},{815.,548.,273.,423.},{843.,549.,277.,423.},
            {871.,549.,281.,423.},{924.,549.,283.,423.},{977.,545.,293.,423.},
            {1020.,539.,304.,423.},{1040.,535.,307.,423.},{1066.,529.,319.,423.},
            {1090.,519.,334.,423.},{1105.,512.,342.,423.},{1119.,505.,357.,423.},
            {1137.,500.,367.,423.},{1144.,499.,367.,423.}}){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        for(double t:{0.,.016,.041,.063,.085,.117,.153,.214,.238,.264,.285,
                .305,.326,.356,.394,.457,.514,.57,.622,.691,.717,.768,.787,.821,
                .851,.887,.891,.912,.926,.943,.958,.979,.992,1.}){
            double x=s.x,z=s.base+t*s.h-1.8*(1.-t),w=ramp(x,490.,650.);
            double rib=lobe(t,.16,.224,.25,.32)*lobe(x,448.,498.,781.,833.);
            double edge=lobe(t,.847,.913,.946,.982);
            double y=s.y-3.6*rib-3.3*edge;
            y-=7.5*w*lobe(t,.43,.516,.623,.685)*lobe(x-.2*(z-673.),628.,702.,737.,772.);
            y-=4.4*rise(x+.35*(z-678.)-1036.,28.)*lobe(t,.39,.51,.779,.91);
            y-=3.1*lobe(x,793.,811.,969.,982.)*lobe(t,.224,.306,.81,.938);
            y+=2.3*lobe(t,.016,.041,.065,.112);
            y-=1.2*ramp(t,.939,1.)*w;
            a.emplace_back(x,y,z);b.emplace_back(x,y-1.91,z);
        }
    }
    return {p.name,closeSheet(p,q)};
}
// Shoulder stamping between the inner web and the longitudinal
// fender stay. Two downturned lips and pressed stiffening beads
// follow the changing height of the wheel opening.
BodyPanel shelf(){
    Patch p{"Front apron shelf R",{},false},q{p.name+" underside",{},false};
    struct Station{double x,in,h0,out,h1;};
    for(auto s:std::vector<Station>{
         {446.,436.,693.,699.,746.},{455.,431.,714.,705.,747.},
         {473.,429.,726.,710.,749.},{496.,429.,740.,714.,752.},
         {514.,429.,743.,717.,756.},{546.,429.,750.,722.,762.},
         {574.,429.,754.,725.,766.},{597.,429.,761.,727.,770.},
         {626.,429.,775.,730.,775.},{651.,429.,782.,732.,779.},
         {669.,429.,787.,733.,782.},{694.,429.,793.,735.,786.},
         {721.,429.,804.,736.,790.},{757.,429.,810.,738.,794.},
         {780.,429.,816.,739.,798.},{807.,429.,821.,740.,800.},
         {838.,429.,827.,741.,804.},{872.,429.,831.,741.,808.},
         {889.,429.,833.,741.,811.},{921.,429.,834.,740.,815.},
         {954.,429.,837.,739.,819.},{998.,429.,840.,737.,825.},
         {1030.,429.,844.,734.,828.},{1064.,429.,849.,731.,834.},
         {1097.,429.,854.,726.,837.},{1120.,429.,861.,723.,840.},
         {1143.,429.,866.,717.,842.}}){
        s.in-=4.2*ramp(s.x,463.,508.);
        s.out+=2.6*ramp(s.x,475.,527.);
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        auto add=[&](double y,double z,double dy,double dz){
            a.emplace_back(s.x,y,z);b.emplace_back(s.x,y+dy,z+dz);
        };
        double x=s.x;
        add(s.in,s.h0-18.,1.9,0.);
        add(s.in,s.h0-10.,1.9,0.);
        add(s.in+.2,s.h0-5.,1.84,-.2);
        add(s.in+2.,s.h0-2.,1.3,-1.3);
        add(s.in+5.,s.h0-.6,.58,-1.83);
        for(double u:{.035,.061,.085,.112,.168,.217,.237,.257,.279,.315,.353,.404,
                .429,.46,.51,.563,.605,.635,.68,.714,.772,.802,.821,.85,.876,.911,.939,.964}){
            double y=mix(s.in,s.out,u);
            double d=std::hypot((x-905.)*.985,y-532.);
            double z=mix(s.h0,s.h1,u);
            z+=4.*lobe(u,.028,.065,.12,.189)*lobe(x,465.,561.,729.,786.);
            z+=5.6*rise(d-120.,17.8);
            z-=4.3*lobe(x,476.,531.,726.,795.)*lobe(u,.21,.27,.438,.524);
            z+=6.4*lobe(x,490.,513.,1074.,1130.)*lobe(u,.799,.846,.873,.939);
            z-=3.*lobe(x,490.,536.,601.,637.)*lobe(u,.61,.69,.727,.764);
            z-=3.4*rise(y+.5*(x-1060.)-566.,19.)*lobe(x,1018.,1063.,1098.,1142.);
            add(y,z,0.,-1.95);
        }
        add(s.out-5.,s.h1-.6,-.55,-1.84);
        add(s.out-2.,s.h1-2.,-1.3,-1.3);
        add(s.out-.2,s.h1-5.,-1.84,-.2);
        add(s.out,s.h1-10.,-1.91,0.);
        add(s.out,s.h1-17.,-1.91,0.);
    }
    return {p.name,closeSheet(p,q)};
}
// Wrap the open end of the rail into the front face of the hinge post.
// The return has its own tooling holes and stops before the hinge leaf.
BodyPanel returnPlate(){
    Patch p{"Front apron rear return R",{},false},q{p.name+" back",{},false};
    for(double z:{492.,501.,520.,543.,562.,574.,584.,594.,612.,659.,668.,678.,709.,
                    727.,745.,758.,782.,819.,848.,857.,867.,880.,889.}){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        double x=1254.3+7.9*ramp(z,573.,491.);
        double ymin=714.-12.*ramp(z,648.,747.)+40.*ramp(z,802.,857.);
        double ymax=789.8-4.*ramp(z,731.,834.);
        double reach=1337.-20.*ramp(z,600.,511.)-46.*ramp(z,655.,740.);
        double k=lobe(z,566.,595.,832.,860.);
        auto add=[&](double X,double y,double dx,double dy){
            a.emplace_back(X,y,z);b.emplace_back(X+dx,y+dy,z);
        };
        for(double t:{0.,.12,.21,.29,.34,.49,.57,.62,.73,.794,.867}){
            double stamp=5.8*lobe(t,.2,.34,.56,.735)*k;
            double u=1.-ramp(z,689.,840.);
            add(x+u*stamp,mix(ymin,ymax,t),1.87,0.);
        }
        add(x+.33,ymax-6.,1.8,-.42);
        add(x+2.2,ymax-2.,1.34,-1.34);
        add(x+6.,ymax-.4,.39,-1.82);
        for(double t:{.13,.23,.34,.409,.54,.62,.732,.774,.821,.85,.888,.956,1.}){
            double bead=5.*lobe(t,.28,.37,.675,.743)*k;
            double pocket=4.4*rise(z-680.,17.)*lobe(t,.15,.23,.8,.94);
            // Below the upper hinge relief the narrow shelf still
            // needs a forward tangent after the 6 mm corner roll.
            double offset=std::max(0.,8.6-(reach-x)*.13)*(1.-ramp(t,.13,.54));
            add(mix(x,reach,t)+offset,ymax+bead+pocket,0.,-1.9);
        }
    }
    return {p.name,closeSheet(p,q)};
}
} // namespace
std::vector<BodyPanel> apronPressings(){
    return {apron(),shelf(),returnPlate()};
}
std::vector<BodyPanel> stays(){
    // Form the cap and hanging side piece separately. The pierced rear
    // triangle meets the lower hinge post near the back of the tyre.
    Patch cap{"Front fender stay R",{},false},capBack{cap.name+" return",{},false};
    Patch web{"Front upper rail web R",{},false},webBack{web.name+" return",{},false};
    struct Station{double x,in,w,top,bottom;};
    for(auto s:std::vector<Station>{
          {450.,707.,64.,761.,682.},{465.,713.,66.,767.,689.},
          {483.,717.,69.,773.,703.},{502.,720.,71.,778.,712.},
          {521.,724.,72.,780.,718.},{558.,728.,73.,788.,723.},
          {579.,730.,73.,792.,729.},{625.,734.,74.,801.,733.},
          {664.,737.,74.,808.,739.},{716.,740.,75.,816.,749.},
          {755.,742.,76.,821.,758.},{793.,744.,76.,827.,764.},
          {834.,745.,76.,834.,766.},{861.,745.,76.,838.,766.},
          {896.,745.,76.,842.,766.},{924.,744.,76.,845.,761.},
          {957.,743.,77.,849.,752.},{1004.,741.,78.,852.,736.},
          {1024.,739.,80.,855.,723.},{1049.,737.,82.,856.,712.},
          {1088.,733.,85.,859.,691.},{1112.,730.,87.,865.,667.},
          {1131.,727.,89.,871.,653.},{1157.,723.,92.,876.,628.},
          {1178.,718.,94.,882.,612.},{1200.,713.,97.,888.,596.},
          {1220.,707.,100.,891.,582.},{1234.,702.,102.,894.,575.},
          {1247.,697.,101.,894.,573.},{1252.,694.,99.,894.,573.}}){
        // Estimated relief for the rearward hinge pair. Keep the inner
        // wall and lower web datums while the outer cap rolls down.
        double seat=lobe(s.x,1088.,1131.,1157.,1200.);
        double relief=9.*lobe(s.x,1088.,1131.,1140.,1200.);
        auto& a=cap.poles.emplace_back();auto& b=capBack.poles.emplace_back();
        auto& c=web.poles.emplace_back();auto& d=webBack.poles.emplace_back();
        auto p=[&](double u,double z,double y2,double z2){
            z+=relief*ramp(u,.55*s.w,.76*s.w);
            a.emplace_back(s.x,s.in+u,s.top-z);
            b.emplace_back(s.x,s.in+u+y2,s.top-z+z2);
        };
        double x=s.x,k=ramp(x,1010.,1200.),w=s.w;
        double drop=48.+10.*ramp(x,894.,1085.)+96.*k;
        p(0.,drop,1.88,0.);
        p(0.,drop-5.,1.88,0.);
        p(1.8,drop-11.,1.88,0.);
        p(2.,drop*.48,1.88,0.);
        p(.6,16.,1.88,0.);
        p(0.,9.,1.88,0.);
        p(.5,5.,1.84,-.43);
        p(2.,2.,1.4,-1.35);
        p(5.,.43,.46,-1.83);
        p(11.,0.,0.,-1.9);
        p(17.,0.,0.,-1.9);
        p(23.,.15,0.,-1.9);
        double r=5.8*lobe(x,481.,569.,950.,1016.)+4.1*lobe(x,1062.,1113.,1171.,1215.);
        p(29.,r,0.,-1.9);
        p(.55*w,r,0.,-1.9);
        p(w-20.,.27,0.,-1.9);
        p(w-16.,0.,0.,-1.9);
        p(w-8.,0.,0.,-1.9);
        p(w-4.,.8,-.67,-1.83);
        p(w-1.4,2.9,-1.49,-1.07);
        p(w,7.,-1.92,0.);
        p(w,12.,-1.92,0.);
        // Carry the rear screw on the existing return. Its edge stays
        // above the nearby opening in the web at X 1130.
        p(w,20.+(s.top-relief-835.)*seat,-1.92,0.);
        double z0=s.bottom,h=s.top-z0;
        double lip=(s.in+w)-6.;
        auto q=[&](double y,double z,double y2,double z2){
            z-=relief*ramp(z,h-42.,h-7.);
            c.emplace_back(x,lip+y,z0+z);d.emplace_back(x,lip+y+y2,z0+z+z2);
        };
        q(-14.,0.,0.,1.86);
        q(-9.,0.,0.,1.86);
        q(-5.,.5,-.38,1.81);
        q(-2.,2.,-1.32,1.32);
        q(-.34,5.,-1.84,.43);
        q(0.,8.,-1.86,0.);
        for(double t:{.154,.192,.229,.251,.297,.344,.40,.48,.57,.605,
                       .629,.676,.705,.747,.78,.812,.847,.88,.917,.933}){
            double y=-3.7*lobe(t,.18,.221,.254,.307)-3.2*lobe(t,.829,.873,.89,.93);
            y-=7.6*k*lobe(x,1122.,1147.,1206.,1221.)*lobe(t,.27,.34,.772,.828);
            y-=5.8*rise((x-.43*(z0+t*h-742.))-1082.,22.)*lobe(t,.29,.365,.72,.811);
            q(y,t*(h-15.)+9.,-1.86,0.);
        }
        q(0.,h-7.,-1.86,0.);
        q(0.,h-4.7,-1.86,0.);
    }
    BodyPanel primary{cap.name,closeSheet(cap,capBack)},side{web.name,closeSheet(web,webBack)};
    return {primary,opposite(primary),side,opposite(side)};
}
void apronPorts(const std::string& name,std::vector<openings::Slot>& slots){
    bool left=name.ends_with(" L");
    auto window=[&](double x,double y,double z,Poly loop){
        Plane p{{x,left?-y:y,z},{0.,1.,0.}};
        slots.push_back({p,std::move(loop),-61.,61.});
    };
    if(name.starts_with("Front apron rear return ")){
        window(1309.,791.,584.,rect(-11.,-22.,11.,22.,9.,4));
        window(1275.,791.,728.,ellipse({0.,0.},{11.2,11.2},40));
        window(1276.,791.,807.,ellipse({0.,0.},{6.7,6.7},32));
        window(1310.,791.,644.,ellipse({0.,0.},{4.8,4.8},32));
        for(auto z:{616.,701.,822.}){
            Plane p{{1254.,left?-747.:747.,z},{1.,0.,0.}};
            slots.push_back({p,ellipse({0.,0.},{7.8,7.8},32),-20.,20.});
        }
    }
    if(name.starts_with("Front fender stay ")){
        for(auto c:Poly{{465.,734.},{503.,765.},{528.,769.},{582.,747.},{695.,755.},
                       {730.,789.},{854.,782.},{886.,770.},{997.,769.},{1051.,794.},
                       {1141.,749.},{1214.,754.}}){
            Plane p{{c.x,left?-c.y:c.y,810.},{0.,0.,1.}};
            slots.push_back({p,ellipse({0.,0.},{5.6,5.6},32),-125.,125.});
        }
    }
    if(name.starts_with("Front upper rail web ")){
        for(auto r:std::vector<V>{{476.,716.,9.2},{514.,739.,7.3},{592.,751.,4.8},
                   {660.,767.,5.8},{894.,789.,5.8},{1008.,790.,6.6},
                   {1098.,738.,7.2},{1174.,670.,18.2},{1174.,730.,18.2},{1174.,789.,18.2},
                   {1130.,807.,6.6},{1199.,840.,6.6},{1227.,604.,6.6},{1229.,741.,7.6}})
            window(r.x,808.,r.y,ellipse({0.,0.},{r.z,r.z},36));
        window(1071.,808.,803.,rect(-17.,-12.,17.,12.,6.,4));
    }
    if(name.starts_with("Front apron shelf ")){
        for(auto r:std::vector<V>{{471.,584.,7.6},{524.,474.,5.5},{501.,677.,9.4},
                  {555.,631.,4.4},{565.,544.,9.3},{615.,478.,6.2},{654.,649.,5.4},
                  {669.,531.,8.2},{721.,579.,12.2},{783.,469.,5.3},{782.,701.,5.3},
                  {937.,668.,6.1},{976.,704.,5.3},{1080.,665.,6.1},{1097.,471.,9.5},
                  {1110.,610.,6.1},{1093.,542.,4.9},{1036.,579.,6.1}}){
            Plane p{{r.x,left?-r.y:r.y,788.},{0.,0.,1.}};
            slots.push_back({p,ellipse({0.,0.},{r.z,r.z},32),-124.,126.});
        }
    }
    if(name.starts_with("Front apron web ")){
        window(474.,422.,622.,rect(-13.,-19.,13.,19.,9.,5));
        window(1046.,422.,755.,roundCorners({{-23.,-10.},{8.,-26.},{23.,-15.},
                 {24.,21.},{-18.,21.}},10.,5));
        for(auto p:Poly{{428.,589.},{521.,568.},{544.,619.},{549.,699.},{652.,700.},
                 {676.,573.},{764.,589.},{812.,805.},{855.,788.},{914.,765.},
                 {960.,598.},{998.,656.},{1047.,581.},{1107.,539.},{1109.,741.},
                 {1104.,804.},{970.,805.}})
            window(p.x,422.,p.y,ellipse({0.,0.},{5.4,5.4},24));
    }
}
} // namespace p2::housing
