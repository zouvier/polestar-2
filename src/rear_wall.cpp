#include "p2/rear_wall.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
namespace p2::rear {
namespace {
using openings::Plane;
constexpr const char* basis="Rear wall and bar from loose panel and hatch photographs. Mounting stations, apertures and hardware are illustrative. No towing, crash or fit data";
constexpr double wallX=4355.;
constexpr double beamZ=421.;
constexpr V rearward{1,0,0};
// Looking forward from behind the car. Six attachment bosses follow
// the installed bar. The ~60 mm short pitch is a grid-photo estimate.
// Vertical separation and position in the vehicle are layout choices.
const std::array<P,3> studs{{{515.,495.},{455.,495.},{515.,354.}}};
std::string hand(double s){return s>0.?" R":" L";}
std::string station(int i,double s){return std::string(i==0?"upper":i==1?"inner":"lower")+hand(s);}
double blend(double x,double a,double b){return ease((x-a)/(b-a));}
double between(double x,double a,double b,double c,double d){return blend(x,a,b)*blend(x,d,c);}
double bulge(double w){return blend(w,429.,382.);}
double beamLine(double y){
    double t=std::abs(y)/592.;
    return 4495.-18.*t*t-22.*std::pow(t,6);
}
// This is a hollow extrusion with an inset web in each face. Both
// sections are explicit. Avoid pinching the return through the steps.
BodyPanel beam(){
    std::string name="Rear reinforcement";
    Bands a,b;
    for(double y:{-589.,-573.,-549.,-514.,-487.,-459.,-417.,-347.,-255.,-137.,0.,
                 137.,255.,347.,417.,459.,487.,514.,549.,573.,589.}){
        auto& outside=a.emplace_back();auto& inside=b.emplace_back();
        double x=beamLine(y);
        auto pt=[&](double u,double v,double dx,double dz){
            outside.emplace_back(x+u,y,beamZ+v);
            inside.emplace_back(x+u+dx,y,beamZ+v+dz);
        };
        for(double s:{1.,-1.}){
            pt(-23*s,-56*s,1.4*s,2.2*s);
            pt(20*s,-56*s,-1.1*s,2.2*s);
            pt(25*s,-56*s,-1.9*s,2.2*s);
            pt(27*s,-54*s,-2.4*s,1.7*s);
            pt(27*s,-29*s,-2.4*s,0);
            pt(27*s,-7*s,-2.4*s,-1.1*s);
            pt(26*s,-4.5*s,-2.5*s,-1.4*s);
            pt(23.4*s,-3.7*s,-2.6*s,-1.3*s);
            pt(22.5*s,0,-2.6*s,0);
            pt(23.4*s,3.7*s,-2.6*s,1.3*s);
            pt(26*s,4.5*s,-2.5*s,1.4*s);
            pt(27*s,7*s,-2.4*s,1.1*s);
            pt(27*s,33*s,-2.4*s,0);
            pt(27*s,52*s,-2.4*s,-1.2*s);
            pt(26*s,55*s,-2.3*s,-1.7*s);
            pt(24*s,56*s,-1.7*s,-2.2*s);
        }
    }
    auto cap=[](const Loop& a,const Loop& b){
        Loop c,d;
        for(size_t j=0;j<a.size();++j){
            c.push_back(a[j]+(b[j]-a[j])/3.);
            d.push_back(b[j]+(a[j]-b[j])/3.);
        }
        return Bands{a,c,d,b};
    };
    std::reverse(b.begin(),b.end());
    return {name,rolledBand(name,{a,cap(a.back(),b.front()),b,cap(b.back(),a.front())})};
}
std::vector<double> levels(){
    std::vector<double> v{0.,51.,98.,116.,124.,131.,143.,167.,182.,187.,204.,234.,249.,253.,272.,278.,288.,306.,323.,339.,352.,376.,
              385.,391.,397.,404.,411.,421.,432.,441.,449.,493.,536.,553.,560.,579.,593.,618.,646.,687.,706.,720.};
    auto out=v;
    for(auto y:v)if(y)out.insert(out.begin(),-y);
    return out;
}
BodyPanel closing(){
    Patch p{"Cargo closing panel",{},false};
    for(double y:levels()){
        auto& r=p.poles.emplace_back();
        double w=std::abs(y);
        double lo=328.+6.*blend(w,269.,316.)+42.*blend(w,538.,636.);
        double foot=bulge(w);
        for(double f:{0.,.021,.062,.102,.119,.156,.186,.205,.242,.31,.425,.46,.54,.61,.67,.71,.74,.81,.86,.95,.982,1.}){
            double z=mix(lo,554.8,f);
            double x=wallX+mix(blend(w,404.,354.),foot,blend(z,513.,543.))*(39.+20.*blend(z,347.,544.)+12.*between(z,327.,353.,430.,469.));
            x+=foot*2.9*between(f,.08,.11,.16,.205);
            x-=blend(w,556.,722.)*(48.+9.*blend(z,437.,556.));
            x+=9.5*between(w,573.,604.,660.,693.)*between(z,413.,446.,481.,507.);
            r.emplace_back(x,y-std::copysign(56.*blend(w,612.,721.)*blend(z,505.,431.),y),z);
        }
    }
    return {p.name,closeSheet(p,{-1.9,0.,0.})};
}
// A second pressing contains the latch recess and the hollow end wings.
// At the centre it turns aft under the short upper latch ledge.
BodyPanel tiePanel(){
    Patch p{"Cargo back tie panel",{},false};
    for(double y:levels()){
        auto& r=p.poles.emplace_back();
        double w=std::abs(y);
        double wing=blend(w,452.,616.);
        double minX=wallX+61.*bulge(w)-57.*blend(w,556.,722.);
        double hi=682.+46.*wing-19.*blend(w,654.,720.);
        double topX=4509.-33.*sqr(y/401.)-49.*blend(w,397.,521.)
                    -101.*blend(w,557.,727.);
        double midX=4456.-33.*sqr(w/452.)-73.*blend(w,559.,694.);
        for(auto k:Poly{{0.,0},{.05,0},{.09,1.2},{.13,5.1},{.2,9.4},{.28,10.},
                 {.37,8.},{.43,1.},{.52,0},{.59,2.},{.69,3.},{.82,4.},{.91,2.8},{.94,0},{.984,0},{1.,0}}){
            double t=k.x;
            double x=mix(minX,midX,blend(t,0.,.438-.247*between(w,481.,533.,570.,623.)));
            x=mix(x,topX,blend(t,.52,1.));
            x+=k.y-9.*blend(w,170.,116.)*between(t,.14,.3,.88,1.);
            x+=6.*between(w,305.,335.,466.,527.)*between(t,.12,.21,.49,.57);
            x+=7.7*between(w,148.,180.,246.,284.)*between(t,.18,.32,.6,.7);
            x+=4.8*blend(w,134.,106.)*blend(t,.71,.99);
            r.emplace_back(x,y,mix(561.,hi,t));
        }
    }
    return {p.name,closeSheet(p,V{-2.25,0.,0.})};
}
Poly hex(double apothem){
    Poly p;for(int i=0;i<6;++i)p.push_back(polar(2.*apothem/std::sqrt(3.),i*pi/3.));
    return p;
}
} // namespace
std::vector<BodyPanel> wall(){return {closing(),tiePanel(),beam()};}
std::vector<Plate> plates(){
    std::vector<Plate> parts;
    for(double s:{-1.,1.}){
        Poly p=roundCorners({{421.,346.},{460.,337.},{531.,337.},{554.,367.},
            {554.,490.},{534.,516.},{443.,516.},{410.,477.},{410.,373.}},13.);
        for(auto& q:p)q.x*=s;
        parts.push_back({"Rear beam end plate"+hand(s),Chrome,{{wallX,0,0},rearward},p,1.2,4.7});
        for(int j=0;j<3;++j){
            auto q=studs[j];
            parts.push_back({"Rear beam nut "+station(j,s),Brake,
                {{wallX,s*q.x,q.y},rearward},hex(7.5),8.1,16.85});
        }
    }
    return parts;
}
std::vector<Axis> turnedParts(){
    std::vector<Axis> parts;
    for(double s:{-1.,1.})for(int j=0;j<3;++j){
        auto [y,z]=studs[j];auto label=station(j,s);
        V datum{wallX,s*y,z};
        parts.push_back({"Rear beam stud "+label,Chrome,datum,
            {{0.,-6.5},{9.,-6.5},{10.,-5.9},{10.,-3.},{4.8,-3.},{4.8,22.6},{3.8,24.},{0.,24.}}});
        parts.push_back({"Rear beam washer "+label,Graphite,datum,
            {{5.62,5.38},{11.65,5.38},{11.65,7.22},{10.9,7.55},{5.62,7.55}}});
    }
    return parts;
}
void drill(const std::string& name,std::vector<openings::Hole>& holes){
    auto add=[&](double x,double y,double z,double r){holes.push_back({{x,y,z},rearward,r});};
    bool panel=name=="Cargo closing panel";
    for(double s:{-1.,1.}){
        bool plate=name=="Rear beam end plate"+hand(s);
        if(plate||panel)for(auto q:studs)add(wallX,s*q.x,q.y,plate?6.95:5.6);
        if(plate&&s>0.)add(wallX,484.,459.,8.31);
        if(panel){
            add(wallX+32.,s*375.,356.,6.2);
            add(wallX-1.,s*544.,362.,4.8);
        }
        for(int j=0;j<3;++j)if(name=="Rear beam nut "+station(j,s))
            add(wallX+12.,s*studs[j].x,studs[j].y,5.23);
        if(name=="Rear reinforcement"){
            for(double y:{91.,273.,455.})for(double z:{-36.,36.})
                add(beamLine(y)+26.,s*y,beamZ+z,4.73);
            add(beamLine(0)+26.,s*11.,beamZ,3.55);
        }
    }
}
void piercings(const std::string& name,std::vector<openings::Slot>& list){
    auto add=[&](double x,double y,double z,Poly path,double depth=24.){
        list.push_back({{{x,y,z},rearward},std::move(path),-depth,depth});
    };
    if(name=="Cargo closing panel"){
        for(double s:{-1.,1.})add(wallX,s*483.,424.,
            roundCorners({{-48.,34.},{48.,34.},{40.,-34.},{-40.,-34.}},5.,5));
        for(double s:{-1.,1.})add(wallX-18.,s*610.,473.,rect(-30.,-24.,30.,24.,22.,10),49.);
        add(4406.,222.,349.,rect(-31.,-9.,31.,9.,8.9,6));
    }
    if(name=="Cargo back tie panel"){
        for(double s:{-1.,1.}){
            add(4425.,s*221.,611.,roundCorners({{-24.,21.},{24.,21.},{20.,4.},
                 {4.,-26.},{-4.,-26.},{-20.,4.}},5.),92.);
            add(4425.,s*133.,612.,rect(-17.,-8.,17.,8.,2.),92.);
            add(4425.,s*308.,612.,ellipse({0.,0.},{6.7,6.7},32),98.);
            add(4425.,s*418.,609.,ellipse({0.,0.},{3.8,3.8},32),98.);
            add(4380.,s*547.,637.,rect(-6.,-28.,6.,28.,5.8,6),132.);
            add(4445.,s*75.,657.,ellipse({0.,0.},{5.45,5.45},32),92.);
            add(4425.,s*366.,609.,rect(-13.,-5.,13.,5.,4.5),92.);
            add(4340.,s*622.,677.,rect(-59.,-12.,59.,12.,11.6,6),162.);
        }
        add(4458.,0.,612.,roundCorners({{-64.,8.},{64.,8.},{64.,-8.},{32.,-8.},
                {25.,-15.},{-25.,-15.},{-32.,-8.},{-64.,-8.}},3.),35.);
    }
    if(name=="Rear beam end plate L")add(wallX,-485.,425.,rect(-10.3,-25.8,10.3,25.8,10.1,6));
    if(name=="Rear beam end plate R")add(wallX,485.,399.,roundCorners({{-4.,12.},{4.,12.},{4.,-2.},{6.,-5.},
                {6.,-10.},{3.,-13.},{-3.,-13.},{-6.,-10.},{-6.,-5.},{-4.,-2.}},2.3,4));
    if(name=="Rear reinforcement"){
        // The opening is visible through the removable RH cover. No
        // receiver thread or towing geometry is defined here.
        add(beamLine(502.),502.,388.,ellipse({0.,0.},{16.1,16.1},64),53.);
        add(beamLine(-502.)+26.,-502.,388.,rect(-10.,-4.6,10.,4.6,4.3),16.);
    }
}
void add(Model& m){
    for(auto& p:wall()){
        auto body=adaptiveBand(p.faces,.053);
        bool bar=p.name=="Rear reinforcement";
        m.add(bar?"End supports":"Aperture supports",p.name,Paint,
               openings::pierce(body,p.name),Print::Skip,basis);
    }
    for(const auto& p:plates()){
        auto flat=prism(p.perimeter,p.start,p.end-p.start).Transform(p.datum.matrix());
        m.add("End supports",p.name,p.color,openings::pierce(flat,p.name),Print::Skip,basis);
    }
    for(const auto& a:turnedParts())m.add("End supports",a.name,a.color,
            revolved(a.profile,48).Rotate(0.,0.,-90.).Translate(a.seat),Print::Skip,basis);
}
} // namespace p2::rear
