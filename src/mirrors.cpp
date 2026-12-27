#include "p2/mirrors.hpp"
#include <cmath>
#include <algorithm>

namespace p2::mirrors {
namespace {
const V up{0,0,1};
Pin pivot(double a,double b,double r){return {hinge+up*a,up,b-a,r};}
Bands stalk(const Plane& f){
    // Flared oval door seat, section that leans out from the inclined
    // shoulder and a circular horizontal joint at the moving housing.
    Bands net;
    for(auto q:Loop{{2.7,1.,0.},{4.4,1.,0.},{6.2,.974,0.},
            {9.9,.948,.15},{14.8,.964,.53},{18.2,.98,.83},{15.2,1.,.945},{14.,.956,1.}}){
        auto& section=net.emplace_back();
        for(int i=0;i<32;i++){
            P a=polar(1.,2.*pi*i/32.);
            P b{a.x*54.,a.y*30.6};
            V root=f.at(b*q.y,q.x);
            V tip=hinge+V{a.x*34.6,-a.y*33.,6.9};
            auto p=root*(1.-q.z)+tip*q.z;
            // Roll the outer support up to a thin horizontal seat. A
            // gentler curve below it leaves room for the camera boss.
            double low=ease((-a.y+.15)/1.15);
            double w=4.*q.z*(1.-q.z)*low;
            double lip=ease((q.z-.59)/.345);
            p.y+=w*12.+lip*(20.*low+5.);
            // The last loop caps the solid at the flat swivel seat.
            p.z-=w*6.6+lip*(1.-ease((q.z-.83)/.17))*low*4.5;
            p.x-=a.x*3.5*w;
            section.push_back(p);
        }
    }
    return net;
}
// Local reflector axes. The side and plan view on fleet brochure p57
// constrain the cant and fore-aft extent. Do not infer either driver's
// actual adjustment, optical properties or power-fold limits from them.
const V across=normalize(V{.506,1.,0.});
const V rear=cross(across,up);
Poly outline(){
    // Biagi 1422: nominal 174 x 119, measured in the plane of the
    // replacement, not the Y projection. Outline from a detached reflector.
    Poly p{{-73.,-60.},{-53.,-60.},{30.,-57.},{49.,-56.},{67.,-44.},
           {87.,-28.},{87.,-20.},{82.,12.},{78.,21.},{60.,29.},
           {13.,47.},{-30.,58.},{-68.,60.},{-82.,55.},
           {-88.,37.},{-86.,7.},{-77.,-54.}};
    P lo{1.e5,1.e5},hi=-lo;
    for(auto a:closedSpline(p,60))for(int k:{0,1}){
        lo[k]=std::min(lo[k],a[k]);hi[k]=std::max(hi[k],a[k]);
    }
    for(auto& a:p){
        a.x=174.*(a.x-lo.x)/(hi.x-lo.x)-87.;
        a.y=119.*(a.y-lo.y)/(hi.y-lo.y)-59.5;
    }
    return p;
}
// Section centre, vertical position and two scale factors. Cavity
// extends out of the rear face so the glass bed can close the opening.
struct Station {double x,y,z,w,h;};
Bands profile(const std::vector<Station>& sections){
    auto shape=outline();
    Bands net;
    for(auto s:sections){
        auto& ring=net.emplace_back();
        for(P p:shape)ring.push_back(V{s.x,s.y,s.z}+across*(p.x*s.w)+up*(p.y*s.h));
    }
    return net;
}
Bands facePlate(V centre,std::initializer_list<P> stations){
    std::vector<Station> path;
    for(P p:stations){
        auto c=centre+rear*p.x;
        path.push_back({c.x,c.y,c.z,p.y,p.y});
    }
    return profile(path);
}
Solid sample(const Form& form){
    if(auto p=std::get_if<Pin>(&form)){
        Plane axis{p->base,p->axis};
        return Solid::Cylinder(p->length,p->radius,p->radius,{64}).Transform(axis.matrix());
    }
    if(auto p=std::get_if<Slot>(&form))
        return prism(p->loop,p->start,p->end-p->start).Transform(p->frame.matrix());
    if(auto p=std::get_if<Machined>(&form)){
        const auto& f=p->frame;
        return profile::mesh(p->shape).Transform({f.u,f.normal,f.v,f.origin});
    }
    const auto& net=std::get<Bands>(form);
    // Refinement through the maximum half-breadth of the domed surface.
    return net.size()==9?sampleCapped(net,13,12):sampleCapped(net,7,12);
}
// Taper the nose and lower the windward crown progressively into the
// leading edge. Share the deformation with the cavity. The glass bed,
// drive axis and outer flank at maximum span stay on their datums.
Bands headProfile(const std::vector<Station>& stations){
    auto net=profile(stations);
    for(auto& loop:net)for(auto& p:loop){
        p.z-=.285*std::max(0.,p.z-1028.)*ease((1695.-p.x)/99.);
        p.z+=8.*ease((1620.-p.x)/37.)*ease((1041.-p.z)/23.);
    }
    return net;
}
Bands headBlank(){
    return headProfile({{1578.,880.,1053.,.049,.042},{1580.,883.,1054.,.259,.278},
        {1596.,888.,1055.,.587,.614},{1620.,895.,1057.,.826,.827},
        {1652.,903.,1060.,.944,.953},{1693.,909.5,1062.,1.014,1.034},
        {1717.,912.,1062.,1.041,1.054},{1723.,912.4,1062.,1.038,1.052},
        {1724.,912.5,1062.,1.027,1.035}});
}
} // namespace
Solid printHead(){
    // Keep the uncut exterior and its planar back in the display print.
    // Clipped sides, journals and the indicator recess belong to the assembly.
    auto sealed=sample(headBlank());
    return sealed.Translate({0.,Car::span*.5-high(sealed).y,0.});
}
V pad(V p){
    if(p.x<1550.||p.x>1785.||p.z<890.||p.z>986.)return p;
    auto f=seat();
    V foot=p;
    foot.y-=dot(p-f.origin,f.normal)/f.normal.y;
    double r=std::hypot(dot(foot-f.origin,f.u)/54.5,dot(foot-f.origin,f.v)/31.2);
    p.y=mix(p.y,foot.y,ease((1.78-r)/.59));
    return p;
}
std::vector<Piece> pieces(){
    auto f=seat();
    std::vector<Piece> parts;
    auto put=[&](std::string label,Mat mat,Form solid,std::vector<Form> sub={},std::vector<Form> keep={}){
        parts.push_back({std::move(label),mat,std::move(solid),std::move(sub),std::move(keep)});
    };
    mount(parts);
    // A recess for the camera in the fixed stalk, below the folding joint.
    V eye{1654.,903.5,951.2};
    V aim=normalize(V{-.035,.614,-.79});
    auto lens=[&](double a,double b,double r){return Pin{eye+aim*a,aim,b-a,r};};
    Plane split{{1667.,896.,952.},{0.,-.54,.842}};
    auto bed=rect(-145.,-135.,145.,135.);
    std::vector<Form> tools{pivot(-6.,12.,24.5),lens(-13.,32.,10.75)};
    put("Pedestal",Black,stalk(f),tools,{Slot{split,bed,.21,115.}});
    put("Mirror lower cover",Black,stalk(f),tools,{Slot{split,bed,-115.,-.21}});
    put("Underside bezel",Black,lens(-12.7,2.3,10.4),{lens(-14.,4.,6.9)});
    put("Underside optic",Sensor,lens(-11.4,3.35,6.55));
    put("Mirror swivel",Seal,pivot(-5.8,7.6,24.16),{pivot(-10.,10.,10.65)});

    auto shell=headBlank();
    auto cavity=headProfile({{1587.,881.,1053.,.054,.052},{1588.,884.,1054.,.241,.232},
        {1603.,889.,1055.,.545,.547},{1627.,896.,1057.,.789,.760},
        {1657.,904.,1060.,.904,.884},{1694.,910.,1062.,.963,.964},
        {1717.,912.,1062.,.982,.983},{1725.,912.5,1062.,.981,.981},
        {1736.,907.,1062.,.984,.985}});
    double dy=Car::span*.5-high(sample(shell)).y;
    for(auto net:{&shell,&cavity})for(auto& loop:*net)for(auto& p:loop)p.y+=dy;
    V centre{1724.,912.5+dy,1062.};
    // The repeater starts on the painted outer flank and reaches the
    // edge of the glass. Its lower edge follows the tilted shroud joint.
    Plane seam{{1660.,912.,1031.35},{-.063,-.051,1.}};
    seam.u=normalize(V{1.,0.,.063});
    seam.v=cross(seam.normal,seam.u);
    Plane strip{seam.origin,seam.v};
    strip.u=seam.u;strip.v=seam.normal;
    auto area=rect(-240.,-240.,240.,240.);
    Slot slot{strip,rect(-29.,-2.,146.,6.34,3.2,8),1.,155.};
    Slot reach{strip,rect(-28.6,-1.56,142.,5.94,2.9,8),2.,151.};
    put("Housing",Paint,shell,{cavity,slot},{Slot{seam,area,.52,180.}});
    put("Lower shroud",Black,shell,{cavity,pivot(-4.,53.,14.6)},
        {Slot{seam,area,-180.,-.09}});
    parts.back().join.emplace_back(pivot(8.14,40.3,24.4));
    put("Mirror journal",Graphite,pivot(-5.72,78.,10.21),{pivot(-7.,80.,6.32)});
    put("Mirror rotor sleeve",Alloy,pivot(8.35,39.85,14.28),{pivot(7.,43.,10.54)});
    // The arm connects the two axes inside the head. These housings
    // reserve real volume for an estimated drive, without gear details.
    put("Mirror fold drive",Graphite,pivot(40.16,72.41,21.05),{pivot(39.,75.,10.56)});
    put("Mirror bearing cap",Black,pivot(72.71,77.4,15.4),{pivot(72.,79.,10.55)});
    Plane frame{centre-rear*36.-up*4.,rear};
    frame.u=across;frame.v=cross(frame.u,frame.normal);
    profile::Recipe arm;
    arm.turn({{9.8,-8.64},{24.,-8.64},{31.2,-3.44},{31.2,-.35},
              {28.6,-.35},{28.6,5.64},{22.15,5.64},{21.,2.19},{9.8,2.19}},80);
    arm.extrude(rect(-70.,-3.42,-16.85,18.4,5.,6),-14.,-5.15);
    arm.extrude(rect(-69.,-1.05,-20.,16.22,4.,6),-18.5,-13.4);
    arm.cut.push_back({profile::Feature::Extrusion,rect(-44.,2.2,-29.,12.68,4.,6),{},-20.,-2.});
    for(int i=0;i<3;i++)arm.bore(profile::axis(2.83,-11.,4.),polar(15.85,(i+.25)*2.*pi/3.),36);
    put("Mirror drive cradle",Alloy,Machined{frame,arm},{pivot(36.,87.,21.4)});
    auto innerBelt=[&](double d){
        auto b=shell;
        for(auto& row:b)for(auto& p:row)p-=seam.v*d+seam.u*(.77*d);
        return b;
    };
    put("Indicator",Optic,shell,{cavity,innerBelt(1.51)},{Slot{seam,area,.48,7.},reach});
    put("Mirror light guide",Chrome,innerBelt(1.82),{cavity},
        {Slot{seam,area,.58,7.},Slot{strip,rect(-28.26,-1.37,141.,5.79,2.86,7),3.16,151.}});
    put("Glass backing",Seal,facePlate(centre,{{.46,1.021},{1.22,1.029},{3.7,1.027},{4.8,1.015}}));
    Plane warning{centre+across*51.+up*23.,rear};
    warning.u=across*std::cos(.37)-up*std::sin(.37);
    warning.v=cross(warning.normal,warning.u);
    auto glass=facePlate(centre,{{4.96,.994},{5.3,1.},{5.55,1.},{6.85,1.},{7.28,.997}});
    put("Reflector",Reflect,glass,{Slot{warning,rect(-13.,-1.1,13.,1.1,1.,4),6.6,8.}});
    put("Mirror blind spot window",Sensor,Slot{warning,rect(-12.88,-.99,12.88,.99,.93,4),6.68,7.26});
    put("Mirror drive case",Black,Pin{centre-rear*36.-up*4.,rear,36.22,37.},
        {Pin{centre-rear*39.-up*4.,rear,9.,29.}});
    return parts;
}
bool folds(const std::string& name){
    // The entire frameless head moves. Its base, surround camera, loom
    // and spindle remain on the door. Names include the hand suffix.
    if(name.size()<3)return false;
    auto label=std::string_view(name).substr(0,name.size()-2);
    for(auto s:{"Housing","Lower shroud","Indicator","Mirror light guide","Glass backing",
                "Reflector","Mirror blind spot window","Mirror drive case","Mirror rotor sleeve",
                "Mirror drive cradle","Mirror fold drive","Mirror bearing cap"})
        if(label==s)return true;
    return false;
}
void add(Model& model){
    for(auto& item:pieces()){
        auto solid=sample(item.solid);
        for(auto& f:item.join)solid=solid+sample(f);
        for(auto& f:item.subtract)solid=solid-sample(f);
        for(auto& f:item.intersect)solid=solid^sample(f);
        std::string note="Two sides constrained by 1985 mm deployed span. Biagi 1422 replacement listing, donor photos and MY24 drawing. Housing shape and glass poses inferred.";
        if(item.name.starts_with("Mirror ")||item.name.starts_with("Underside"))
            note="MY22 service sheet and donor photos inform the layout. Screw locations, pivots, wire route, camera, drive internals and accessory interfaces are estimates. No pinout.";
        if(item.name.ends_with("retainer"))
            note="Two lower marks on a donor door represented as eyelets. Type, placement and attachment to this estimated support are unconfirmed.";
        model.both("Mirrors",item.name,item.finish,solid,Print::Skip,note);
    }
}
} // namespace p2::mirrors
