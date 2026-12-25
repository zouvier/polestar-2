#include "p2/smartzone.hpp"
#include "p2/surface.hpp"

namespace p2::smart {
namespace {
// Shared projected outlines in the local front insert plane.
// 32337728 / 32337729 loose grille photographs and MY24 strip-down
// illustrations pp.14,18–21 establish layout only. Fields of view,
// transmittance, alignment, receiver locations and hardware sizes are unknown.
constexpr auto basis="Facelift front panel study. All interfaces inferred. Do not fit or obstruct sensors";
Poly port(double r,double u,double h){return ellipse({u,h},{r,r},32);}
constexpr double cameraHeight=34.;
const Poly anchors{{-57.,37.},{57.,37.},{-60.,-45.},{65.,-45.}};
Poly recess(double a,double h,double r){return rect(-a,-h,a,h,r,5);}
Poly receiver(){return rect(-24.,-49.,56.,14.,7.,5);}
Poly auxiliary(){return rect(-55.,-7.,-38.,13.,4.,4);}
Poly camera(){return rect(-16.6,20.8,16.6,47.2,3.2,4);}
// A shoulder and its receiving window share one axis. The two sets of
// twelve follow the trim removal sequence. All depths, window positions,
// engagement and draft remain provisional.
struct Spring{
    const char* part;
    openings::Plane seat;
    double root,shoulder,width;
    bool vertical;
    int sense;
    double slope;
};
const std::vector<Spring>& clips(){
    static const auto all=[]{
        std::vector<Spring> tabs;
        auto band=[&](const char* part,double y,double z,double root,double shoulder,
                      double width,int sense,double rake){
            for(int hand:{-1,1}){
                bool upright=width<0.;
                tabs.push_back({part,{{0.,hand*y,z},{1.,0.,0.}},root,shoulder,std::abs(width),
                                upright,upright?hand*sense:sense,upright?rake:hand*rake});
            }
        };
        constexpr auto lip="Lower shield surround";
        band(lip,43.,559.,10.8,26.2,18.,1,.014);
        band(lip,110.,559.,12.1,27.4,18.,1,.027);
        band(lip,170.,559.,14.24,29.2,18.,1,.043);
        band(lip,240.,560.,18.18,32.8,18.,1,.069);
        band(lip,306.,560.,23.70,37.6,18.,1,.100);
        band(lip,360.,564.,31.1,44.6,18.,1,.176);
        constexpr auto face="SmartZone face";
        band(face,91.,617.,15.67,40.5,16.,1,.022);
        band(face,208.,617.,19.92,43.1,16.,1,.055);
        band(face,306.,617.,27.22,47.8,16.,1,.097);
        band(face,400.,634.,43.36,60.9,14.,1,.284);
        band(face,447.,699.,55.36,71.4,-16.,-1,-.018);
        band(face,415.,735.,48.61,63.1,14.,1,.167);
        auto cover=[&](double y,double z,double width,int sign){
            auto f=datum();f.origin=f.at({y,z},0.);
            tabs.push_back({"Sensor cover",f,1.18,10.13,std::abs(width),width<0.,sign,0.});
        };
        cover(-39.,49.6,20.,1);cover(43.,49.6,20.,1);
        cover(-42.,-49.8,20.,-1);cover(65.,-20.,-14.,1);
        return tabs;
    }();
    return all;
}
Poly throat(const Spring& s,double a=0.,double b=0.){
    double u=s.width*.5+.98,v=1.87;
    if(s.vertical)std::swap(u,v);
    return rect(a-u,b-v,a+u,b+v,.67,3);
}
} // namespace
std::vector<V> cameraRelief(){
    // Four flat facets meet at the lower edge of the front camera.
    // The cutter starts ahead of the painted skin to avoid a coincident face.
    auto f=datum();
    constexpr double a=67.8,b=16.39;
    return {f.at({-a,9.7},-1.06),f.at({a,9.7},-1.06),
            f.at({a,48.8},-1.06),f.at({-a,48.8},-1.06),
            f.at({-b,20.66},.97),f.at({b,20.66},.97)};
}
std::vector<openings::Slot> hooks(const std::string& name){
    std::vector<openings::Slot> out;
    returns(name,out);
    for(const auto& s:clips())if(name==s.part){
        auto f=s.seat;
        // A slight shear follows the panel across the width of the tab.
        auto across=s.vertical?f.v:f.u;
        f.u=(s.vertical?f.u:f.v)*double(s.sense);
        f.v=s.seat.normal;f.normal=across+f.v*s.slope;
        auto h=s.shoulder;
        Poly tab{{-1.32,s.root},{1.32,s.root},{.94,s.root+1.98},
                 {.94,h},{3.04,h+.23},{3.04,h+1.24},
                 {.12,h+4.72},{-.94,h+4.72},{-.94,s.root+1.98}};
        out.push_back({f,std::move(tab),-.5*s.width,.5*s.width});
    }
    if(name=="Front camera bezel"){
        auto frame=datum();
        for(double side:{-1.,1.})for(double h:{26.9,41.1}){
            auto f=frame;
            f.origin=frame.at({side*15.,h},0.);
            f.u=frame.u*side;f.v=frame.normal;f.normal=frame.v;
            Poly snap{{-.6,1.45},{.79,1.45},{.79,3.06},{3.2,3.22},
                      {3.2,3.8},{.76,5.87},{-.6,5.87}};
            out.push_back({f,std::move(snap),-2.28,2.28});
        }
    }
    return out;
}
Solid mould(const std::string& name,Solid host){
    if(name=="Sensor cover")host=host-Solid::Hull(cameraRelief());
    auto details=hooks(name);
    if(details.empty())return host;
    std::vector<Solid> press{host};
    for(const auto& r:details)press.push_back(prism(r.loop,r.start,r.end-r.start).Transform(r.frame.matrix()));
    return unite(press);
}
openings::Plane datum(){return {{17.6,0.,674.},{1.,0.,-.092}};}
void slots(const std::string& part,std::vector<openings::Slot>& list){
    windows(part,list);
    if(part=="SmartZone face")list.push_back({datum(),recess(72.,56.,8.8),-12.,18.});
    if(part=="Shield cassette"){
        for(const auto& s:clips())if(std::string_view(s.part)!="Sensor cover")
            list.push_back({s.seat,throat(s),-10.,120.});
        list.push_back({datum(),recess(74.,56.,8.8),-8.,45.});
        // Clear the vent all the way through the carrier. The tapered
        // outer ends of the long opening rise with the lower rail.
        // Two central bays are closed behind the grille vanes.
        for(double hand:{-1.,1.}){
            Poly cut{{hand*35.45,576.22}};
            for(int j=0;j<=12;j++)cut.emplace_back(hand*(284.+8.*j),576.22+27.4*sqr(j/12.));
            cut.emplace_back(hand*380.,608.);
            cut.emplace_back(hand*35.45,608.);
            if(hand<0.)std::reverse(cut.begin(),cut.end());
            list.push_back({{{34.,0.,0.},{1.,0.,0.}},std::move(cut),-32.,45.});
        }
    }
}
std::vector<Plate> components(){
    std::vector<Plate> out;
    auto add=[&](std::string name,Mat mat,Poly outer,double lo,double hi,
                 std::vector<Poly> holes={}){
        out.push_back({name,mat,std::move(outer),lo,hi,std::move(holes)});
    };
    add("Sensor seal",Seal,recess(71.46,55.45,8.35),.24,4.9,{recess(70.05,54.05,7.1)});
    add("Sensor cover",Paint,recess(69.64,53.63,6.65),-.78,2.55,{camera()});
    add("Front camera bezel",Black,rect(-16.,21.5,16.,46.5,2.8,4),.34,4.8,
        {port(11.0,0.,cameraHeight)});
    add("Pilot optic ring",Graphite,port(10.55,0.,cameraHeight),-1.82,8.81,
        {port(8.3,0.,cameraHeight)});
    add("Pilot optic",Sensor,port(7.93,0.,cameraHeight),1.35,9.53);
    // Camera, offset radar and small service opening occur in the
    // same recessed tray. The painted cover lifts out as one part.
    std::vector<Poly> openings{receiver(),auxiliary(),port(11.23,0.,cameraHeight)};
    for(auto p:anchors)openings.push_back(port(2.36,p.x,p.y));
    for(const auto& s:clips())if(std::string_view(s.part)=="Sensor cover"){
        V c=s.seat.origin-datum().origin;
        openings.push_back(throat(s,dot(c,datum().u),dot(c,datum().v)));
    }
    add("Sensor tray",Sill,recess(83.,61.,9.),6.4,9.4,openings);
    add("Front camera case",Black,rect(-16.5,17.8,16.5,50.2,3.8),10.3,37.2);
    add("Front radar face",Graphite,rect(-22.,-47.,54.,12.,5.5),8.1,10.6);
    add("Front radar case",Black,rect(-25.,-50.,57.,15.,6.),11.,42.);
    add("Front radar socket",Black,rect(-53.,-28.,-25.6,1.,2.4),18.,37.,
        {rect(-50.,-25.,-31.,-2.,2.)});
    add("Front camera socket",Seal,rect(17.3,24.,41.2,42.,2.9),15.,30.,
        {rect(22.,28.,38.,38.,1.5)});
    std::vector<Poly> slots{rect(-16.,23.,16.,50.,3.),rect(-31.,-32.,-4.,8.,4.),
         rect(8.,-32.,37.,8.,4.),rect(-54.,-17.,-40.,5.,3.)};
    for(auto p:anchors)slots.push_back(port(2.9,p.x,p.y));
    add("Module retainer",Graphite,roundCorners({{-69.,-53.},{72.,-53.},{72.,-37.},
        {66.,-33.},{66.,44.},{50.,44.},{48.,19.},{24.,19.},{24.,54.},{-24.,54.},
        {-24.,20.},{-46.,20.},{-46.,44.},{-65.,44.},{-65.,29.},{-61.,24.},
        {-61.,-32.},{-69.,-37.}},3.8,4),45.,49.,slots);
    return out;
}
void add(Model& m){
    auto frame=datum();
    auto add=[&](std::string name,Mat mat,Solid part){
        m.add("SmartZone",name,mat,mould(name,part.Transform(frame.matrix())),Print::Skip,basis);
    };
    for(const auto& plate:components()){
        auto shape=prism(plate.outline,plate.front,plate.back-plate.front);
        std::vector<Solid> cuts;
        for(const auto& inner:plate.ports)
            cuts.push_back(prism(inner,plate.front-1.,plate.back-plate.front+2.));
        if(!cuts.empty())shape=shape-unite(cuts);
        add(plate.name,plate.finish,shape);
    }
    for(const auto& item:hardware()){
        auto part=revolved(item.profile,item.drive?40:64).Rotate(90.);
        if(item.drive)part=part-prism(bit(),item.drive,4.);
        m.add("SmartZone",item.name,item.finish,part.Transform(item.axis.matrix()),Print::Skip,basis);
    }
}
Poly bit(){
    Poly drive;
    for(int j=0;j<48;++j)drive.push_back(polar(1.85+.31*std::cos(pi*j/4.),pi*j/24.));
    return drive;
}
std::vector<Turning> hardware(){
    std::vector<Turning> out;
    auto axis=[](P p){
        auto f=datum();f.origin=f.at(p,0.);return f;
    };
    out.push_back({"Front camera lens",Lamp,axis({0.,cameraHeight}),
        {{0.,-3.25},{2.8,-3.04},{5.7,-2.39},{7.59,-1.72},{7.7,-.88},{7.7,.8},{0.,.8}}});
    for(auto p:anchors){
        std::string label=(p.y>0?std::string(" upper"):" lower")+(p.x>0?" R":" L");
        out.push_back({"Sensor carrier boss"+label,Black,axis(p),{{2.37,9.9},{5.65,9.9},
            {5.65,12.},{4.85,14.},{4.85,44.5},{2.37,44.5}}});
        out.push_back({"Sensor carrier screw"+label,Graphite,axis(p),{{0.,7.2},{1.86,7.2},
            {2.07,9.1},{2.07,49.35},{5.25,49.35},{5.25,50.7},{4.12,52.5},{0.,52.5}},50.2});
    }
    screws(out);
    return out;
}
} // namespace p2::smart
