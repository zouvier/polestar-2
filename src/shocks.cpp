#include "p2/shocks.hpp"
#include "liner_flap.hpp"
#include "p2/surface.hpp"
#include <cmath>
#include <stdexcept>

namespace p2::shock {
using profile::Recipe;
using profile::axis;

manifold::mat3x4 frame(bool front){
    auto up=housing::direction(front);
    V aft=normalize(V{up.z,0.,-up.x});
    return {aft,cross(up,aft),up,housing::origin(front)};
}
V point(V p){
    auto t=frame(false);
    return t[3]+t[0]*p.x+t[1]*p.y+t[2]*p.z;
}
namespace {
using Parts=std::vector<Unit>;
void hexa(Recipe& r,P o,double radius,double lo,double hi){
    Poly p;
    for(int i=0;i<6;i++)p.push_back(o+polar(radius,pi*i/3.));
    r.extrude(p,lo,hi);
}
void lower(Parts& parts){
    // Open eye, isolator and sleeve are separate. The flange at each
    // end of the sleeve is kept outside the sides of the isolator.
    Unit body{"Damper extension",Gold,{},{}};
    body.axial.turn({{0.,19.6},{17.,19.6},{18.6,22.},{19.9,26.},
                     {20.3,34.},{20.3,249.},{21.4,250.},{21.4,254.},
                     {19.8,256.},{0.,256.}},96);
    body.transverse.turn({{0.,-18.},{23.2,-18.},{25.5,-17.},{27.,-13.},{27.,13.},
                          {25.5,17.},{23.2,18.},{0.,18.}},96);
    body.transverse.bore(axis(18.6,-25.,25.),{0.,0.},96);
    parts.push_back(body);
    Unit rubber{"Damper eye bush",Seal,{},{}};
    rubber.transverse.turn({{10.9,-19.},{14.1,-19.},{17.5,-17.8},{17.94,-16.6},{17.94,16.6},
          {17.5,17.8},{14.1,19.},{10.9,19.}},80);
    parts.push_back(rubber);
    Unit sleeve{"Damper eye sleeve",Chrome,{},{}};
    sleeve.transverse.turn({{6.45,-22.},{9.5,-22.},{10.12,-21.},{10.12,21.},{9.5,22.},
                   {6.45,22.},{5.98,21.},{5.98,-21.}},80);
    parts.push_back(sleeve);
    auto turn=[&](std::string n,Mat c,Poly profile){
        Unit u{n,c,{},{}};
        u.axial.turn(std::move(profile),96);
        parts.push_back(std::move(u));
    };
    turn("Damper label",Sill,{{20.96,61.},{21.45,61.},{21.45,89.},{20.96,89.}});
    turn("Damper rod",Chrome,{{0.,257.},{10.1,257.},{10.1,422.},{8.1,426.},{0.,426.}});
    turn("Damper body",Black,{{23.4,217.},{26.7,217.},{28.4,221.},{28.4,228.},
        {27.6,231.},{28.1,235.},{28.1,354.},{29.6,360.},{29.6,370.},{28.2,376.},
        {27.,379.},{27.2,383.},{29.4,385.},{29.6,389.},{27.1,392.},
        {26.6,397.},{27.2,401.},{30.1,403.},{30.1,407.},{27.8,409.},
        {26.1,412.},{26.1,416.},{22.6,416.},{22.6,235.},{23.4,228.}});
    turn("Damper stop",Seal,{{10.97,370.},{16.2,370.},{18.1,375.},{18.1,392.},{17.1,395.},
        {19.,400.},{19.,408.},{16.1,413.},{16.1,417.},{10.97,417.}});
}
void mounting(Parts& parts){
    // Two unequal ears around the turned core, with a perforated
    // crown. Only the outline and general stack are photograph based.
    Unit cast{"Upper shock bracket",Alloy,{},{}};
    cast.axial.turn({{11.6,418.},{26.,418.},{29.4,421.},{32.7,436.},
                  {33.1,454.},{32.7,466.},{31.4,469.},{29.8,470.7},
                  {14.8,470.7},{13.1,468.8},{13.1,451.},{11.6,449.}},128);
    for(int i=0;i<12;++i){
        // The axis of the machining profile is Y before placing it.
        auto p=polar(21.6,(i+.5)*pi/6.);
        cast.axial.bore({{0.,458.},{3.8,458.},{4.45,459.},{4.74,469.6},
                   {5.,470.5},{5.,473.},{0.,473.}},p,28);
    }
    auto& r=cast.transverse;
    Poly plate{{-81.,420.},{-78.,434.},{-62.,442.},{-23.,449.},
         {8.,462.},{38.,473.},{62.,482.},{72.,482.},{80.,478.},
         {84.,468.},{83.,447.},{63.,436.},{33.,428.},{10.,422.},
         {-22.,414.},{-57.,400.},{-70.,399.},{-79.,405.}};
    r.extrude(roundCorners(plate,7.5,4),-37.5,-28.3);
    // Struts rise over the outboard shoulder as in the right side
    // view in the MY24 suspension film. Recesses behind are open.
    r.extrude(roundCorners({{-13.,447.},{-54.,437.},{-72.,429.},{-70.,419.},
                {-48.,420.},{-25.,421.},{-9.,424.}},4.),-32.,20.);
    r.extrude(roundCorners({{13.,451.},{25.,454.},{42.,467.},{57.,470.},
               {62.,467.},{58.,453.},{39.,443.},{20.,427.},{13.,427.}},4.),-33.,22.);
    r.extrude(roundCorners({{-32.,433.},{-45.,435.},{-48.,442.},{-22.,453.},
                 {-7.,461.},{18.,462.},{35.,462.},{24.,449.},{4.,446.}},5.),-35.5,-19.);
    for(auto pin:Poly{{69.,466.},{-66.,414.}})
        r.bore({{0.,-41.},{6.3,-41.},{6.3,-37.},{5.82,-36.},{5.82,-30.},
                {6.2,-28.93},{11.9,-28.93},{11.9,24.5},{0.,24.5}},pin,48);
    parts.push_back(cast);
    Unit shaft{"Damper adjuster spindle",Chrome,{},{}};
    shaft.axial.turn({{0.,427.},{7.5,427.},{7.5,457.},{9.1,458.},{9.1,470.},
          {8.2,472.},{5.9,472.},{5.9,476.},{0.,476.}},64);
    parts.push_back(shaft);
    Unit knob{"Damper adjuster",Gold,{},{}};
    knob.axial.turn({{0.,476.8},{8.6,476.8},{9.7,478.},{9.7,481.},
           {9.42,482.},{9.42,489.6},{9.7,490.3},{9.7,491.},{9.,491.7},
           {0.,491.7}},120);
    for(int i=0;i<42;i++)knob.axial.bore(axis(.47,482.3,489.3),polar(9.55,pi*i/21.),12);
    parts.push_back(knob);
    Unit cover{"Damper protective cap",Seal,{},{}};
    cover.axial.turn({{33.88,468.85},{35.43,468.85},{35.43,470.31},{33.7,473.},
        {28.4,475.},{19.4,477.},{14.3,478.},{12.1,481.},{12.1,492.},
        {11.4,494.},{0.,494.},{0.,492.64},{10.65,492.64},{10.65,480.},
        {12.3,476.8},{17.2,475.},{26.7,472.9},{31.84,471.9},
        {33.88,470.16}},96);
    parts.push_back(cover);
    for(bool trailing:{true,false}){
        auto pin=trailing?P{69.,466.}:P{-66.,414.};
        Unit screw{std::string("Damper ")+(trailing?"aft":"forward")+" screw",Chrome,{},{}};
        screw.transverse.add.push_back({profile::Feature::Turning,
            {{0.,-50.},{3.75,-50.},{4.63,-49.3},{4.63,-27.25},{9.5,-27.25},
              {10.5,-26.5},{10.5,-24.6},{9.5,-24.},{0.,-24.}},pin,0,0,48});
        hexa(screw.transverse,pin,8.3,-25.,-17.7);
        parts.push_back(screw);
        Unit bush{std::string("Damper ")+(trailing?"aft":"forward")+" ferrule",Graphite,{},{}};
        bush.transverse.add.push_back({profile::Feature::Turning,
             {{5.35,-51.6},{7.5,-51.6},{8.1,-50.8},{8.1,-45.7},{10.4,-45.7},
              {10.4,-43.2},{5.35,-43.2}},pin,0,0,56});
        parts.push_back(std::move(bush));
    }
}
} // namespace
// The upper tie follows the two ears. It stands behind the boot, then
// turns in towards the longitudinal web. The two fastener holes pass
// through the metal in the same frame as the removable damper.
BodyPanel seat(){
    struct Row{double x,h0,h1,y0,y1;};
    Patch p{"Rear damper tower R",{},false};
    Patch q{p.name+" back",{},false};
    for(const auto& s:std::vector<Row>{
            {-109.,345.,423.,-69.,-57.},{-106.,338.,431.,-69.,-54.},
            {-96.,331.,439.,-70.,-52.},{-88.,328.,442.,-70.,-49.},
            {-81.,328.,445.,-70.,-44.},{-72.,328.,448.,-70.,-42.},
            {-60.,331.,445.,-70.,-40.},{-52.,339.,444.,-69.,-39.},
            {-48.,359.,446.,-68.,-38.8},{-42.,374.,446.,-63.,-38.8},
            {-36.,384.,459.,-61.,-38.9},{-32.,389.,490.,-59.,-39.},
            {-22.,394.,498.,-54.,-34.},{-12.,396.,503.,-49.,-31.},
            {8.,399.,509.,-49.,-31.},{26.,405.,515.,-46.,-32.},
            {37.,427.,518.,-40.,-32.},{47.,439.,518.,-41.,-33.},
            {56.,441.,518.,-41.,-34.},{69.,441.,518.,-40.,-34.},
            {80.,436.,517.,-39.,-33.},{87.,425.,515.,-39.,-33.},
            {97.,417.,510.,-40.,-32.},{102.,406.,507.,-41.,-31.},
            {110.,402.,497.,-42.,-29.},{116.,397.,488.,-43.,-28.},
            {119.,395.,482.,-43.,-28.}}){
        auto& a=p.poles.emplace_back();auto& b=q.poles.emplace_back();
        for(double t:{0.,.025,.062,.124,.18,.239,.30,.358,.423,.478,.504,.588,.613,.677,
                 .71,.758,.799,.816,.854,.881,.914,.937,.956,.97,.992,1.}){
            double z=mix(s.h0,s.h1,t);
            double y=-39.05+(s.y0+39.05)*ease(1.-t/.363)+(s.y1+39.05)*ease((t-.702)/.298);
            y-=4.3*ease((std::abs(s.x)-83.)/23.)*ease((t-.12)/.18)*ease((.86-t)/.16);
            y-=4.8*ease((s.x+41.)/23.)*ease((49.-s.x)/28.)*ease((t-.29)/.11)*ease((.854-t)/.16);
            a.push_back(point({s.x,y,z}));b.push_back(point({s.x,y-2.8,z}));
        }
    }
    return {p.name,closeSheet(p,q)};
}

// Cabin-facing backup pressing. Its lower flange follows the inner
// crown. The high edge laps the web inside the trim. Leave both
// threaded locations covered and separate from the removable hardware.
BodyPanel returnWall(){
    struct Row {double x,h0,y0,h1,y1;};
    Patch p{"Rear tower backing R",{},false};
    for(auto r:std::vector<Row>{{-129.,465.,-59.,517.,-12.},{-126.,456.,-59.,526.,-10.},
            {-110.,448.,-61.,533.,-9.},{-98.,447.,-62.,537.,-12.},
            {-73.,446.,-63.,542.,-16.},{-43.,443.,-63.,547.,-19.},
            {-20.,439.,-64.,553.,-22.},{-6.,430.,-66.,557.,-25.},
            {14.,423.,-67.,561.,-27.},{34.,412.,-68.,559.,-30.},
            {47.,404.,-69.,556.,-32.},{61.,397.,-69.,554.,-34.},
            {74.,389.,-70.,551.,-33.},{93.,375.,-71.,546.,-31.},
            {123.,356.,-72.,533.,-28.},{133.,352.,-72.,519.,-28.},
            {145.,351.,-72.,504.,-29.},{149.,355.,-72.,487.,-30.},
            {151.,364.,-72.,471.,-35.}}){
        auto& row=p.poles.emplace_back();
        for(double t:{0.,.026,.06,.094,.124,.16,.208,.285,.326,.37,.474,.515,.572,
              .634,.687,.753,.797,.85,.9,.938,.973,1.}){
            double x=r.x,z=mix(r.h0,r.h1,t);
            double y=mix(r.y0,-56.,ease((t-.06)/.28));
            y=mix(y,r.y1,ease((t-.60)/.38));
            double corner=ease((x-15.)/55.)*ease((148.-x)/54.);
            y-=5.6*corner*ease((t-.2)/.2)*ease((.84-t)/.26);
            y-=3.6*ease(1.-std::abs(x+.24*(z-450.)-13.)/26.)*ease(t/.28)*ease((1.-t)/.31);
            row.push_back(point({x,y,z}));
        }
    }
    return {p.name,closeSheet(p,-1.74*frame(false)[1])};
}
std::vector<Unit> rear(){
    Parts components;
    lower(components);mounting(components);
    return components;
}
void add(Model& m){addUnits(m,false);}
void addUnits(Model& m,bool isFront){
    for(auto& p:isFront?front():rear()){
        Solid body;
        try{
            if(!p.axial.add.empty())body=profile::mesh(p.axial).Rotate(90.);
            if(!p.transverse.add.empty()){
                auto b=profile::collect(p.transverse.add);
                body=body.IsEmpty()?b:body+b;
            }
            if(!p.transverse.cut.empty())body=body-profile::collect(p.transverse.cut);
        }catch(const std::exception& e){
            throw std::runtime_error(p.label+" profile failed. "+e.what());
        }
        m.both(p.sheet?"Wheel wells":"Suspension",std::string(isFront?"Front ":"Rear ")+p.label,p.finish,
               body.Transform(frame(isFront)),Print::Skip,
               isFront?"Front Performance strut study. US MY24 film, parts drawings and 107 mm service bearing reference. Interfaces and positions unverified":
               "Rear damper study. Appearance from US MY24 film and loose parts. Angles, ears, sizes and position unverified");
    }
}

namespace {
struct Position{P hole;double tip,washer,start,end;};
const Position locations[]{
    {{3513.,595.},546.3,568.7,555.8,561.1},
    {{3805.,566.},554.,582.8,564.9,570.7}};
}
void passages(const std::string& name,std::vector<openings::Hole>& holes){
    if(name!="Rear liner L"&&name!="Rear liner R"&&!name.starts_with("Rear liner access flap "))return;
    double s=name.ends_with(" R")?1.:-1.;
    for(auto f:locations)
        holes.push_back({{f.hole.x,(f.washer-12.)*s,f.hole.y},{0.,s,0.},3.57,28.,48});
}
std::vector<Stud> clips(){
    std::vector<Stud> studs,seats;
    for(auto s:locations){
        bool forward=s.hole.x<3550.;
        std::string label=forward?"Rear liner forward ":"Rear liner aft ";
        auto f=s.washer;
        Stud screw{label+"flap screw",Brake,s.hole,{}};
        screw.form.turn({{0.,s.tip},{2.,s.tip},{2.7,s.tip+2.},{2.7,f-.65},{3.1,f},
                     {8.3,f},{8.7,f+.55},{8.7,f+1.83},{8.2,f+2.2},
                     {6.6,f+2.2},{6.6,f+3.9},{6.3,f+4.3},{5.9,f+4.6},{0.,f+4.6}},80);
        Poly socket;
        for(int i=0;i<12;i++)socket.push_back(polar(i%2?2.04:3.04,i*pi/6.));
        screw.form.cut.push_back({profile::Feature::Extrusion,roundCorners(socket,.46,3),{},f+1.86,f+6.});
        studs.push_back(screw);
        Stud isolator{label+"flap spacer",Seal,s.hole,{}};
        double a=s.start,b=s.end;
        isolator.form.turn({{3.47,a},{6.8,a},{7.35,a+.4},{7.35,a+1.57},
              {6.35,a+1.87},{6.35,b-1.87},{7.35,b-1.57},{7.35,b-.4},
              {6.8,b},{3.47,b}},64);
        flap::seats(isolator,seats,label,f,a,b,forward);
        studs.push_back(isolator);
    }
    studs.insert(studs.end(),seats.begin(),seats.end());
    return studs;
}
void addClips(Model& m){
    for(const auto& fastener:clips()){
        auto shape=profile::mesh(fastener.form).Translate({fastener.hole.x,0.,fastener.hole.y});
        m.both("Wheel wells",fastener.name,fastener.finish,shape,Print::Skip,
            fastener.name.ends_with("screw")?
            "Liner flap retainer study. No measured holes, thread or retention specification":
            "Estimated liner flap support. Smooth passages and spaced pads. No verified fit or retention");
    }
}

} // namespace p2::shock
