#include "p2/wheelhouses.hpp"
#include "p2/shocks.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>

namespace p2::housing {
V origin(bool front){
    if(front)return {Car::front-2.,660.,309.};
    return {Car::rear+119.,643.,286.};
}
V direction(bool front){
    double pitch=(front?5.:-8.8)*deg;
    double roll=(front?14.:4.7)*deg;
    return normalize(V{std::sin(pitch)*std::cos(roll),-std::sin(roll),std::cos(pitch)*std::cos(roll)});
}
namespace {
double ramp(double p,double a,double b){return ease((p-a)/(b-a));}
double land(double p,double a,double b,double c,double d){
    return ramp(p,a,b)*ramp(p,d,c);
}
} // namespace
BodyPanel opposite(BodyPanel p){
    p.name.back()='L';
    for(auto& face:p.faces){
        face.flip=!face.flip;
        for(auto& row:face.poles)for(auto& v:row)v=mirrorY(v);
    }
    return p;
}
namespace {
// Each section has two distinct skins through the crown, upright flange
// and turned lower lip. Positive distance is away from the tyre.
struct Arc {
    double phi,axle;
    Loop face,back;
    double u()const{return std::cos(axle==Car::front?std::max(0.,phi):phi);}
    double v()const{return std::sin(phi);}
    void form(double y,double r,double dy,double dr){
        face.emplace_back(axle+u()*r,y,Car::centerZ+v()*r);
        back.emplace_back(axle+u()*(r+dr),y+dy,Car::centerZ+v()*(r+dr));
    }
};
template<class F>BodyPanel span(std::string name,double axle,double from,double to,int n,F step){
    Patch p{name+" R",{},false},q{name+" R return",{},false};
    for(int i=0;i<=n;++i){
        Arc a{mix(from,to,i/double(n))*deg,axle,{},{}};
        step(a);
        p.poles.push_back(std::move(a.face));
        q.poles.push_back(std::move(a.back));
    }
    return {p.name,closeSheet(p,q)};
}
double slope(double phi){
    return land(phi/deg,106.,124.,146.,165.);
}
// The outer pressing drops under the lower C post. Its second edge
// rolls up at the inboard seam. The seam is open at both ends.
BodyPanel rearOuter(){
    return span("Rear wheelhouse crown",Car::rear,-10.,182.,102,[](Arc& a){
        double d=slope(a.phi);
        double h=397.-14.4*d;
        double side=844.+15.*std::max(0.,a.v());
        double rib=3.2*land(a.phi/deg,15.,20.,93.,103.)*
                    (land(a.phi/deg,24.,28.,30.,34.)+land(a.phi/deg,83.,87.,89.,93.));
        a.form(641.,h+20.,-1.67,0.);
        a.form(641.,h+11.,-1.67,0.);
        a.form(642.,h+4.,-1.55,-.9);
        a.form(646.,h+1.,-.55,-1.58);
        a.form(652.,h,0.,-1.68);
        a.form(665.,h+rib,0.,-1.68);
        a.form(691.,h+1.+rib,0.,-1.68);
        a.form(723.,h+1.5+rib,0.,-1.68);
        a.form(765.,h+4.+rib+2.*d,0.,-1.68);
        a.form(799.,403.+rib-6.*d,0.,-1.68);
        a.form(822.,404.+rib-3.*d,0.,-1.68);
        a.form(side-11.,405.5-2.*d,0.,-1.68);
        a.form(side-4.,405.-2.*d,0.,-1.68);
        a.form(side,405.-2.*d,0.,-1.68);
    });
}
BodyPanel rearInner(){
    return span("Rear tub inner",Car::rear,26.,153.,76,[](Arc& a){
        double d=slope(a.phi);
        double h=396.-14.4*d;
        double lo=std::min(327.,218.5/a.v());
        double t=a.phi/deg;
        double r=land(t,42.,46.,48.,52.)+land(t,112.,116.,118.,122.);
        a.form(539.6,lo,1.65,0.);
        a.form(539.6,lo+5.,1.65,0.);
        a.form(539.8,mix(lo,337.,.48),1.65,0.);
        a.form(540.4,336.,1.64,-.28);
        a.form(544.,349.,1.62,-.56);
        a.form(549.,359.,1.55,-.82);
        a.form(559.,372.+r,1.25,-1.07);
        a.form(575.,382.5+2.*r-2.*d,.87,-1.42);
        a.form(595.,390.+2.*r-6.*d,.47,-1.56);
        a.form(612.,394.+2.*r-12.*d,.18,-1.61);
        a.form(625.,h,.08,-1.66);
        a.form(632.,h,-.02,-1.67);
        a.form(635.,h+2.,1.2,-1.15);
        a.form(636.,h+6.,1.67,0.);
        a.form(636.,h+13.,1.67,0.);
        a.form(636.,h+21.,1.67,0.);
    });
}
// The outer crown passes below the long fender support and finishes
// with an upstanding weld land. Both lips turn up together. The inner
// pressing picks up the cowl extension and the pierced strut seat.
BodyPanel frontOuter(){
    return span("Front wheelhouse crown",Car::front,-10.8,155.,105,[](Arc& a){
        double t=a.phi/deg;
        double crown=land(t,45.,62.,116.,128.);
        double ridge=3.4*land(t,35.,40.,42.,47.)+2.6*land(t,126.,130.,132.,138.);
        double h=400.5+1.9*crown+1.8*ramp(t,4.,23.);
        double y=855.+6.*std::max(0.,a.v())-16.*ramp(t,131.,152.)-17.*ramp(t,10.,-5.);
        a.form(673.,h+20.,-1.7,0.);
        a.form(673.,h+12.,-1.7,0.);
        a.form(674.,h+4.,-1.43,-.91);
        a.form(678.,h+.5,-.57,-1.58);
        a.form(685.,h,0.,-1.72);
        a.form(694.,h+ridge,0.,-1.72);
        a.form(716.,h+ridge,0.,-1.72);
        a.form(731.,h+1.7,0.,-1.72);
        a.form(745.,h+3.3,0.,-1.72);
        a.form(775.,h+4.+ridge,0.,-1.72);
        a.form(806.,407.+ridge,0.,-1.72);
        a.form(y-21.,408.+ridge,0.,-1.72);
        a.form(y-14.,407.5,0.,-1.72);
        a.form(y-10.,406.4,0.,-1.72);
        a.form(y,406.4,0.,-1.72);
    });
}
BodyPanel frontInner(){
    return span("Front tub inner",Car::front,48.,149.,76,[](Arc& a){
        double t=a.phi/deg;
        double h=401.4+2.3*land(t,46.,63.,128.,141.);
        double rib=4.5*(land(t,49.,52.,54.,57.)+land(t,103.,106.,109.,113.)+
                     land(t,128.,132.,135.,140.));
        double corner=land(t,84.,101.,144.,157.);
        a.form(428.,h-16.,1.76,0.);
        a.form(428.,h-10.,1.76,0.);
        a.form(428.,h+1.,1.74,-.28);
        a.form(430.,h+7.,1.31,-1.);
        a.form(436.,h+10.,.6,-1.67);
        a.form(442.,h+11.,0.,-1.82);
        a.form(462.,h+11.+rib,0.,-1.82);
        a.form(487.,h+11.+rib,0.,-1.82);
        a.form(514.,h+11.+rib,0.,-1.82);
        a.form(540.,h+11.+rib-12.*corner,0.,-1.82);
        a.form(564.,h+9.+rib-16.*corner,0.,-1.82);
        a.form(592.,h+5.+rib-12.*corner,0.,-1.82);
        a.form(622.,h+rib,0.,-1.82);
        a.form(649.,h,0.,-1.82);
        a.form(660.,h,0.,-1.82);
        a.form(665.,h+1.,.57,-1.65);
        a.form(668.,h+4.,1.59,-.93);
        a.form(668.,h+10.,1.8,0.);
        a.form(668.,h+20.,1.8,0.);
    });
}
} // namespace
std::vector<BodyPanel> stampings(bool front){
    std::vector<BodyPanel> out;
    auto pair=[&](BodyPanel p){
        out.push_back(p);
        out.push_back(opposite(std::move(p)));
    };
    if(front){
        pair(frontOuter());
        pair(frontInner());
        for(auto& p:apronPressings())pair(std::move(p));
    }else{
        pair(rearOuter());
        pair(rearInner());
        pair(shock::seat());
        pair(shock::returnWall());
        for(auto& p:quarterSteel())pair(std::move(p));
    }
    return out;
}
void apertures(const std::string& name,std::vector<openings::Hole>& holes){
    shock::passages(name,holes);
    if(name.starts_with("Rear damper tower ")){
        bool left=name.ends_with(" L");
        for(auto c:Poly{{69.,466.},{-66.,414.},{-82.,362.},{-21.,470.},{92.,491.}}){
            auto f=shock::frame(false);
            auto p=shock::point({c.x,-43.,c.y});
            holes.push_back({left?mirrorY(p):p,left?mirrorY(f[1]):f[1],
                    c.y==362.?4.:c.y==470.||c.y==491.?6.7:5.8,34.,48});
        }
    }
    if(name.starts_with("Front tub inner ")||name.starts_with("Front apron shelf ")){
        auto up=direction(true),base=origin(true);
        bool left=name.ends_with(" L");
        if(left){up=mirrorY(up);base=mirrorY(base);}
        double radius=name.starts_with("Front apron shelf ")?94.5:96.8;
        holes.push_back({base+up*434.,up,radius,196.,144});
    }
    if(name.starts_with("Rear tub inner ")||name.starts_with("Rear wheelhouse crown ")){
        auto up=direction(false),base=origin(false);
        bool left=name.ends_with(" L");
        if(left){up=mirrorY(up);base=mirrorY(base);}
        holes.push_back({base+up*416.,up,60.,196.,128});
    }
}
void add(Model& m,bool front){
    for(const auto& p:stampings(front)){
        auto solid=openings::pierce(adaptiveBand(p.faces,.055),p.name);
        m.add("Wheel wells",p.name,Paint,solid,Print::Skip,
             "Wheelhouse pressings from exposed shell views. Provisional seam and suspension passage");
    }
    if(!front)for(const auto& q:vents()){
        auto part=prism(q.border,q.start,q.end-q.start);
        std::vector<Solid> removals;
        for(const auto& s:q.slots)removals.push_back(prism(s,q.start-1.,q.end-q.start+2.));
        if(!removals.empty())part=part-unite(removals);
        m.add("Wheel wells",q.name,q.color,part.Transform(q.frame.matrix()),Print::Skip,
              "31369380 vent style. Envelope from a grid photograph. Position and interface unverified");
    }
}
} // namespace p2::housing
