#include "console.hpp"
#include "display.hpp"
#include "cockpit_frame.hpp"
#include "dash_ducts.hpp"
#include "steering_column.hpp"
#include "p2/headlining.hpp"
#include "p2/closures.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <manifold/polygon.h>
#include <cmath>
#include <stdexcept>

namespace p2 {
namespace {
// Cabin components are separated for visual inspection. Their locations
// do not define sight lines, controls, safe zones or equipment fit.
Solid face(Poly outline,double front,double back,double edge){
    return roundedPlate(outline,front,back,edge).Rotate(90,0,90);
}
Solid fascia(double y,double z,double w,double h,double xMin,double xMax,double r,double fillet){
    return face(rect(y-w/2.,z-h/2.,y+w/2.,z+h/2.,r,9),xMin,xMax,fillet);
}

// LHD MY24 cockpit. The fleet photographs and the shape of a 2022 LHD
// centre outlet (32329293) inform the surfaces. Depths, seams, openings
// and internal supports are indicative, with no mounting data.
namespace cockpit {
constexpr double driverY=column::wheelCentre.y;
constexpr double browHeight=113.5;
constexpr V hub=column::wheelCentre;
constexpr double rake=column::rakeDegrees;
constexpr auto estimate="MY24 LHD photo study. Shape and placement estimated, no mounting measurements";

void put(Model& m,const std::string& name,Mat mat,const Solid& s,const std::string& note=estimate){
    m.add("Cockpit",name,mat,s,Print::Skip,note);
}

// A section at constant X lives in the YZ plane. Keep roll radii and
// reveals in the part's own frame until the complete piece is placed.
Solid ringX(const Poly& outline,const std::vector<P>& stations,P center={0,0},bool caps=false){
    Bands loops;
    for(auto [x,k]:stations){
        auto& loop=loops.emplace_back();
        for(auto yz:outline){
            auto p=center+k*(yz-center);
            loop.emplace_back(x,p.x,p.y);
        }
    }
    return loftRings(loops,caps);
}
Solid socket(const Poly& p,double a,double b){
    return prism(p,a,b-a).Rotate(90,0,90);
}
Poly offset(Poly p,double d){
    Poly out;
    double area=0.;
    size_t n=p.size();
    for(size_t i=0;i<n;i++)area+=cross(p[i],p[(i+1)%n]);
    for(size_t i=0;i<n;i++){
        auto u=normalize(p[i]-p[(i+n-1)%n]),v=normalize(p[(i+1)%n]-p[i]);
        auto q=normalize(u+v);
        out.push_back(p[i]+(area>0?d:-d)*P{q.y,-q.x}/dot(u,q));
    }
    return out;
}
// A rolled reveal with true open ends, measured outwards from the throat.
Solid surround(const Poly& inner,double a,double b,double width,double roll){
    Bands loops;
    for(P corner:Poly{{b-roll,width-roll},{a+roll,width-roll},{a+roll,roll},{b-roll,roll}}){
        auto quadrant=int(loops.size()/5);
        for(int i=0;i<=4;i++){
            auto p=corner+polar(roll,(quadrant+i/4.)*pi/2.);
            auto& row=loops.emplace_back();
            for(auto q:offset(inner,p.y))row.emplace_back(p.x,q.x,q.y);
        }
    }
    return loftRings(loops,false);
}
// Swept open mouldings often have concave ends. Triangulate each end in
// its section plane instead of introducing a fan across the opening.
template<class Fn>
Solid across(const Poly& section,double left,double right,int steps,Fn point){
    auto p=section;
    double area=0.;
    for(size_t j=0;j<p.size();j++)area+=cross(p[j],p[(j+1)%p.size()]);
    if(area<0)std::reverse(p.begin(),p.end());
    Net net;
    Loop last;
    for(int i=0;i<=steps;i++){
        double y=mix(left,right,double(i)/steps);
        Loop row;
        for(auto a:p)row.push_back(point(a,y));
        if(i)for(size_t j=0,n=p.size();j<n;j++){
            size_t k=(j+1)%n;
            net.quad(last[j],last[k],row[k],row[j]);
        }
        if(!i||i==steps)for(auto t:manifold::Triangulate({p},-1.,false))
            net.quad(row[t.x],row[t.y],row[t.z],row[t.z],!i);
        last=std::move(row);
    }
    return net.solid("Fascia sweep");
}
Solid onWheel(const Solid& s){return s.Rotate(0,-rake,0).Translate(hub);}

// Top pad, hollow wraparound capping and the lower satin return all share
// one shoulder line. The driver brow falls away before the speaker tray.
double brow(double y){return browHeight*ease((237.-std::abs(y-driverY))/123.);}
double endFall(double y){return 43.*ease((std::abs(y)-587.)/64.);}
double capRise(double y){
    return 24.*(1.-brow(y)/browHeight)*(1.-ease((std::abs(y)-459.)/119.));
}
Poly cappingLine(double d){
    Poly p;
    double w=647.-d,t=895.-d,b=750.+d,r=54.-d,f=26.-d;
    for(int j=0;j<=14;j++)p.push_back(P{w-r,t-r}+polar(r,pi*j/28.));
    for(int j=1;j<=199;j++){
        double y=mix(w-r,r-w,j/200.);
        p.emplace_back(y,t+brow(y)+capRise(y));
    }
    for(int j=0;j<=14;j++)p.push_back(P{r-w,t-r}+polar(r,pi/2+pi*j/28.));
    for(int j=0;j<=9;j++)p.push_back(P{f-w,b+f}+polar(f,pi+pi*j/18.));
    for(int j=1;j<64;j++)p.emplace_back(mix(f-w,w-f,j/64.),b);
    for(int j=0;j<=9;j++)p.push_back(P{w-f,b+f}+polar(f,1.5*pi+pi*j/18.));
    return p;
}
void frame(Model& m,const Solid& shaft){
    Bands bands;
    for(auto q:Poly{{0,2},{.04,.7},{.12,0},{.75,0},{.86,.4},{.94,1.8},{.99,4.4},
                    {1,8},{.99,11.8},{.94,14.2},{.86,15.6},{.75,16},{.10,16},{0,14}}){
        auto& row=bands.emplace_back();
        for(auto yz:cappingLine(q.y)){
            double s=ease((yz.y-774.)/110.);
            double reach=mix(42.,26.,s)+9*s*brow(yz.x)/browHeight+15.*sqr(yz.x/647.);
            row.emplace_back(1518.+q.x*reach,yz.x,yz.y);
        }
    }
    put(m,"Dash capping",Sill,loftRings(bands,false)-shaft);
    auto blade=[](P p,double y){
        return V{p.x+18*sqr(y/623.)*ease((p.x-1499.)/65.),y,
                 p.y+4.5*(1.-ease(std::abs(y)/580.))*ease((p.x-1505.)/52.)};
    };
    auto rail=across(roundCorners({{1498,767.1},{1558,767.1},{1569,770.5},
                             {1569,774},{1565,775.6},{1498,775.6}},2.,5),-619.,619.,96,blade);
    // At the column the sill is interrupted. Keep its two returns distinct.
    auto split=rail-shaft;
    auto ends=split.Decompose();
    if(ends.size()!=2)throw std::logic_error("Unexpected dash rail split");
    if(low(ends[0]).y>low(ends[1]).y)std::swap(ends[0],ends[1]);
    put(m,"Dash rail left",Chrome,ends[0]);
    put(m,"Dash rail",Chrome,ends[1]);
}

// Perforations are openings in a plate. Cut each contour directly in
// the extrusion, including the lands between the two acoustic fields.
Solid grille(Poly plate,const std::vector<Poly>& holes,double z,double height){
    manifold::Polygons p;
    auto loop=[&](Poly path,bool positive){
        double area=0.;
        for(size_t j=0;j<path.size();j++)area+=cross(path[j],path[(j+1)%path.size()]);
        if((area>0)!=positive)std::reverse(path.begin(),path.end());
        p.push_back(std::move(path));
    };
    loop(std::move(plate),true);
    for(auto& h:holes)loop(h,false);
    return Solid::Extrude(p,height).Translate({0,0,z});
}
// Reconstruct the top pad from the removed trim and the in-car row-two
// view. All longitudinal stations are local to the cockpit. The centre
// insert rests on its own inclined land. The brow is much less pronounced
// at the windscreen than at the driver's display.
Poly tray(double d){
    return roundCorners({{1280+d,-116+d},{1280+d,116-d},{1409,137-d},
                         {1489-d,121-d},{1489-d,-121+d},{1409,-137+d}},19.-d,9);
}
Poly duct(double side,double d){
    return roundCorners({{1416+d,side*(8+d)},{1416+d,side*(126-d)},
                         {1477-d,side*(112-d)},{1477-d,side*(8+d)}},8.-d,6);
}
double knee(double z);
double speakerLand(double x){return 999.-.206*(x-1280.);}
double frontLand(double x){return 985.+.239*(x-1190.);}
double sweepAt(double y){return sqr(std::min(646.,std::abs(y))/691.);}
double padX(double x,double y){
    return x+130.*sweepAt(y)*(1.-ease((x-1200.)/295.))
              *mix(1.-ease((x-1180.)/31.),1.,ease((std::abs(y)-160.)/188.));
}
double padH(double x,double y){
    double front=frontLand(x),rear=speakerLand(x);
    double h=mix(front,rear,ease((x-1265.)/15.));
    double side=ease((std::abs(y)-154.)/268.);
    double d=brow(y)/browHeight;
    double f=ease((x-1230.)/236.);
    double face=918.+.82*brow(y)+capRise(y)-endFall(y);
    // Clearance under the header at both far ends. Keep the three
    // outlet cutouts and the two central bezels on independent lands.
    h+=(-17.+10.*f)*side-42.*sweepAt(y)*side+60.*d*f;
    double blend=110.*ease((std::abs(y)-145.)/115.);
    return mix(h,face,ease((x-1490.+blend)/(10.+blend)));
}
V padPoint(V v){
    return {padX(v.x,v.y),v.y,v.z+padH(v.x,v.y)};
}
Solid sheetFit(Solid s,double step){
    return s.RefineToLength(step).Warp([](V& v){v=padPoint(v);});
}
Poly padSection(double y){
    Poly line;
    auto append=[&](double x,double z){line.emplace_back(padX(x,y),padH(x,y)+z);};
    for(int i=0;i<=64;i++)append(1180.+5.*i,0.);
    // Fold the trailing edge towards the separate wraparound capping.
    for(auto p:Poly{{1504,914.8},{1508,911},{1514,903},{1517,894},{1517,882},{1510,882},
                    {1509,894},{1506,900},{1500,908}}){
        double f=.82+.18*ease((p.x-1490.)/27.);
        line.emplace_back(p.x,p.y+brow(y)*f-endFall(y)+capRise(y));
    }
    for(int i=1;i<=64;i++)append(1500.-5.*i,-8.);
    return line;
}
// The return at each end changes section as the pad curves forward.
// Triangulate the actual plate profile, keeping both faces independent.
Solid topPad(){
    Net net;
    Loop last;
    constexpr int slices=224;
    for(int i=0;i<=slices;++i){
        double y=mix(-643.,643.,double(i)/slices);
        Poly p=padSection(y);
        std::reverse(p.begin(),p.end());
        Loop row;
        for(auto a:p)row.emplace_back(a.x,y,a.y);
        if(i)for(size_t j=0,n=p.size();j<n;j++){
            size_t k=(j+1)%n;
            net.quad(last[j],last[k],row[k],row[j]);
        }
        if(!i||i==slices)for(auto t:manifold::Triangulate({p},-1.,false))
            net.quad(row[t.x],row[t.y],row[t.z],row[t.z],!i);
        last=std::move(row);
    }
    return net.solid("Upper pad");
}
// Nineteen open slots in the demister rail following the lower glass.
// The adjacent sensor inlet and end vents have their own ducts below.
Solid demisterBand(Model& m){
    auto cut=sheetFit(prism(rect(1183.,-543.,1207.,543.,6.),-18.,27.),6.);
    auto rim=roundedPlate(rect(1184.,-542.,1206.,542.,5.),-6.8,1.1,1.2);
    std::vector<Solid> holes;
    for(int i=-9;i<=9;i++){
        double y=56.*i;
        double half=7.5+7.8*ease((std::abs(i)-2.)/6.);
        holes.push_back(prism(rect(1191.,y-half,1198.,y+half,1.35,3),-8.,12.));
    }
    put(m,"Top defrost",Seal,sheetFit(rim-unite(holes),6.));
    auto trough=roundedPlate(rect(1185.,-541.,1205.,541.,4.),-38.,-7.75,1.95)
               -prism(rect(1187.6,-538.4,1202.4,538.4,2.),-35.45,34.);
    for(double s:{-1.,1.})
        trough-=prism(rect(1188.8,s*54.-35.5,1201.2,s*54.+35.5,3.),-40.,7.);
    put(m,"Demister plenum",WheelWell,sheetFit(trough,6.));
    return cut;
}
Solid splitDemister(Model& m){
    auto fit=[](Solid s){return s.Warp([](V& v){v.z+=frontLand(v.x);});};
    auto body=[](double d){
        return roundCorners({{1211+d,-130+d},{1211+d,130-d},{1265-d,155-d},{1265-d,-155+d}},15.-d,8);
    };
    auto rim=roundedPlate(body(.95),-14.5,1.55,2.4);
    auto pocket=rect(1217.,-16.2,1259.,16.2,12.,8);
    rim-=prism(pocket,-4.5,12.);
    auto sensor=roundedPlate(offset(pocket,-.95),-3.8,4.7,3.85);
    put(m,"Dash sensor cap",Sensor,fit(sensor));
    for(double s:{-1.,1.}){
        std::string prefix=s<0?"Left demist ":"Right demist ";
        auto p=roundCorners({{1220.,s*23.},{1220.,s*125.},{1254.,s*139.},{1254.,s*21.}},7.,6);
        rim-=prism(p,-19.,29.);
        // A recessed liner continues beneath the fins. The lip is wider
        // than the opening so the windshield cannot show through a gap.
        auto boot=roundedPlate(offset(p,3.5),-24.,-15.18,1.8)-prism(offset(p,-1.1),-20.9,9.);
        boot-=prism(rect(1225.5,s*72.-43.,1248.5,s*72.+43.,3.8),-26.,6.);
        put(m,prefix+"duct",WheelWell,fit(boot));
        for(int i=0;i<5;i++){
            double y=s*(37.+18.9*i);
            auto fin=roundedPlate(roundCorners({{1221.5,y-1.4},{1252.4,y+1.1*s-1.4},
                     {1252.4,y+1.1*s+1.4},{1221.5,y+1.4}},1.1),-14.9,-2.4,.36);
            put(m,prefix+"fin "+std::to_string(i+1),Graphite,fit(fin));
        }
    }
    put(m,"Split demister frame",Seal,fit(rim));
    return fit(prism(body(0.),-55.,55.+22.));
}
Solid sideDemister(Model& m,double side){
    std::string prefix=side<0?"Left glass ":"Right glass ";
    // The end section is narrower after it clears the A pillar trim.
    auto at=[&](Solid s){
        auto v=s.Translate({0,581.,0.});
        return sheetFit(side>0.?v:mirror(v),3.75);
    };
    auto putSide=[&](const std::string& key,Mat finish,const Solid& part){
        put(m,prefix+key,finish,at(part));
    };
    auto outline=rect(1340.,-39.,1447.,39.,19.,8);
    auto port=rect(1353.,-19.,1434.,19.,12.,8);
    putSide("nozzle",Graphite,roundedPlate(offset(outline,-1.6),-11.9,1.5,1.8)-prism(port,-16.,24.));
    putSide("recess",WheelWell,roundedPlate(offset(port,4.),-21.2,-12.9,1.5)
                                  -prism(offset(port,-1.8),-18.2,9.)
                                  -prism(rect(1375.,-11.4,1413.,11.4,4.),-24.,8.));
    putSide("fin",Seal,roundedPlate(rect(1356.,-2.,1431.,2.,1.7),-12.,-1.1,1.3));
    return at(prism(outline,-36.,58.));
}
Solid centreOutlet(Model& m){
    // The shallow face has separate perforated metal, two acoustic
    // apertures and two vaned outlets with their own slider tabs.
    auto fit=[](Solid s){return s.Warp([](V& v){v.z+=speakerLand(v.x);});};
    auto insert=[&](const std::string& name,Mat mat,const Solid& s){put(m,name,mat,fit(s));};
    Poly speaker=roundCorners({{1286,-111},{1286,111},{1409,130},{1409,-130}},12.,7);
    auto cut=prism(speaker,-26.,39.);
    for(double s:{-1.,1.})cut+=prism(duct(s,0.),-26.,39.);
    insert("Centre vent frame",Chrome,roundedPlate(tray(.9),-17.,1.45,2.2)-cut);
    std::vector<Poly> slots;
    for(int j=-51;j<=51;j++)for(int i=0;i<20;i++){
        P c{1291.4+5.66*i+(j%2?2.83:0.),j*2.39};
        if(std::abs(c.y)>105.4+.15*(c.x-1290.)||(c.x>1391.&&std::abs(c.y)<21.))continue;
        slots.push_back(rect(c.x-2.18,c.y-.666,c.x+2.18,c.y+.666,.6,2));
    }
    insert("Speaker grille",Chrome,grille(offset(speaker,-.75),slots,.365,.82));
    auto openings=prism(ellipse({1338.,-21.},{41.,41.},72),-13.,14.)
                 +prism(ellipse({1333.,63.},{25.,25.},56),-13.,14.);
    insert("Speaker baffle",Sill,roundedPlate(offset(speaker,-1.45),-9.5,-1.7,2.4)-openings);
    insert("Speaker shadow liner",Black,roundedPlate(offset(speaker,-2.),-16.25,-10.35,2.2));
    for(double s:{-1.,1.}){
        std::string side=s<0?"Left centre ":"Right centre ";
        auto aperture=duct(s,0.);
        auto cup=prism(offset(aperture,-.9),-34.,23.)-prism(offset(aperture,-3.7),-30.,28.);
        std::vector<Solid> fins{cup};
        for(int i=0;i<7;i++){
            double y=s*(21.+14.2*i);
            fins.push_back(box({1447.,y,-26.},{54.9,1.7,13.}));
        }
        auto bore=rect(1427.,s*61.-42.,1465.,s*61.+42.,5.);
        insert(side+"outlet",WheelWell,unite(fins)-prism(bore,-35.,5.35));
        for(int i=0;i<3;i++){
            double x=1428.+16.9*i;
            auto slat=ovalBox({x,s*(65.3-i*1.4),-10.1},{3.5,103.-i*3.2,15.},1.45,12);
            insert(side+"blade "+std::to_string(i+1),Graphite,slat);
        }
        // The thumb piece wraps around the middle of the near blade.
        auto slider=ovalBox({1462.,s*58.,-1.3},{13.8,27.8,6.3},1.9,12)
                     -box({1461.8,s*58.,-5.2},{4.9,31.,7.});
        insert(side+"slider",Seal,slider);
        insert(side+"tab",Chrome,ovalBox({1469.7,s*58.,-.45},{1.12,25.,2.1},.5,12));
    }
    return fit(prism(tray(0.),-64.,85.));
}
void shelf(Model& m){
    auto skin=topPad();
    skin-=demisterBand(m);
    skin-=splitDemister(m);
    skin-=centreOutlet(m);
    for(double s:{-1.,1.}){
        skin-=sideDemister(m,s);
        std::string side=s<0?"Left ":"Right ";
        Poly end;
        auto section=padSection(643.);
        for(int i=3;i<=62;++i){
            auto p=section[i];
            end.emplace_back(p.x,p.y-15.5);
        }
        for(auto p:Poly{{1508.8,837.},{1516.8,830},{1516.8,749.},{knee(749.),749.}})
            end.push_back(p);
        for(int i=1;i<=36;i++){
            double z=mix(749.,516.,i/36.);
            end.emplace_back(knee(z),z);
        }
        end.emplace_back(1268.,516.);
        end.emplace_back(1253.,602.);
        end.emplace_back(1237.,788.);
        end.emplace_back(1312.,856.);
        put(m,side+"dash end",Seal,sectionPrism(end,s*640.-3.,s*640.+3.));
    }
    put(m,"Instrument panel",Sill,skin);
}
Solid columnOpening(){
    return fascia(driverY,724,141.,142.,1390.,1640.,26.,5.);
}
// Converging outboard housings close around the rearward edge. The
// thumbwheels sit on the middle vane and have separate bright ends.
void sideOutlet(Model& m,double s){
    bool left=s<0;
    std::string side=left?"Left ":"Right ";
    double inner=left?547.:474.;
    double a=inner+12.;
    auto throat=closedSpline(Poly{{a,843},{a,855},{a+3,861},{a+15,861.5},{574,861},
        {590,860},{603,853},{610,841},{614,819},{614,804},{611,797},
        {602,795.5},{a+14,795.5},{a+3,796},{a,804}},6);
    auto sidePart=[&](const std::string& name,Mat mat,const Solid& body){
        put(m,side+name,mat,left?mirror(body):body);
    };
    // A glossy bell mouth narrows at the outboard end. The long
    // middle blade projects through the smaller, rolled front opening.
    Bands lips;
    for(auto row:Loop{{1493.,3.4,0.},{1493.,9.,0.},{1494.4,11.2,0.},{1498.,11.4,0.},
            {1539.,11.4,0.},{1543.,10.7,0.},{1545.,9.,0.},{1547.,5.,0.},
            {1548.,3.4,.43},{1548.,3.4,.78},{1547.,3.4,.95},{1545.,3.4,1.},
            {1525.,3.4,1.},{1523.,3.4,.91},{1523.,3.4,0.}}){
        auto& loop=lips.emplace_back();
        for(auto p:offset(throat,row.y)){
            double r=ease((p.x-a)/(614.-a));
            double y=a+(p.x-a)*.89,z=832.+(p.y-828.)*(.68-.17*r);
            loop.emplace_back(row.x,mix(p.x,y,row.z),mix(p.y,z,row.z));
        }
    }
    sidePart("air outlet",Black,loftRings(lips,false));
    auto returnShell=socket(offset(throat,2.6),1460.,1522.)
                    -socket(throat,1464.,1526.);
    std::vector<Solid> vanes{returnShell};
    for(double y=inner+20.;y<=596.;y+=13.)
        vanes.push_back(box({1493.,y,828.},{58.,1.75,62.}));
    double yc=ducts::spigot(left),b=ducts::halfWidth(left);
    auto port=rect(yc-b,813.3,yc+b,840.7,5.);
    sidePart("outlet vanes",WheelWell,unite(vanes)-socket(port,1458.,1464.7));
    for(int i=0;i<3;i++){
        double end=a+(614.-a)*.89-(i==2?17.:i==1?.8:10.);
        auto blade=rect(a-1.,818.15+12*i,end,821.85+12*i,1.65,5);
        sidePart("vent blade "+std::to_string(i+1),i==1?Chrome:Black,
                 face(blade,1522.75,i==1?1551.:1543.,1.2));
    }
    double y=(inner+613.)*.5;
    auto knob=[&](double r,double a,double b){
        return face(ellipse({y,832.},{r,r},40),a,b,1.);
    };
    sidePart("vent slider",Black,knob(8.8,1551.5,1563.));
    sidePart("vent dial",Alloy,knob(6.85,1563.5,1566.));
}

void trim(Model& m){
    sideOutlet(m,-1.);
    sideOutlet(m,1.);
    // Subtle crown in both directions. Retain the bevel all the way
    // around the textile insert, including its short turned ends.
    auto panel=roundCorners({{-158,786},{464,784},{472,790},{472,866},{463,873},
                              {-128,876},{-151,878},{-161,866}},11.,8);
    auto arc=[](V& v){
        v.x+=8.*sqr((v.y-185.)/340.)+4.*(1.-sqr((v.z-829.)/47.));
    };
    auto part=[&](double a,double b,double fillet){
        return face(panel,a,b,fillet).RefineToLength(19.).Warp(arc);
    };
    put(m,"Textile fascia",Fabric,display::pierce(part(1522.,1531.,3.8),display::Host::Facing));
    put(m,"Fascia edge",Cabin,display::pierce(part(1515.,1521.,2.6),display::Host::Facing));
    // A shallow folded carrier under the insert. End sections tie it
    // to the shelf and leave the display socket and ducts unobstructed.
    auto profile=roundCorners({{1484,777},{1514.85,777},{1514.85,878},{1487,878},
                               {1487,872},{1507,872},{1507,782},{1484,782}},2.);
    auto support=sectionPrism(profile,-157.,470.);
    put(m,"Fascia return",Seal,display::pierce(support,display::Host::Channel));
}

// Active rectangles follow the MY24 fleet figures. The 4:3 centre raster
// is in portrait, the instrument ratio and the surrounding masks are
// estimates. The two lenses are intentionally blank.
void instruments(Model& m){
    constexpr double aspect=2.71;
    double h=inch*12.3/std::sqrt(1+sqr(aspect))*.5,w=h*aspect;
    auto screen=rect(-w,-h,w,h,51.,14);
    auto place=[](Solid s){return s.Rotate(0,-7.,0).Translate({1503.,driverY,898.});};
    put(m,"Driver display",Screen,place(face(screen,0.,2.8,1.)),
        "MY24 12.3 in diagonal. Aspect ratio, masked corners and position estimated");
    put(m,"Driver display surround",Black,place(surround(offset(screen,.65),-7.,3.2,10.,2.)));
    auto shell=face(offset(screen,10.),-36.,-7.7,5.)-socket(offset(screen,5.),-26.5,4.);
    put(m,"Driver display shell",Seal,place(shell));
    put(m,"Driver display backing",WheelWell,place(face(offset(screen,-.35),-25.7,-.7,2.5)
        -socket(offset(screen,-4.),-33.,-4.)));
    // The rolled arch is deeper at the top. Keep the lower return
    // lifted at the centre for the column shroud.
    Bands loops;
    for(auto row:Loop{{0.,158.2,65.8},{.42,159.,66.},{.8,162.,71.},
                       {.955,163.,75.},{.99,164.,76.},{1.,166.,78.},
                       {.99,168.7,81.},{.96,170.,83.},{.87,171.,85.},
                       {.66,171.,85.},{.45,169.5,86.},{0.,166.,74.}}){
        auto& path=loops.emplace_back();
        for(auto v:screen){
            double y=v.x*row.y/w,z=v.y*row.z/h;
            double lower=ease((-z-18.)/46.);
            double x=mix(1494.-v.y*.148,1590.+.32*z,row.x);
            z+=row.x*(7.*ease(z/55.)-8.*lower*ease((std::abs(y)-58.)/55.));
            path.emplace_back(x,driverY+y,898.+z);
        }
    }
    put(m,"Instrument binnacle",Sill,loftRings(loops,false));
    // Two cheek supports join the brow to the lower carrier.
    for(double s:{-1.,1.}){
        auto cheek=roundCorners({{1460.,778.6},{1548.,778.6},{1563.,797.},{1544.,800.},
                                 {1494.,816.},{1470.,816.},{1460.,808.}},5.,5);
        double y=driverY+s*108.;
        put(m,s<0?"Instrument shelf left":"Instrument shelf right",Seal,sectionPrism(cheek,y-8.,y+8.));
    }
}

void centreDisplay(Model& m){
    display::install(m);
    // Conceal only the lower tongue, preserve the connector passage.
    auto shoe=roundCorners({{-10.,-112.},{-10.,-136.9},{1.2,-136.9},{3.8,-139.9},
                           {6.,-149.},{6.,-157.},{1.,-158.},{-3.,-141.2},
                           {-27.,-140.},{-27.,-112.}},2.,6);
    auto hem=sectionPrism(shoe,-100.,100.)
        -sectionPrism({{-13.,-109.},{-13.,-137.9},{-23.9,-137.9},{-23.9,-109.}},-96.,96.);
    put(m,"Display console shroud",Black,display::pierce(hem.Rotate(0.,display::pitch,0.).Translate({1621.,0.,829.}),display::Host::Hem));
}

// Common backing inside the pad. Short returns blank the small crescents
// around the display and side outlets without filling the dash volume.
void carrier(Model& m,const Solid& shaft){
    auto silhouette=cappingLine(12.);
    for(auto& p:silhouette){
        if(p.y<771.)p.y-=11.8;
        if(p.y>880.)p.y-=.185*brow(p.x);
    }
    auto back=socket(silhouette,1450.,1459.1)-shaft;
    for(double s:{-1.,1.}){
        double y=s*ducts::spigot(s<0.),b=ducts::halfWidth(s<0.);
        back-=socket(rect(y-b,813.3,y+b,840.7,5.),1449.,1460.);
    }
    put(m,"Brow carrier",Seal,back);
}

double knee(double z){
    return 1544.-109.*sqr((z-692.)/163.)-5.*ease((z-707.)/38.);
}
// A section of rolled knee trim between two offsets. Sample the
// lip and the glovebox off the same longitudinal curve.
Solid kneeSkin(double first,double last,double lo,double hi,double a,double b){
    Poly line;
    for(int i=0;i<=36;i++){
        double z=mix(lo,hi,i/36.);
        line.emplace_back(knee(z)+a,z);
    }
    for(int i=36;i>=0;i--){
        double z=mix(lo,hi,i/36.);
        line.emplace_back(knee(z)+b,z);
    }
    return sectionPrism(line,first,last);
}
void glove(Model& m,const Solid& shaft){
    auto well=roundCorners({{146,733},{601,733},{601,660},{560,538},{159,538}},17.,8);
    auto cut=offset(well,12.);
    auto outer=socket(cut,1250.,1590.);
    auto arch=kneeSkin(-636.,636.,516.,749.,-8.,0.)-shaft-outer;
    auto toe=sectionPrism(roundCorners({{1315,516},{1419,516},{1435,522},
                  {1420,524},{1315,524}},2.,5),-636.,636.);
    // Open-backed shelf for the split climate case. The visible brow,
    // fascia edge and glovebox keep their original registrations.
    auto ledge=sectionPrism(rect(1280.,740.,1531.,749.,2.),-636.,636.)
              -prism(rect(1250.,-141.,1437.,131.,9.,7),738.,14.);
    ledge=ledge-column::ledgeHoles();
    auto recess=rect(-598.,652.,-454.,698.,12.,8);
    put(m,"Lower dashboard",Sill,(arch+toe+ledge)-shaft-outer-socket(recess,1490.,1592.));
    auto pocketLeft=socket(offset(recess,-.8),1516.,1550.)
                   -socket(offset(recess,-4.),1522.,1560.);
    put(m,"Left switch recess",Seal,pocketLeft^kneeSkin(-602.,-450.,648.,702.,-42.,-1.4));
    put(m,"Left switch",Black,fascia(-501.,675.,66.,27.,1522.8,1536.3,6.,3.));

    auto lid=kneeSkin(125.,622.,522.,749.,-8.,0.)^socket(offset(cut,-1.4),1302.,1570.);
    auto mouth=rect(184.,643.,320.,681.,15.,9);
    auto pull=socket(mouth,1470.,1600.);
    put(m,"Glovebox door",Sill,lid-pull);
    // Flared hand pocket through the door. The paddle closes only
    // the inboard part of the opening.
    auto pocket=socket(offset(mouth,-.7),1498.,1552.)
                -socket(offset(mouth,-4.),1503.,1558.);
    auto trim=kneeSkin(178.,327.,640.,689.,-48.,-.7);
    put(m,"Glovebox recess",WheelWell,pocket^trim);
    auto paddle=face(roundCorners({{190.5,650},{264,650},{279,656},{279,673},
                     {264,675},{190.5,674.4}},9.,7),1504.,1541.,3.);
    put(m,"Glovebox release",Black,paddle^kneeSkin(181.,289.,643.,683.,-44.,1.5));
    // An empty tapered tray, open at the back of the removable door.
    // The bin must clear the scroll and the air-filter service door.
    // Keep its toe deep while drawing in the mouth above the scroll.
    auto rake=[](double d){
        return sectionPrism(roundCorners({{1391.+d,525.},{1391.+d,641.-d*.7},
                    {1465.+d,654.-d*.7},{1465.+d,745.},
                    {1555.+d,745.},{1555.+d,525.}},5.,6),130.,631.);
    };
    auto bin=(socket(offset(well,6.),1384.,1554.)^rake(0.))
            -(socket(well,1384.,1559.)^rake(6.));
    put(m,"Glovebox liner",Seal,bin^kneeSkin(126.,618.,520.,750.,-273.,-9.1));
}

// The column, stalks and wheel share one tilted axis. The open sleeve
// passes through both the lower shell and the rail.
void wheel(Model& m,const std::string& name,Mat mat,const Solid& s,const std::string& note=estimate){
    put(m,"Steering "+name,mat,onWheel(s),note);
}
void column(Model& m){
    auto sleeve=rect(-58.,-43.,58.,37.,25.,11);
    auto lip=fascia(driverY,724,139.4,140.4,1517.,1543.,25.2,5.);
    put(m,"Steering collar",Seal,lip-onWheel(socket(offset(sleeve,.85),-391.,-113.)));
    wheel(m,"column",Sill,ringX(sleeve,{{-383.,.94},{-378.,1.},{-210.,1.},{-162.,1.045},
        {-139.,1.06},{-114.,1.06},{-103.,1.02},{-87.,.92},{-83.,.85},{-82.,.72},
        {-88.,.69},{-106.,.87},{-141.,.93},{-210.,.88},{-377.,.88},{-383.,.85}})-column::leverSlot());
    auto boss=ellipse({0.,0.},{39.,34.},48);
    wheel(m,"neck",Seal,ringX(boss,{{-109.,.73},{-81.3,.74},{-80.,1.},
        {-76.,1.06},{-67.,1.12},{-61.,1.27},{-57.,1.42},{-53.,1.45}},P{0.,0.},true)-column::hubSocket());
    for(double s:{-1.,1.}){
        std::string side=s<0?"left ":"right ";
        // Rounded rectangular stalk section, with a shallow rise to a
        // knurled collar and a separate end cap.
        auto axis=[](double y){return P{-126.+.26*(y-62.),7.+.17*(y-62.)};};
        auto stem=[&](const std::string& name,Mat mat,const Poly& points,double ratio,int grip=0){
            Bands bands;
            for(auto p:points){
                auto c=axis(p.x);
                auto& ring=bands.emplace_back();
                int n=grip?72:32;
                for(int i=0;i<n;i++){
                    double a=2*pi*i/n;
                    double r=p.y+(grip&&i%2?.5:0.);
                    ring.emplace_back(c.x+r*std::cos(a)*ratio,p.x,c.y+r*std::sin(a));
                }
            }
            auto shape=loftRings(bands);
            wheel(m,side+name,mat,s<0?mirror(shape):shape);
        };
        stem("stalk",Sill,{{62.2,14.},{66.,15.},{78.,15.},{86.,11.},{96.,10.2},
                           {143.,9.8},{159.,12.},{170.,13.},{174.,13.}},1.27);
        stem("stalk grip",Seal,{{174.7,13.},{177.,15.2},{184.,16.},{201.,16.},{205.,15.5}},1.17);
        stem("stalk collar",Graphite,{{205.6,15.2},{206.7,15.5},{216.,15.5},{217.,15.3}},1.17,1);
        stem("stalk tip",Sill,{{217.6,15.},{223.,15.},{227.,14.9},{229.,13.5},{230.,10.}},1.14);
    }
}

// Grip in the wheel plane, with a rounded lower arc, thicker thumb
// rests and four shallow radial witness grooves at the leather joins.
Solid rim(double clearance){
    Bands loops;
    std::vector<double> angles;
    for(int i=0;i<240;i++)angles.push_back(i*1.5);
    constexpr double join[]{39.,141.,222.,318.};
    for(double a:join)for(double k:{-.65,-.32,-.17,.17,.32,.65})angles.push_back(a+k);
    std::sort(angles.begin(),angles.end());
    for(double a:angles){
        double groove=0.;
        for(double k:join)groove=std::max(groove,ease((.52-std::abs(a-k))/.42));
        double t=a*deg,n=std::sin(t),u=std::cos(t);
        double grip=ease((std::abs(u)-.70)/.25);
        double thumb=std::exp(-sqr((n-.38)/.16));
        double tuck=1.28*groove;
        auto& path=loops.emplace_back();
        for(int i=0;i<40;i++){
            double b=2*pi*i/40.,c=std::cos(b);
            double inside=ease(-c);
            double r=167.+(18.+clearance-tuck)*c-(grip*3.8+thumb*6.)*inside;
            double x=2.+(18.3+2.6*grip+clearance-tuck)*std::sin(b)+4.6*thumb*inside;
            // Ease each junction toward a level seam across the grip.
            double angle=t;
            for(double k:join)
                angle-=ease(1.-std::abs(a-k)/25.)*std::tan(k*deg)*(r-167.)/167.;
            double z=r*std::sin(angle);
            path.emplace_back(x,r*std::cos(angle),z+3.1*ease((-z-144.)/46.));
        }
    }
    return loftRings(loops,false);
}
Poly cushion(){
    return closedSpline(Poly{{0.,59.},{47.,58.},{65.,54.},{74.,42.},{76.,21.},
        {73.,-14.},{66.,-44.},{55.,-59.},{26.,-65.},{-26.,-65.},
        {-55.,-59.},{-66.,-44.},{-73.,-14.},{-76.,21.},{-74.,42.},
        {-65.,54.},{-47.,58.}},6);
}
Poly spokeWindow(){
    return closedSpline(Poly{{-23.,-93.},{23.,-93.},{28.,-98.},{25.,-114.},
                                {17.,-130.},{-15.,-130.},{-25.,-124.},{-29.,-95.}},7);
}
void rimAndSpokes(Model& m){
    wheel(m,"rim",Seal,rim(0.),"370 mm outside diameter from a 2024 European Performance road test. Section and pose estimated");
    auto relief=rim(.8);
    auto hubRear=ringX(cushion(),{{-52.3,.78},{-51.,.84},{-42.,.95},
        {-30.,1.07},{-16.,1.10},{-10.,1.08}},P{0.,0.},true);
    auto arm=face(roundCorners({{37.,27.},{154.,31.},{162.,18.},{159.,-34.},
            {85.,-56.},{60.,-80.},{-60.,-80.},{-85.,-56.},{-159.,-34.},
            {-162.,18.},{-154.,31.},{-37.,27.}},13.,8),-33.,-10.,8.);
    auto lower=face(roundCorners({{-55.,-57.},{55.,-57.},{32.,-156.},
                                 {-32.,-156.}},14.,9),-31.,-10.,6.);
    auto throat=socket(spokeWindow(),-50.,19.);
    wheel(m,"spoke carrier",Sill,((hubRear+arm+lower)-throat)-relief-column::hubSocket());
    auto p=spokeWindow();
    auto taper=closedSpline(Poly{{-50.,-85.5},{50.,-85.5},{46.,-103.},{30.,-145.},
                               {22.,-151.},{-24.,-151.},{-35.,-147.},{-48.,-97.}},6);
    auto leg=face(taper,-9.3,9.5,4.6)-socket(p,-18.,20.);
    wheel(m,"lower spoke",Black,leg-relief);
    wheel(m,"lower inlay",Black,face(offset(p,2.1),10.15,11.9,.76));
}
void boss(Model& m){
    // Padded perimeter blending into a gently dished blank centre.
    wheel(m,"centre",Sill,ringX(cushion(),{{-9.3,.97},{-4.,1.02},{8.,1.035},{16.,1.02},
        {24.,.985},{29.,.94},{32.,.88},{33.,.825},{32.4,.79},{30.,.73},
        {29.,.65},{28.7,.54}},P{0.,0.},true));
    auto edge=openSpline(Poly{{-79.,-47.},{-76.,-49.},{-70.,-64.},{-61.,-73.},
        {-42.,-79.},{0.,-81.},{42.,-79.},{61.,-73.},{70.,-64.},{76.,-49.},{79.,-47.}},6);
    auto trim=stroke(edge,8.4);
    wheel(m,"centre surround",Black,socket(trim,-9.3,14.4));
    Loop line{{15.8,-80.35,-46.06},{15.91,-79.91,-46.51}};
    for(auto p:edge)line.emplace_back(16.,p.x,p.y);
    line.emplace_back(15.91,79.91,-46.51);
    line.emplace_back(15.8,80.35,-46.06);
    wheel(m,"centre bright edge",Chrome,tube(line,1.05,10));
    // Two low, opposed crests with a fine shadow gap.
    auto mark=roundCorners({{.65,.65},{24.,.65},{23.3,2.4},{5.,5.},{2.4,24.},{.65,24.}},1.,4);
    auto half=face(mark,29.18,31.5,.35);
    wheel(m,"insignia",Black,half);
    wheel(m,"insignia lower",Black,half.Rotate(180));
}

// Thumb switches in wheel coordinates. The centre selectors and four
// surrounding faces have their own edges. Recessed symbols share a backing.
void controls(Model& m,double d){
    bool left=d<0;
    auto key=[&](const std::string& title,Mat mat,const Solid& s){
        wheel(m,(left?"left ":"right ")+title,mat,left?mirror(s):s);
    };
    auto a=closedSpline(Poly{{81.,10.},{87.,12.},{113.,11.},{133.,9.},
          {141.,3.},{143.,-8.},{142.,-25.},{136.,-32.},{119.,-36.5},
          {87.,-41.},{82.,-39.},{80.,-19.}},6);
    key("switch base",Black,face(offset(a,1.55),-9.3,12.75,2.6));
    key("control bezel",Chrome,surround(a,13.12,20.,4.15,1.94));
    auto bed=face(offset(a,-.52),13.2,17.61,1.7);
    const P c{115.,-13.2};
    auto cap=face(offset(a,-1.),18.,22.4,1.2);
    auto cut=[&](Poly p){return socket(p,15.,27.);};
    auto disk=[&](double radius){return cut(ellipse(c,{radius,radius},76));};
    auto topHalf=cut(rect(72.,-12.85,111.,17.));
    auto botHalf=cut(rect(72.,-52.,111.,-13.55));
    auto outer=cap-disk(21.76);
    auto inner=cut(rect(70.,-52.,103.,20.));
    auto up=outer^inner^topHalf,down=outer^inner^botHalf;
    auto surroundTrim=face(offset(a,-1.),17.21,22.4,1.2)-disk(21.76)-cut(rect(70.,-52.,103.65,20.));
    key("switch bed",Black,bed+surroundTrim);
    // Glyphs are shallow pockets in the key. A separate light guide
    // forms the visible ink, including the islands within closed rings.
    auto mark=[&](const std::string& title,Solid button,std::vector<Poly> symbols,
                  double y,double z,double w,double h,double x=22.4){
        auto guide=fascia(y,z,w,h,x-2.8,x-.87,.73,.24);
        auto room=fascia(y,z,w+.38,h+.38,x-3.,x-.67,.88,.23);
        auto front=button-room;
        for(auto line:symbols){
            auto inlay=socket(line,x-1.15,x-.085);
            guide+=inlay;
            front-=socket(offset(line,.063),x-1.63,x+.3);
        }
        key(title,Black,front);
        key(title+" legend",Alloy,guide);
    };
    auto bar=[](double y,double z,double w,double h){
        return rect(y-w/2.,z-h/2.,y+w/2.,z+h/2.,.13,3);
    };
    if(left){
        for(int i:{0,1}){
            double z=i?-28.1:2.6;
            std::vector<Poly> glyph{{{88.,z+1.},{88.6,z+2.35},{90.7,z+2.35},{91.4,z+1.},{91.4,z+.38},{88.,z+.38}}};
            glyph.push_back(bar(89.7,z-.63,5.,.73));
            if(i)glyph.push_back(bar(89.7,z-2.36,6.6,.87));
            mark(i?"increase distance":"decrease distance",i?down:up,glyph,89.7,z,8.5,7.2);
        }
    }else{
        mark("voice",up,{{{87.1,-.9},{87.6,1.},{86.8,1.7},{86.6,3.7},{87.6,5.2},{89.35,5.5},
                {90.,4.7},{89.9,3.4},{90.8,2.2},{90.,1.9},{90.,.8},{88.9,.6},{89.3,-1.3}},
                bar(92.68,2.3,2.45,.66),{{91.6,3.88},{93.54,5.35},{94.,4.75},{92.1,3.29}},
                {{91.6,.82},{92.1,1.35},{94.,-.18},{93.54,-.69}}},90.1,2.1,9.24,8.9);
        mark("display mode",down,{stroke({{87.6,-29.},{85.7,-29.},{85.7,-24.9},{91.3,-24.9},{91.3,-26.}},.68),
            stroke({{88.1,-28.5},{88.1,-26.65},{93.7,-26.65},{93.7,-30.7},{88.1,-30.7},{88.1,-29.15}},.65)},
            89.7,-27.8,9.65,8.2);
    }
    // Four lands on the directional pad surround the centre key.
    auto pad=(cap^disk(21.13))-disk(6.71);
    auto arc=[](P p,double r,double lo,double hi,double width){
        Poly path;
        for(int j=0;j<=21;++j)path.push_back(p+polar(r,mix(lo,hi,j/21.)*deg));
        return stroke(path,width);
    };
    for(int i=0;i<4;++i){
        P u=polar(1.,i*pi*.5),v{-u.y,u.x};
        P q=c+u*12.8;
        auto sector=pad^cut({c+u*.53,c+u*32.+v*31.47,c+u*32.-v*31.47});
        std::vector<Poly> glyph;
        std::string title;
        if(i==0||i==2){
            title=left?(i?"Pilot Assist":"left arrow"):(i?"previous":"next");
            glyph.push_back({q+u*1.59,q-u*1.68+v*1.79,q-u*1.68-v*1.79});
            if(!left)glyph.push_back(bar(q.x+u.x*2.43,q.y,.66,3.9));
        }else if(left&&i==1){
            title="resume and increase";
            q.y-=.55;
            glyph={arc(q+P{2.,0.},2.,127.,417.,.68),{q+P{.35,.77},q+P{2.46,1.69},q+P{.88,2.66}},
                bar(q.x-2.52,q.y,3.8,.7),bar(q.x-2.52,q.y, .7,3.7)};
        }else if(left){
            title="reduce speed";
            glyph={bar(q.x,q.y,5.,.94)};
        }else{
            title=i==1?"volume up":"volume down";
            glyph={{q+u*1.83,q-u*1.55+v*1.88,q-u*1.55-v*1.88}};
        }
        mark(title,sector,glyph,q.x,q.y,9.86,7.8);
    }
    auto core=face(ellipse(c,{6.03,6.03},64),18.,23.1,.94);
    if(left){
        auto speed=arc(c+P{0.,-.5},3.71,-25.,205.,.74);
        mark("cruise",core,{speed,stroke({c+P{-.6,-1.},c+P{1.4,1.39}},.92),
             bar(c.x-1.98,c.y-.48,.85,.73),bar(c.x+1.8,c.y-.48,.85,.73)},115.,-12.74,9.7,7.,23.1);
    }else{
        // A through ring needs a dark central insert tied into the guide.
        key("confirm",Black,core-socket(ellipse(c,{3.09,3.09},48),21.15,24.));
        key("confirm legend",Alloy,surround(ellipse(c,{2.24,2.24},48),21.39,22.97,.72,.24));
    }
}

// A short open-backed centre skirt closes the gap to the unmodified
// tunnel. The inclined edges finish under the display shroud.
void stack(Model& m){
    auto cover=roundCorners({{1443.,459.},{1569.,459.},{1569.,691.},{1615.,691.},
          {1601.,742.},{1546.,747.},{1545.,689.},{1529.,616.},{1498.,571.},
          {1443.,518.}},6.,6);
    auto hollow=roundCorners({{1426.,469.},{1561.,469.},{1561.,698.},{1604.,698.},
            {1595.,734.},{1536.,738.},{1536.,690.},{1520.,627.},
            {1481.,578.},{1426.,522.}},5.,5);
    auto skirt=sectionPrism(cover,-87.,87.)-sectionPrism(hollow,-80.,80.);
    put(m,"Lower stack skirt",Seal,display::pierce(skirt-kneeSkin(-126.,126.,514.,754.,-192.,1.2),display::Host::Stack));
    auto wing=roundCorners({{1550.,736.},{1567.,736.},{1663.,663.},{1663.,649.},
                {1602.,584.},{1550.,558.}},12.,8);
    // The front edge of the retained tunnel is rounded in plan.
    auto cheek=roundedPlate(wing,-137.,-131.,2.8).Rotate(90)
        .RefineToLength(24.).Warp([](V& v){v.y-=1.9*ease((1613.-v.x)/47.);});
    put(m,"Display wing left",Seal,mirror(cheek));
    put(m,"Display wing right",Seal,cheek);
    auto shoulder=openSpline(Loop{{1552.,132.9,742.},{1561.,132.9,742.},
            {1569.,133.,742.},{1579.,133.5,734.},{1653.,134.5,677.},{1662.,134.5,668.}},5);
    auto lip=tube(shoulder,3.3,18);
    put(m,"Display wing cap left",Fabric,mirror(lip));
    put(m,"Display wing cap right",Fabric,lip);
}

// Pedal silhouettes are static visual studies only. The backing and
// the tread form separate pieces, with all ribs on a common rubber web.
void feet(Model& m){
    auto pedal=[&](const std::string& name,V base,double tilt,double w,double h,int bars,
                   const Poly& arm,double span){
        auto pose=[&](Solid p){return p.Rotate(0,-tilt,0).Translate(base);};
        auto bend=[&](Solid p){
            return pose(p.RefineToLength(9.).Warp([=](V& v){
                v.x-=sqr(v.z/(h*.5))*(w<h?3.8:1.3)+1.5*sqr(v.y/(w*.5));
            }));
        };
        auto rim=rect(-w*.5,-h*.5,w*.5,h*.5,7.,6);
        put(m,name,Graphite,bend(face(rim,-7.,4.,2.7)));
        std::vector<Solid> ribs{face(offset(rim,-.6),4.7,7.6,1.2)};
        double pitch=(w-15.)/(bars-1);
        for(int j=0;j<bars;j++){
            double y=(j-(bars-1)*.5)*pitch;
            ribs.push_back(fascia(y,0.,.52*pitch,h-10.,7.,10.8,1.9,1.1));
        }
        put(m,name+" ribs",Tyre,bend(unite(ribs)));
        auto swept=sectionPrism(roundCorners(arm,5.,7),base.y-span*.5,base.y+span*.5);
        put(m,name+" arm",Sill,swept-bend(fascia(0.,0.,w+8.,h+8.,-7.9,12.,7.,2.4)));
    };
    pedal("Brake",{1313.,-419.,416.},28.,94.,57.,11,
        {{1312.,403.},{1306.,431.},{1288.,450.},{1284.,468.},{1290.,495.},
         {1302.,505.},{1303.,515.15},{1268.,515.15},{1264.,466.},
         {1268.,442.},{1287.,420.},{1294.,403.}},17.);
    pedal("Accelerator",{1299.,-283.,420.},20.,47.,115.,5,
        {{1296.,404.},{1283.,450.},{1274.,481.},{1274.,495.},{1307.,496.},
         {1307.,515.15},{1262.,515.15},{1253.,492.},{1257.,452.},{1270.,412.}},22.);
    auto rest=roundCorners({{1293.,334.3},{1357.3,334.3},{1286.,515.2},{1273.,515.2}},7.);
    auto wedge=sectionPrism(rest,-581.,-502.)-
        sectionPrism({{1266.,348.},{1344.,348.},{1287.,489.},{1267.,489.}},-575.,-508.);
    put(m,"Footrest support",Seal,wedge);
    auto tread=fascia(0.,0.,76.,161.,0.,4.,8.,1.6);
    for(int j=-3;j<=3;j++)tread+=fascia(9.*j,0.,4.,148.,3.2,6.7,1.7,.95);
    put(m,"Footrest",Tyre,tread.Rotate(0,-21.62,0).Translate({1322.5,-541.5,426.}));
    // Narrow dash-side kick panels follow the wheelhouse turn in the
    // existing opening between the footwell liner and the scuff strip.
    Poly returnEdge;
    for(int i=0;i<=24;i++){
        double z=mix(326.2,515.1,i/24.);
        returnEdge.emplace_back(1268.+17.6*ease((502.-z)/127.),z);
    }
    for(int i=24;i>=0;i--)returnEdge.push_back(returnEdge[i]-P{3.6,0.});
    auto kick=across(returnEdge,513.,602.,14,[](P p,double y){
        return V{p.x-36.*ease((568.-y)/53.),y,p.y};
    });
    put(m,"Left lower dash return",Seal,mirror(kick));
    put(m,"Right lower dash return",Seal,kick);

    // The lower dash is installed in the tilted instrument frame. The toe
    // boards below it belong to the body, with a shelf under the blower.
    // Keep trim, insulator, pedal arms and the two end fillers independent.
    auto trim=[&](std::string n,Mat mat,Solid a){
        put(m,n,mat,a,"Footwell closure study. Hidden contours, access, pedal movement and hardpoints unverified");
    };
    auto felt=roundCorners({{1220.5,469.},{1226.,469.},{1226.,513.},{1243.,520.},
        {1243.,525.},{1219.,525.}},2.2,6);
    trim("Footwell toe insulator",Seal,sectionPrism(felt,-512.,512.));
    trim("Footwell centre return",Sill,sectionPrism(roundCorners({{1244.,517.5},{1432.,517.5},
        {1450.,500.},{1454.,502.},{1435.,524.},{1244.,524.}},2.,5),-131.,131.));
    for(double sign:{-1.,1.}){
        auto side=[&](std::string name,Mat mat,Solid a){
            trim("Footwell "+name+(sign<0?" L":" R"),mat,sign<0?mirror(a):a);
        };
        Poly edge{{1244.,517.},{1349.,517.},{1381.,527.},{1412.,555.},{1452.,586.},
            {1491.,592.},{1522.,592.},{1522.,598.5},{1490.,598.5},{1448.,592.},
            {1408.,561.},{1377.,533.},{1347.,523.},{1244.,523.}};
        auto panel=sectionPrism(roundCorners(edge,6.,7),132.,586.);
        auto lamp=rect(1361.,415.,1375.,458.,3.,6);
        auto hole=prism(lamp,504.,46.);
        side("undertray",Sill,panel-hole);
        auto lens=roundedPlate(rect(1361.9,415.9,1374.1,457.1,2.3,6),-2.,.2,.76)
            .Translate({-1368.,0.,0.}).Rotate(0.,-17.35,0.).Translate({1368.,0.,522.6});
        side("lamp lens",TintedOptic,lens);
        auto bevel=roundedPlate(rect(1359.,413.,1377.,460.,4.,7),-4.2,-2.15,.8)
            -prism(rect(1363.,417.,1373.,456.,1.5,5),-6.,6.);
        side("lamp frame",Black,bevel.Translate({-1368.,0.,0.}).Rotate(0.,-17.35,0.).Translate({1368.,0.,522.6}));
        side("corner pad",Seal,sectionPrism(roundCorners({{1269.,516.},{1291.,516.},{1292.,516.55},
            {1268.,516.55}},.21),512.6,585.));
        side("tunnel shield",Seal,sectionPrism(roundCorners({{1357.,525.5},{1435.,525.5},{1455.,511.},
            {1470.,486.},{1494.,492.},{1505.,594.},{1435.,584.}},5.),126.4,130.8));
        side("outboard finisher",Seal,sectionPrism(roundCorners({{1271.,520.},{1394.,522.},{1450.,556.},
            {1540.,595.},{1540.,615.},{1271.,615.}},7.),586.8,590.8)
            -box({1450.,589.,614.},{257.,10.,44.}));
        side("side panel",Sill,sectionPrism(roundCorners({{1290.,351.},{1478.,351.},{1549.,406.},
            {1526.,586.},{1440.,601.},{1333.,578.},{1278.,516.}},11.,6),591.8,597.8));
    }
}
} // namespace cockpit
void dash(Model& m){
    size_t mounted=m.parts.size();
    auto shaft=cockpit::columnOpening();
    cockpit::frame(m,shaft);
    cockpit::shelf(m);
    cockpit::trim(m);
    cockpit::instruments(m);
    cockpit::centreDisplay(m);
    cockpit::carrier(m,shaft);
    cockpit::glove(m,shaft);
    cockpit::stack(m);
    // Keep the centre and the column mounts rigid. The paired ends
    // share a narrower lateral station inside the A pillar garnish.
    for(size_t i=mounted;i<m.parts.size();++i){
        auto& s=m.parts[i].solid;
        if(m.parts[i].name=="Lower dashboard"){
            // Split before moving the outboard spans. A long shelf
            // triangle must not cross a screw hole at the change in slope.
            for(double side:{-1.,1.}){
                auto [tip,centre]=s.SplitByPlane({0.,side,0.},518.);
                s=centre+tip.Scale({1.,.58,1.}).Translate({0.,side*.42*518.,0.});
            }
        }else if(low(s).y< -518.||high(s).y>518.){
            s=s.Warp([](V& v){
                if(std::abs(v.y)>518.)
                    v.y=std::copysign(518.+(std::abs(v.y)-518.)*.58,v.y);
            });
        }
        s=instrument::fitted(s);
    }
    cockpit::feet(m);
    ducts::add(m,cockpit::padPoint);
}
void steering(Model& m){
    size_t mounted=m.parts.size();
    cockpit::column(m);
    cockpit::rimAndSpokes(m);
    cockpit::boss(m);
    for(double d:{-1.,1.})cockpit::controls(m,d);
    for(size_t i=mounted;i<m.parts.size();++i){
        auto& s=m.parts[i].solid;
        s=instrument::fitted(s);
    }
    column::add(m);
}

} // namespace
Model buildCockpit() {
    Model m;
    addSeats(m);dash(m);steering(m);tunnel::add(m);addCabinLiners(m);addDoorCards(m);overhead::add(m);
    return m;
}
} // namespace p2
