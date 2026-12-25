#include "p2/headlining.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>

namespace p2::overhead {
namespace {
constexpr auto estimated="Inferred cabin lining, offset and edge positions. No measured hardware or service clearances";
// Corresponding corner stations give a formed panel with a real
// centre opening. Its aperture return turns up beneath the roof glass.
Poly rim(bool inner){
    Poly perimeter;
    double x0=inner?2168.:1849.,x1=inner?3197.:3402.;
    double width=inner?474.:522.5,radius=inner?88.:56.;
    std::array<P,4> centres{{{x1-radius,width-radius},{x0+radius,width-radius},
        {x0+radius,-width+radius},{x1-radius,-width+radius}}};
    for(int i=0;i<4;i++){
        for(int k=0;k<=7;k++)perimeter.push_back(centres[i]+polar(radius,(i+k/7.)*pi*.5));
        P last=perimeter.back(),target=centres[(i+1)%4]+polar(radius,(i+1)*pi*.5);
        int count=i%2?24:38;
        for(int k=1;k<count;++k)perimeter.push_back(last+(target-last)*(double(k)/count));
    }
    for(auto& p:perimeter){
        double f=ease((p.x-x0)/(x1-x0));
        p.x+=mix(inner?37.:55.,inner?20.:-19.,f)*sqr(p.y/width);
        p.y*=inner?1.-.036*f:1.-.025*sqr(f);
    }
    return perimeter;
}
double back(double x,double y){
    double u=std::abs(y)/529.;
    double a=1340.+42.*ease((x-1980.)/600.)-57.*ease((x-2770.)/609.);
    return a-28.*sqr(u)-20.*sqr(sqr(u))-19.*ease((2016.-x)/225.);
}
Poly dome(){return rect(1915.,-82.,2122.,82.,24.,7);}

// Detached sensor cover 31688474 and frameless mirror sold together
// under 31688479. This shell is separate from the sensor behind the frit.
void rearview(Model& m){
    auto install=[&](Solid s){return s.Rotate(0.,-25.,0.).Translate({1751.,0.,1305.});};
    auto add=[&](std::string label,Mat mat,Solid s){
        m.add("Overhead",label,mat,s,Print::Skip,"31688474 sensor trim and rearview donor. Housing, venting and arm position estimated");};
    auto hood=[](double d){
        Bands rows;
        for(auto q:openSpline(Loop{{-36.,66.,75.},{-35.,74.,83.},{-31.,81.,86.},
               {-19.,92.,94.},{-5.,101.,98.},{1.,102.,98.}},4)){
            auto& row=rows.emplace_back();
            for(auto p:rect(-q.y+6.+d,-q.z+d,q.y-3.-d,q.z-d,21.,7))
                row.emplace_back(p.x,p.y,q.x+d);
        }
        return loftRings(rows);
    };
    auto casing=hood(0.)-hood(3.7);
    std::vector<Solid> vents;
    for(int i=0;i<4;i++){
        double x=-24.+8.*i;
        for(double sign:{-1.,1.})
            vents.push_back(prism(rect(x-2.,sign<0?-52.:3.,x+2.,sign<0?-3.:52.,1.7,5),-48.,35.));
        vents.push_back(prism(rect(-89.+6.*i,-32.,-85.5+6.*i,32.,1.49,5),-43.,46.));
    }
    // Five through-slots high on each side of the 31688474 cover.
    for(int i=0;i<5;++i){
        double x=29.+10.3*i;
        vents.push_back(sectionPrism(rect(x-2.35,-17.,x+2.35,-3.4,2.12,6),-112.,112.));
    }
    auto shroud=install(casing-unite(vents)-prism(rect(10.,-24.,42.,24.,9.),-45.,20.));
    // The stem exits the aft face of the blister, through a split collar.
    // Fit the saddle in windscreen coordinates, bore it along the arm in
    // car coordinates, then divide the clip-in tongue from the surround.
    auto pocket=[&](double d){
        Bands rows;
        for(auto v:Loop{{-65.+d,22.,17.},{-64.+d,26.,20.},{-60.+d,30.,24.},
                        {-55.+d,32.,28.},{-41.+d,35.,35.},{-36.45+d,36.,38.}}){
            auto& row=rows.emplace_back();
            double a=v.y-.96*d,b=v.z-d;
            for(auto p:rect(35.-a,-b,35.+a,b,9.,7))
                row.emplace_back(p.x-14.,p.y,.81*(v.x+36.45)+.19*d-36.45);
        }
        return loftRings(rows);
    };
    V joint{1842.,-.3,1275.};
    V axis=normalize(V{1.,-.008,-.107});
    V foot=joint-axis*55.;
    auto port=capsule(foot-axis*6.,joint,9.72,44);
    auto cap=install(pocket(0.)-pocket(2.85))-port;
    auto bridge=[&](double d){
        return install(prism(rect(27.-d,-22.5-d,107.,22.5+d,5.),-88.,99.));
    };
    add("Windscreen sensor shroud",Sill,shroud-bridge(.56));
    add("Rearview shroud key",Graphite,shroud^bridge(0.));
    add("Rearview stalk cap",Sill,cap-bridge(.56));
    add("Rearview stalk key",Graphite,cap^bridge(0.));
    auto ball=ellipsoid(joint,{11.,11.,11.},48);
    add("Rearview swivel",Graphite,capsule(foot,joint,7.3,36)+ball);
    auto face=[&](const Poly& rails){
        Bands rows;
        Poly side{{-119.,28.},{-109.,34.},{-64.,35.},{73.,35.},{114.,34.},{125.,27.},
             {124.,-2.},{117.,-22.},{104.,-31.},{72.,-34.},{-81.,-34.},{-107.,-30.},
             {-119.,-22.},{-125.,-9.},{-125.,19.}};
        for(P s:rails){
            auto& row=rows.emplace_back();
            for(auto p:side)row.push_back({s.x,s.y*p.x,s.y*p.y});
        }
        return sampleCapped(rows).Rotate(0.,5.,-14.).Translate({1875.,-8.5,1272.});
    };
    auto body=face({{-38.,.21},{-36.,.43},{-25.,.72},{-11.,.984},{-4.,1.},{0.,.986}});
    add("Rearview back",Black,body-ellipsoid(joint,{11.7,11.7,11.7},48));
    add("Rearview reflector",Reflect,face({{.24,.974},{.78,.978},{2.7,.976},{3.38,.961}}));
}

void console(Model& m){
    // The wide end faces the windscreen. The upper box fits inside the
    // aperture in the formed roof lining. Two separate reading lenses
    // follow the taper of the MY24 32366785 overhead module.
    auto add=[&](std::string label,Mat mat,Solid s){
        auto body=s.Scale({.952,.852,.73}).Rotate(0.,-6.5,0.).Translate({2019.,0.,1344.});
        m.add("Overhead",label,mat,body,Print::Skip,
            "32366785 donor and installed photo. Component order estimated, electronics omitted");};
    auto rim=[](double s){
        Poly p{{-122.,-65.},{-117.,-97.},{-95.,-114.},{-39.,-114.},{36.,-109.},
              {96.,-100.},{118.,-78.},{122.,-44.},{121.,60.},{116.,81.},
              {96.,99.},{35.,110.},{-56.,115.},{-101.,110.},{-118.,96.},{-122.,65.}};
        for(auto& q:p)q*=s;
        return closedSpline(p,4);
    };
    auto inner=rim(.846);
    auto lip=roundedPlate(rim(1.),-17.,0.,6.2)-prism(inner,-20.,23.);
    add("Console shell",Graphite,lip);
    auto tray=roundedPlate(rect(-105.,-94.,104.,94.,25.),1.2,8.35,2.3);
    add("Console carrier",Black,tray-prism(rect(-100.,-90.,100.,90.,21.),4.,13.));
    Poly light{{-5.,29.},{68.,29.},{80.,36.},{79.,61.},{69.,74.},{50.,79.},
                {3.,84.},{-5.,76.}};
    auto pad=rect(-53.,-24.,74.,24.,6.,5);
    auto field=roundedPlate(rim(.840),-13.9,.7,4.1)-prism(pad,-20.,26.);
    for(int sign:{-1,1}){
        auto q=light;
        for(auto& p:q)p.y*=sign;
        auto bar=rect(-26.,26.,-7.,78.,5.);
        if(sign==-1)for(auto& p:bar)p.y=-p.y;
        field=field-prism(roundCorners(q,5.),-21.,27.)-prism(bar,-21.,27.);
        auto key=rect(11.,37.,32.,66.,4.);
        if(sign==-1)for(auto& p:key)p.y=-p.y;
        for(auto& p:q){
            p.x=26.+(p.x-26.)*.991;
            p.y=55.*sign+(p.y-55.*sign)*.984;
        }
        auto lens=roundedPlate(roundCorners(q,6.4),-13.62,0.,3.9)-prism(key,-21.,27.);
        std::string end=sign==1?" R":" L";
        add("Reading light"+end,Alloy,lens);
        auto finger=rect(11.4,37.4,31.6,65.6,3.8);
        if(sign==-1)for(auto& p:finger)p.y=-p.y;
        add("Reading switch"+end,Chrome,roundedPlate(finger,-16.,-.2,1.6));
        auto cyl=[&](P p,double r){return Solid::Cylinder(28.,r,r,{28}).Translate({p.x,p.y,-20.});};
        for(P p:Poly{{-65.,18.*sign},{-44.,53.*sign}})field=field-cyl(p,1.73);
        add("Call switch"+end,Black,roundedPlate(bar,-15.,0.,2.7).Scale({.985,.988,1.}).Translate({-.24,.62*sign,0.}));
    }
    add("Console control plate",Sill,field);
    auto toggle=roundedPlate(rect(-52.3,-23.4,73.3,23.4,5.8),-14.5,0.,2.5);
    add("Reading centre key",Graphite,toggle-prism(rect(7.,-11.,29.,11.,3.5),-18.,25.));
    add("Master light switch",Black,roundedPlate(rect(7.35,-10.64,28.65,10.64,3.3),-16.5,0.,2.4));
}


void visors(Model& m){
    // The loose visor has a pad around a notch for the retaining clip,
    // a reduced corner by the hinge and a recessed illuminated vanity unit.
    auto place=[](Solid s){return s.Transform({visor::fore,visor::across,visor::normal,visor::origin});};
    auto both=[&](std::string label,Mat mat,Solid s){
        m.both("Overhead","Visor "+label,mat,place(s),Print::Skip,
               "Folding visor shape inferred from a dismantled unit on a perspective grid. Drop, release and swivel are trial motions");};
    Poly outline{{-74.,-177.},{72.,-177.},{72.,177.},{-22.,177.},
        {-37.,167.},{-49.,118.},{-74.,112.}};
    auto pad=roundedPlate(roundCorners(outline,22.,8),-9.6,9.6,4.6);
    auto recess=rect(-48.,-85.,39.,71.,10.,7);
    auto clip=prism(rect(-85.,-143.,-41.,-105.,10.),-14.,28.);
    auto hinge=cylinderY(5.05,66.,151.,-61.,0.,48);
    auto bar=cylinderY(3.75,-157.,-90.,-61.,0.,44);
    both("padded leaf",Seal,pad-prism(recess,-5.,22.)-clip-hinge-bar);
    both("clip bar",Graphite,cylinderY(3.14,-156.,-91.,-61.,0.,44));
    auto hook=roundedPlate(rect(-72.,-132.,-52.,-116.,5.),-5.,13.6,3.);
    auto peg=roundedPlate(rect(-66.,-129.,-56.,-119.,2.),11.,24.,1.8);
    both("retainer",Sill,(hook+peg)-cylinderY(3.58,-137.,-111.,-61.,0.,44)
         -box({-55.,-124.,-1.},{12.5,20.,9.42}));
    // Straight cylindrical journals through the pad and the roof plate.
    // Keep the interpolated bend outside both bores.
    constexpr double bend=6.5;
    Loop axis{{-61.,68.,0.},{-61.,127.,0.}};
    for(int i=0;i<=20;++i){
        double angle=i*pi/40.;
        axis.push_back({-61.,136.-bend+bend*std::sin(angle),bend*(1.-std::cos(angle))});
    }
    axis.push_back({-61.,136.,8.5});
    axis.push_back({-61.,136.,28.});
    both("hinge elbow",Sill,tube(axis,4.5,48));
    auto seat=roundedPlate(rect(-74.,116.,-47.,157.,11.,8),10.,14.2,1.5)
        -Solid::Cylinder(14.,5.1,5.1,{44}).Translate({-61.,136.,7.});
    both("hinge plate",Black,seat);
    both("vanity bezel",Black,roundedPlate(rect(-47.5,-84.5,38.5,70.5,9.8),-4.72,4.68,2.6)
         -prism(rect(-40.,-76.,31.,41.,4.,6),-2.9,12.)
         -prism(rect(-32.,45.,23.,64.,3.),-1.3,12.));
    both("vanity glass",Reflect,roundedPlate(rect(-39.5,-75.4,30.5,40.5,3.7),-2.58,3.26,1.2));
    both("vanity lens",Alloy,roundedPlate(rect(-31.5,45.4,22.5,63.6,2.7),-.91,4.41,1.4));
    auto lid=roundedPlate(rect(-42.2,-83.5,37.5,69.5,9.3,7),5.12,10.8,2.2);
    // Paired hinge lugs on the lid nest beside the three fixed knuckles.
    auto spindle=[](double radius,double a,double b){
        return cylinderY(radius,a,b,visor::pinX,visor::pinZ,36);
    };
    for(auto ends:Poly{{-64.,-37.},{24.,51.}}){
        auto lug=spindle(2.28,ends.x,ends.y)
                +box({-42.6,(ends.x+ends.y)*.5,8.36},{4.8,ends.y-ends.x,3.6});
        lid+=lug;
    }
    both("vanity lid",Sill,lid-spindle(1.19,-75.,60.));
    both("vanity pivot",Chrome,spindle(.88,-70.,57.));
    for(int i=0;i<3;++i){
        double a=i==0?-71.:i==1?-14.:51.45,b=i==0?-64.45:i==1?-2.:58.;
        auto knuckle=spindle(2.19,a,b)+box({-45.,(a+b)*.5,6.52},{3.72,b-a,3.28});
        both("vanity hinge "+std::to_string(i+1),Graphite,knuckle-spindle(1.1,a-.5,b+.5));
    }
    both("ticket clip",Black,roundedPlate(rect(-15.,-115.,13.,-86.,3.),9.78,12.17,.9));
}

void projector(Model& m){
    auto part=[&](std::string label,Mat mat,Solid s){
        m.add("Overhead",label,mat,s.Translate({33.,0.,27.}),Print::Skip,
            "Projector over the Plus headliner. Position and optical envelope reconstructed. No light path simulation");};
    Bands shield;
    for(auto p:Loop{{2110.3,1322.,9.},{2112.,1323.,15.},{2121.,1326.,22.},
                     {2143.,1330.,32.},{2152.,1342.,51.},{2169.,1362.,54.},
                     {2186.,1372.,42.},{2202.,1374.,36.},{2217.,1376.,28.},{2224.,1377.,18.}}){
        auto& line=shield.emplace_back();
        double a=111.+23.*ease((p.x-2110.)/68.)-57.*ease((p.x-2180.)/46.);
        for(P q:rect(-1.,-1.,1.,1.,.42,5))
            line.emplace_back(p.x,q.x*a,p.y+.5*q.y*p.z);
    }
    auto cowl=sampleCapped(shield);
    auto well=prism(rect(2161.,-38.,2213.,38.,10.,7),1376.,50.);
    part("Projection bridge",Sill,cowl-well);
    auto plate=roundedPlate(rect(2161.4,-37.6,2212.6,37.6,9.7),1376.3,1380.,1.5);
    for(int side:{-1,1}){
        auto arm=[&](double d){
            Poly half{{.65,.65},{21.5,.65},{21.5,1.3},{5.2,5.2},{1.3,21.5},{.65,21.5}};
            for(auto& p:half)p=P{2187.,0.}+p*(side*d);
            return half;
        };
        plate=plate-prism(arm(1.),1373.,10.);
        auto lamp=arm(.94);
        for(auto& p:lamp)p+=P{.15*side,.15*side};
        part(side<0?"Projection lens A":"Projection lens B",Led,prism(lamp,1376.54,3.37));
    }
    part("Projection mask",Black,plate);
}


openings::Plane mounting(bool front,bool right,double x,double y,double z){
    double slope=front?.086:-.093;
    V u=normalize(V{1.,0.,slope});
    openings::Plane f{{x,y,z},{-slope,front?.688:.574,1.}};
    f.u=u;f.v=cross(f.normal,u);
    if(!right)for(auto p:{&f.origin,&f.normal,&f.u,&f.v})*p=mirrorY(*p);
    return f;
}
openings::Plane lampFrame(bool right){
    return mounting(false,right,2751.,500.,1340.4);
}
openings::Plane gripFrame(bool front,bool right){
    return front?mounting(true,right,2227.,503.,1315.):mounting(false,right,2930.,501.,1328.4);
}
void sideLighting(Model& m){
    // One rear reading unit at each roof edge in the panoramic cabin.
    // Photographs constrain the relation to the post and assist grip.
    auto lamp=lampFrame(true);
    auto insert=[&](std::string name,Mat mat,const Solid& s){
        m.both("Overhead","Rear ceiling "+name,mat,s.Transform(lamp.matrix()),Print::Skip,estimated);};
    insert("holder",Seal,roundedPlate(rect(-22.,-10.,22.,10.,3.75),-4.,9.,1.7)
          -prism(rect(-11.8,-6.7,11.8,6.7,2.),-6.,11.));
    insert("bezel",Black,roundedPlate(rect(-27.,-13.5,27.,13.5,4.87),-5.9,-2.66,1.5)
          -prism(rect(-22.4,-10.4,22.4,10.4,3.89),-7.,8.));
    insert("lens",Alloy,roundedPlate(rect(-11.5,-6.37,11.5,6.37,1.95),-4.93,3.7,1.4));
    for(bool front:{true,false}){
        auto f=gripFrame(front,true);
        std::string title=front?"Front assist ":"Rear assist ";
        auto both=[&](std::string name,Mat mat,const Solid& s){
            m.both("Overhead",title+name,mat,s.Transform(f.matrix()),Print::Skip,
                "Assist handles inferred from installed photos. Stowed pose, no load data");};
        Bands loops;
        for(auto v:Loop{{-93.,-15.4,.54},{-92.,-15.6,.94},{-79.,-15.6,1.},
                        {-73.,-15.9,1.},{-68.,-23.,1.},{-62.,-28.,1.},
                        {-52.,-30.,.96},{-24.,-30.4,.965},{28.,-30.4,.965},
                        {54.,-30.,.96},{62.,-28.,1.},{68.,-23.,1.},
                        {73.,-15.9,1.},{79.,-15.6,1.},{92.,-15.6,.94},{93.,-15.4,.54}}){
            auto& row=loops.emplace_back();
            for(P p:rect(-12.,-9.6,12.,9.6,7.,4))
                row.emplace_back(v.x,p.x*v.z,v.y+p.y*v.z);
        }
        both("grip",Sill,sampleCapped(loops));
        for(double x:{-82.,82.}){
            auto foot=roundedPlate(rect(x-12.,-12.,x+12.,12.,5.),-5.3,-2.6,1.1);
            foot=foot+roundedPlate(rect(x-9.,-7.,x+9.,7.,3.5),-3.7,8.1,1.1);
            both(x<0.?"forward base":"rear base",Seal,foot);
        }
    }
}

}
BodyPanel liner(){
    auto inner=rim(true),outer=rim(false);
    Bands cover;
    // The lip above the central opening and the folded edge under the
    // roof rail are part of the headlining. Keep both faces and their
    // rolled returns as one independent sheet in the native model.
    for(auto sh:Poly{{.00,0.},{.03,.003},{.12,.019},{.30,.048},{.53,.108},
                      {.68,.19},{.77,.31},{.85,.52},{.91,.81},{.96,.95},{1.,1.}}){
        auto& loop=cover.emplace_back();
        for(size_t i=0;i<outer.size();++i){
            auto p=outer[i]+(inner[i]-outer[i])*sh.x;
            double rimHeight=1438.-36.*sqr((p.x-2720.)/610.)-20.*sqr(p.y/475.);
            double z=mix(back(p.x,p.y),rimHeight,sh.y);
            double front=ease((2203.-p.x)/93.)*ease((532.-std::abs(p.y))/39.);
            double header=1351.4-19.*sqr(p.y/454.)+16.*ease((p.x-2044.)/82.);
            z=mix(z,header,front);
            double c=ease((2167.-p.x)/30.)*ease((196.-std::abs(p.y))/82.);
            z=mix(z,1350.7+std::tan(6.5*deg)*(p.x-2019.),c);
            loop.emplace_back(p.x,p.y,z);
        }
    }
    // Roll the outboard edge up to the weatherstrip. The B pillar has
    // its own garnish, so both runs taper into the head of that post.
    for(double a:{.32,.69,.906,1.}){
        auto span=cover[cover.size()-11];
        for(auto& p:span){
            double f=ease((p.x-1954.)/104.)*ease((2442.-p.x)/85.);
            double r=ease((p.x-2678.)/87.)*ease((3280.-p.x)/112.);
            double k=.07+.93*(f+r);
            double roll=ease((std::abs(p.y)-495.)/14.);
            double d=k*roll*a;
            p.y+=(p.y<0.?-1.:1.)*(.7*a*roll+d*(543.-std::abs(p.y)));
            p.x+=.8*a*(p.x<2200.?-1.:1.)*(1.-roll);
            p.z+=d*(3.5+13.*a);
        }
        cover.insert(cover.begin(),span);
    }
    Bands cabin=cover;
    for(auto& edge:cabin)for(auto& p:edge)p.z-=5.;
    std::reverse(cabin.begin(),cabin.end());
    auto returnBand=[](const Loop& a,const Loop& b){
        Loop m,n;
        for(size_t i=0;i<a.size();++i){
            m.push_back((2.*a[i]+b[i])/3.);
            n.push_back((a[i]+2.*b[i])/3.);
        }
        return Bands{a,m,n,b};
    };
    std::string name="Headliner surround";
    return {name,rolledBand(name,{cover,returnBand(cover.back(),cabin.front()),cabin,
                                   returnBand(cabin.back(),cover.front())})};
}
void slots(const std::string& label,std::vector<openings::Slot>& list){
    if(label=="Headliner surround"){
        openings::Plane frame{{0.,0.,1335.},{0.,0.,1.}};
        list.push_back({frame,dome(),-78.,78.});
        for(bool right:{true,false}){
            double hand=right?1.:-1.;
            list.push_back({frame,rect(1988.,hand*187.-8.,2009.,hand*187.+8.,4.),-36.,35.});
            list.push_back({frame,ellipse({1996.5,hand*447.4},{6.35,6.35},40),-32.,37.});
            list.push_back({lampFrame(right),rect(-22.8,-10.8,22.8,10.8,4.),-18.,24.});
            for(bool front:{true,false})for(double x:{-82.,82.})
                list.push_back({gripFrame(front,right),rect(x-9.8,-7.8,x+9.8,7.8,3.5),-18.,24.});
        }
    }
}
void add(Model& m){
    rearview(m);console(m);visors(m);projector(m);sideLighting(m);
    auto trim=postTrim();
    trim.push_back(liner());
    for(auto& item:trim){
        auto form=adaptiveBand(item.faces,.051);
        form=openings::pierce(form,item.name);
        m.add("Overhead",item.name,Fabric,form,Print::Skip,estimated);
    }
}
} // namespace p2::overhead
