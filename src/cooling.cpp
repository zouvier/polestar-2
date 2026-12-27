#include "p2/cooling.hpp"
#include "p2/surface.hpp"
#include <cmath>
#include <stdexcept>

namespace p2::cooling {
namespace {
// Two nominal stations from loose 31686169 shrouds and the 2024
// donor's motor/impeller. Single-core reference, no fluid paths.
constexpr double center=169.,height=423.;
// Retain the existing shroud datum. The fan listing covers the complete
// unit only. The four joints below are a packaging estimate in vehicle mm.
constexpr double tabY=360.,tabFront=292.,tabBack=302.;
struct Tab {double rise;const char* level;};
constexpr Tab tabs[]={{-118.,"lower"},{121.,"upper"}};
using Solids=std::vector<Solid>;
Solid face(Poly p,double a,double b,double roll){
    return roundedPlate(p,a,b,roll).Rotate(90.,0.,90.);
}
Solid bore(double r,double lo,double hi,P at=P(0.),int n=64){
    return Solid::Cylinder(hi-lo,r,r,{n}).Rotate(0,90.,0).Translate({lo,at.x,at.y});
}
Solid turn(Poly section,int segments=120){
    return revolved(section,segments).Rotate(0,0,-90.);
}
// Only 4 mm separate each bore axis from the outside of the rail.
// Carry a full wall around the blind receiver, over the rolled edge,
// then taper it back into the rail ahead of the pocket floor. Two webs
// spread the seat vertically without reaching the back of the tab.
Solid tabSeats(Solid frame){
    auto boss=turn({{0.,271.},{3.35,271.},{6.45,274.1},{6.85,275.1},
                    {6.85,287.3},{6.65,289.3},{6.65,tabFront-.35},
                    {6.3,tabFront},{0.,tabFront}},60);
    auto web=sectionPrism(roundCorners({{283.,5.4},{290.65,5.4},{290.65,7.},
                                      {287.2,13.},{283.,13.}},.65),-1.2,1.2);
    boss=unite({boss,web,web.Mirror({0.,0.,1.})});
    auto pocket=turn({{0.,277.5},{2.85,277.5},{3.25,277.9},{3.25,tabFront-.55},
                      {3.8,tabFront},{3.8,tabFront+1.},{0.,tabFront+1.}},60);
    Solids rails{frame},holes;
    for(double side:{-1.,1.})for(auto tab:tabs){
        V offset{0.,side*tabY,height+tab.rise};
        rails.push_back(boss.Translate(offset));
        holes.push_back(pocket.Translate(offset));
    }
    return unite(rails)-unite(holes);
}
// The flange and the seat bear on opposite flats of the 10 mm tab.
// The smooth stem reaches 12 mm into the boss and clears its blind end.
// Neither the hex recess nor the shank implies a fastener specification.
Solid tabScrew(){
    return turn({{0.,-22.},{2.4,-22.},{3.,-21.4},{3.,-.4},{3.4,0.},
                 {6.3,0.},{6.55,.25},{6.55,1.35},{6.1,1.8},{5.25,1.8},
                 {4.95,2.1},{4.95,5.3},{4.35,5.9},{0.,5.9}},60)
           -bore(2.65,2.7,7.,{},6);
}
Solid fan(){
    // The two rotors have the same handedness. Blades carry their own
    // radial sweep, changing pitch and shallow camber between hub and band.
    auto root=turn({{0,302.},{58.,302.},{64.,303.},{67.3,306.},
                      {68.7,312.},{68.7,341.},{65.,341.},{64.6,308.},{0.,306.}});
    Solids parts{root,turn({{150.,302.},{155.,302.},{157.,304.},{157.,341.},
                              {154.,342.},{152.,341.},{152.,308.},{150.,306.}})};
    for(int i=0;i<4;i++){
        auto at=polar(31.5,deg*(12.+90.*i));
        parts[0]=parts[0]-bore(5.6,300.,309.,at,24);
    }
    const double count=9.;
    for(int i=0;i<int(count);i++){
        Patch p{"Impeller blade",{},false};
        for(double t:{0.,.04,.13,.27,.43,.56,.72,.84,.94,1.}){
            auto& row=p.poles.emplace_back();
            for(int j=0;j<=9;++j){
                double u=greville(j,10);
                double radius=mix(66.65,154.06,t);
                double sweep=11.2+6.7*std::sin(pi*t)-20.2*t*t;
                double pitch=(u-.5)*mix(23.,17.,t);
                double theta=deg*(sweep+pitch)+2.*pi*i/count;
                double x=mix(310.,304.9,t)+u*mix(28.,30.,t)+4.8*std::sin(pi*u);
                auto at=polar(radius,theta);
                row.emplace_back(x,at.x,at.y);
            }
        }
        parts.push_back(sampleBand(closeSheet(p,{2.28,0.,0.}),2,2));
    }
    auto solid=unite(parts);
    if(solid.Decompose().size()!=1)throw std::runtime_error("Separated radiator fan blade");
    return solid;
}
// The rotating four-screw flange is distinct from the three stationary
// ears on the back of the motor. Angles and offsets follow the photos.
P stud(int j){return polar(82.5,(100.+120.*j)*deg);}
Solid spider(){
    // Moulded twin shroud. Hub webs belong to the stationary support,
    // clear of the impeller's rear face.
    auto frame=face(rect(-352.,-178.,352.,178.,12.),291.,297.,1.8)
            -bore(160.,287.,299.,{-center,0.},128)-bore(160.,287.,299.,{center,0.},128);
    Solids parts{frame};
    for(double side:{-1.,1.}){
        V delta{0.,side*center,0.};
        parts.push_back(turn({{160.65,295.},{167.,295.},{167.,344.},{168.,346.},
                {168.,350.},{161.,350.},{161.,347.},{162.6,346.},{162.6,299.}}).Translate(delta));
        parts.push_back(turn({{73.,348.},{78.,348.},{78.,358.},{76.,360.},{73.,360.}}).Translate(delta));
        for(int i=0;i<8;i++){
            double theta=deg*(39.+45.*i);
            auto a=polar(74.,theta),b=polar(165.,theta+.136);
            auto normal=normalize(P{a.y-b.y,b.x-a.x});
            parts.push_back(prism({a+normal*3.15,b+normal*2.35,b-normal*2.35,a-normal*3.15},
                       345.1,9.6).Rotate(90.,0.,90.).Translate(delta));
        }
        for(int j=0;j<3;++j){
            const P c=stud(j);
            parts.push_back(bore(10.7,348.,359.7,c,52).Translate(delta));
        }
        for(auto tab:tabs){
            auto h=tab.rise;
            auto pad=face(rect(348,h-15.,369.,h+15.,3.),tabFront,tabBack,2.1)
                    -bore(3.95,288.,310.,{tabY,h},28);
            parts.push_back(side>0?pad:mirror(pad));
        }
    }
    for(int i=-2;i<=2;i++){
        double z=i*29.;
        parts.push_back(box({312.,0.,z},{34.,4.25,19.}));
    }
    auto joined=unite(parts);
    for(double side:{-1.,1.})for(int i=0;i<3;i++)
        joined=joined-bore(3.65,342.,362.,stud(i)+P{side*center,0.},40);
    if(joined.Decompose().size()!=1)throw std::runtime_error("Fan shell has loose features");
    return joined.Translate({0,0,height});
}
void fans(Model& m){
    constexpr auto evidence="Twin shroud and 2024 motor photos. Blade profile, support and installation unmeasured";
    auto rotor=fan();
    m.add("Cooling","Twin fan shroud",Seal,spider(),Print::Skip,evidence);
    for(double side:{-1.,1.}){
        const V offset{0.,side*center,height};
        auto part=[&](std::string key,Mat color,Solid s){
            m.add("Cooling",key+(side<0?" L":" R"),color,s.Translate(offset),Print::Skip,evidence);
        };
        part("Cooling fan",WheelWell,rotor);
        auto motor=turn({{0.,308.},{52.,308.},{58.,312.},{60.,318.},{60.,345.},{66.,350.},
                        {66.,361.},{61.,365.},{47.,368.},{0.,368.}});
        Solids fins{motor};
        for(int i=0;i<23;i++){
            double a=pi*2*i/23.;
            fins.push_back(box({356.,62.,0.},{11.,17.,2.7}).Rotate(a/deg,0,0));
        }
        auto spindle=turn({{0.,308.6},{41.,308.6},{44.,309.6},
            {44.,313.},{41.,314.},{9.5,314.},{9.5,328.},{0.,328.}});
        for(int i=0;i<4;i++){
            auto p=polar(31.5,deg*(12.+90.*i));
            spindle=spindle-bore(5.1,306.,316.,p,40);
            auto screw=turn({{0.,297.8},{6.7,297.8},{7.6,299.},
                  {7.6,301.37},{4.38,301.37},{4.38,313.2},{3.12,314.5},{0.,314.5}})
                  -bore(3.67,296.,299.97,{},6);
            part("Fan rotor screw "+std::to_string(i+1),Graphite,screw.Translate({0.,p.x,p.y}));
        }
        part("Fan spindle",Brake,spindle);
        for(int i=0;i<3;i++){
            auto p=stud(i),base=normalize(p);
            P u{-base.y,base.x};
            fins.push_back(face({p-base*24.-u*15.,p-u*9.6,p+u*9.6,p-base*24.+u*15.},361.,368.3,1.25));
            fins.push_back(bore(9.58,361.2,368.,p,54));
            auto screw=turn({{0.,343.3},{2.41,343.3},{2.9,344.2},{2.9,369.},
                  {5.91,369.},{5.91,370.},{5.35,370.9},{5.35,373.},{0.,373.}})
                 -bore(2.8,370.,374.,{},6);
            part("Fan ear screw "+std::to_string(i+1),Graphite,screw.Translate({0.,p.x,p.y}));
        }
        motor=unite(fins)-bore(46.2,304.,315.7,{},93)-bore(10.34,313.,330.,{},60);
        for(int i=0;i<3;i++)motor=motor-bore(3.63,359.,370.,stud(i),44);
        part("Fan drive",Alloy,motor);
        auto lid=face(roundCorners({{-57.,-25.},{-56.,18.},{-40.,44.},{-21.,47.},{-9.,56.},
                  {34.,52.},{49.,35.},{56.,3.},{46.,-21.},{23.,-45.},{-21.,-52.},{-50.,-39.}},9.),
                    369.,380.,3.);
        Solids ribs{lid};
        for(double y:{-21.,14.,19.})ribs.push_back(ovalBox({380.,y,2.},{4.1,2.9,76.},1.2));
        ribs.push_back(face(rect(-21.,-57.,22.,-21.,2.5),374.,387.,1.5));
        part("Fan controller",Graphite,unite(ribs));
        // The loose plug has two wide openings, a narrow central way
        // and a key. Exterior and contact faces only. No pinout implied.
        auto collar=face(rect(87.,99.,125.,133.,14.),366.,398.,3.1)
                    +face(rect(96.,120.,116.,138.,5.),369.,392.,2.);
        collar=collar-face(rect(89.9,101.8,122.1,130.1,11.),380.,402.,1.);
        collar=collar-face(rect(101.,126.,111.,137.,2.),388.,401.,1.);
        part("Fan connector",Black,collar);
        auto insert=face(rect(90.8,102.5,121.2,129.3,10.6),380.9,396.9,2.);
        for(double s:{-1.,1.}){
            const double y=106.+s*8.1;
            insert=insert-face(rect(y-3.9,109.,y+3.9,122.,1.),383.,400.,.43);
            part(s<0.?"Fan terminal A":"Fan terminal B",Alloy,
                 face(rect(y-1.,110.4,y+1.,120.8,.7),383.6,394.,.48));
        }
        insert=insert-face(rect(102.9,121.,109.1,133.,1.2),383.,400.,.68)
                     -face(rect(102.8,104.,109.2,110.8,.9),383.,400.,.5);
        part("Fan connector insert",Paint,insert);
        part("Fan terminal C",Chrome,face(rect(105.36,105.6,106.64,109.5,.41),384.,394.,.4));
        part("Fan lead",Seal,tube(openSpline(Loop{{385.,25.9,-37.},{389.,40.,-33.},{395.,73.,-18.},
                  {389.,96.,24.},{380.,102.,79.},{380.,105.,97.7}},5),3.57,12));
    }
}
} // namespace
BodyPanel matrix(){
    // Nominal 680 x 341 x 16 Nissens 607463 core envelope. Other
    // catalogues quote 340 or 343 mm. The grouped rows are symbolic.
    Patch front{"Front Heat exchanger core",{},false},aft{"Back",{},false};
    for(double y:{-340.,-336.,-330.,-324.,-185.,0.,185.,324.,330.,336.,340.}){
        auto& a=front.poles.emplace_back();
        auto& b=aft.poles.emplace_back();
        auto station=[&](double t,double r){
            double z=height-170.5+341.*t;
            double h=r*ease((338.-std::abs(y))/9.);
            a.emplace_back(263.+h,y,z);
            b.emplace_back(279.-h,y,z);
        };
        for(int i=0;i<42;i++)for(auto s:Poly{{0.,0.},{.13,0.},{.23,1.55},{.77,1.55},{.87,0.}})
            station((i+s.x)/42.,s.y);
        station(1.,0.);
    }
    return {front.name,closeSheet(front,aft)};
}
BodyPanel transition(){
    // The grille narrows into a separate inlet tunnel below the beam.
    // All perimeter stations are common to the two rolled edges.
    std::string name="Radiator inlet chute";
    auto section=[&](double t,bool inside){
        double half=mix(495.,336.,t)-(inside?3.:0.);
        double low=mix(309.,271.,t)+(inside?3.:0.);
        double high=mix(386.,412.,t)-(inside?3.:0.);
        Loop out;
        for(auto q:rect(-half,low,half,high,inside?9.:12.,12))
            out.emplace_back(mix(155.+.05*std::abs(q.x),240.,t),q.x,q.y);
        return out;
    };
    Loop a=section(0.,false),b=section(1.,false),c=section(1.,true),d=section(0.,true);
    auto between=[](const Loop& l,const Loop& r){
        Bands s;
        for(double t:{0.,.22,.78,1.}){
            auto& row=s.emplace_back();
            for(size_t i=0;i<l.size();i++)row.push_back(l[i]+(r[i]-l[i])*t);
        }
        return s;
    };
    return {name,rolledBand(name,{between(a,b),between(b,c),between(c,d),between(d,a)})};
}
void add(Model& m){
    auto core=matrix(),chute=transition();
    m.add("Cooling",core.name,Graphite,sampleBand(core.faces,2,2),Print::Skip,
        "Nissens 607463 envelope. MY24 Performance application and installation unconfirmed");
    m.add("Cooling",chute.name,Seal,adaptiveBand(chute.faces,.07),Print::Skip,
        "Assumed transition behind the separate lower intake. Airflow and fasteners unknown");
    auto frame=face(rect(-364.,242.,364.,604.,12.),242.,288.,5.)
                -prism(rect(-341.9,251.,341.9,595.,4.),239.,54.).Rotate(90.,0.,90.);
    m.add("Cooling","Front Heat exchanger frame",WheelWell,tabSeats(frame),Print::Skip,
          "Upper and lower tank references. Single-core study with estimated blind fan tab seats");
    fans(m);
    auto screw=tabScrew();
    for(auto tab:tabs)
        m.both("Cooling",std::string("Fan tab screw ")+tab.level,Graphite,
               screw.Translate({tabBack,tabY,height+tab.rise}),Print::Skip,
               "Estimated shroud fastening. Smooth receiver and stem. Thread, retention and fit unverified");
}
} // namespace p2::cooling
