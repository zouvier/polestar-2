#include "console.hpp"
#include "console_loom.hpp"
#include "p2/assembly.hpp"
#include "p2/surface.hpp"
#include <stdexcept>

namespace p2::tunnel {
namespace {
// RH-positive vehicle coordinates. The 2024 dealer photographs show the
// fascia and the case separately. The images establish no mounting datum.
constexpr auto basis="MY24 tunnel study. Photo-derived shape and illustrative seating only";
constexpr auto bays="Removable accessory interface estimated from donor views. Survey the individual car";
constexpr auto mechanism="Visible lid and single study pivot. Dimensions, sliding travel and stops unverified";
// The assembled and loose console views put the aspect closer to 1.13
// than the longer first layout. Width still follows the loose insert.
constexpr double frontCup=2110.,secondCup=2263.;
// Both screws enter from below, through the same thin floor. The small
// display separation keeps each bearing face distinct at float precision.
constexpr double fixingU=20.,caseFloor=-42.,caseInside=-40.6,seatGap=.02;
constexpr std::array fixingV{-56.,-37.};
constexpr auto stripName="Front socket backing strip";
constexpr auto stripStudy="Estimated internal screw seats. Smooth blind bores, no thread or fit data";
// Origin on the open driver's edge, immediately forward of the controls.
// U goes forward under the display and down. V points driver left on LHD.
// Direction checked against installed photos. Pitch and origin are trials.
using Recipe=profile::Recipe;
using Shapes=std::vector<Solid>;

Solid clean(Solid s){
    return s.WithPrecision(5.e-6).RemoveDegenerates().WithPrecision(s.GetPrecision());
}
void put(Model& m,const std::string& name,Mat finish,Solid s,const char* note=basis){
    auto part=clean(s);
    if(part.Decompose().size()!=1)throw std::runtime_error("Separated console part: "+name);
    m.add("Centre console",name,finish,part,Print::Skip,note);
}
Solid seat(Solid s){return s.Rotate(0.,slope,trayYaw).Translate(tray);}
Solid turn(Poly rz,double x,double y=0.,int n=104){
    return revolved(rz,n).Rotate(90.).Translate({x,y,0.});
}
Poly square(double x1,double y1,double x2,double y2,double r=2.){
    return rect(x1,y1,x2,y2,r,7);
}
Solid slab(double a,double b,double half,double lo,double hi,double r,double e){
    return roundedPlate(square(a,-half,b,half,r),lo,hi,e);
}
// A YZ face on the rear tower, outward normal along +X.
Solid back(Poly yz,double a,double b,double r){
    return roundedPlate(yz,a,b,r).Rotate(90.,0.,90.);
}
Solid side(Poly xz,double a,double b,double r){
    return roundedPlate(xz,-b,-a,r).Rotate(90.);
}
Poly flat(Poly p){for(auto& v:p)v.y=-v.y;std::reverse(p.begin(),p.end());return p;}
void level(Recipe& s,Poly p,double a,double b){s.extrude(flat(std::move(p)),a,b);}
void relief(Recipe& s,Poly p,double a,double b){
    s.cut.push_back({profile::Feature::Extrusion,flat(std::move(p)),{},a,b});
}

// Independent turned wall, a loose bottom mat, a rolled rim and the
// rectangular storage box. Only the front well has its own floor.
void wells(std::vector<Piece>& list){
    auto item=[&](std::string name,Mat mat,double x=0.)->Recipe&{
        list.push_back({name,mat,{x,0.,0.},0.,{}});
        return list.back().shape;
    };
    auto& well=item("Cup liner",Seal,frontCup);
    well.turn({{0.,504.},{37.,504.},{40.6,504.6},{43.9,506.8},{45.3,510.},
        {48.7,587.},{48.7,598.},{51.8,598.},{51.8,600.8},{44.85,600.8},
        {44.85,586.},{41.7,512.},{40.5,509.1},{38.5,508.},{0.,508.}},144);
    // Four rectangular windows pass the retaining fingers.
    for(double a:{45.,135.,225.,315.}){
        auto q=square(36.,-7.8,55.,7.8,1.25);
        for(auto& p:q)p=polar(length(p),a*deg+std::atan2(p.y,p.x));
        relief(well,q,534.,588.);
    }
    item("Cup mat",Sill,frontCup).turn({{0.,508.65},{38.6,508.65},{39.42,509.5},
        {39.42,510.35},{38.95,511.05},{37.4,511.05},{37.,510.55},{0.,510.55}},112);
    item("Cup trim",Black,frontCup).turn({{45.,601.45},{49.5,601.45},{49.5,608.5},
        {51.9,608.5},{52.2,609.8},{51.8,610.7},{49.6,611.35},{47.,611.35},
        {45.75,610.75},{45.,609.55}},144);
    auto& box=item("Storage cassette",Graphite);
    level(box,square(2173.,-72.,2335.,72.,23.),481.,618.);
    level(box,square(2170.,-75.,2338.,75.,26.),613.,622.);
    relief(box,square(2177.,-68.,2331.,68.,19.),485.,625.);
    auto& pad=item("Storage liner",Seal);
    level(pad,square(2178.,-67.,2330.,67.,18.2),485.65,488.5);
    // Raised periphery. Only the two long edges carry insert feet.
    level(pad,square(2178.5,-66.5,2329.5,66.5,18.),487.,491.);
    relief(pad,square(2181.,-63.3,2327.,63.3,15.),488.6,494.);
    auto& shell=item("Removable cup frame",Sill,secondCup);
    auto plan=[](double d){
        return roundCorners({{-62.+d,-64.+d},{39.,-64.+d},{65.-d,-62.+d},
          {65.-d,62.-d},{39.,64.-d},{-62.+d,64.-d}},12.,7);
    };
    // The underside of a loose 31694720 shows the sleeve exposed on
    // three sides. A full-depth front divider has a low, closed saddle
    // under the handle notch. Leave room for the insert to lift out.
    level(shell,plan(.3),576.8,580.);
    level(shell,square(-61.7,-63.7,-58.7,63.7,1.15),492.,580.);
    level(shell,square(-60.,-22.4,-33.,22.4,1.5),503.6,577.8);
    shell.bore(profile::axis(46.5,489.,584.),{},144);
    relief(shell,square(-70.,-19.8,-23.,19.8,2.),506.3,586.);
    for(double hand:{-1.,1.}){
        relief(shell,square(-11.,hand*61.-9.,11.,hand*61.+9.,2.),541.,585.);
        level(shell,square(-60.,hand*54.-1.1,-43.,hand*54.+1.1,.6),557.,578.);
        for(double x:{-14.,14.})
            level(shell,square(x-.95,hand*56.-6.2,x+.95,hand*56.+6.2,.5),558.,578.);
    }
    auto& inner=item("Removable cup sleeve",Seal,secondCup);
    inner.turn({{44.,494.},{47.6,494.},{49.6,570.},{49.6,574.3},{46.,574.3},
          {46.,570.}},144);
    relief(inner,square(-65.,-23.3,-26.,23.3,1.7),502.8,579.);
    // Reinforced guide shoulders either side of each exposed finger.
    for(double a:{45.,135.,225.,315.}){
        for(double b:{-9.1,9.1}){
            auto ear=square(46.2,b-1.,53.9,b+1.,.55);
            for(auto& p:ear)p=polar(length(p),a*deg+std::atan2(p.y,p.x));
            level(inner,ear,518.,565.);
        }
        auto q=square(37.,-7.8,57.,7.8,1.25);
        for(auto& p:q)p=polar(length(p),a*deg+std::atan2(p.y,p.x));
        relief(inner,q,508.,558.);
    }
}

// The hub drawing shows an assembled unit. Estimate an internal nut
// strip with its foot against the 1.4 mm floor. A single longitudinal
// rib holds both seats on pitch, clear of the rear terminal.
void backingStrip(Recipe& strip){
    constexpr double foot=caseInside+seatGap,web=foot+1.4;
    // Leave half a millimetre beyond the tip and a floor-thick cap.
    constexpr double stop=foot+6.52,crown=stop+1.4;
    auto [a,b]=fixingV;
    level(strip,square(fixingU-3.1,a-3.2,fixingU+3.1,b+3.2,2.65),foot,web);
    level(strip,square(fixingU-.7,a+1.7,fixingU+.7,b-1.7,.45),web-.5,web+2.4);
    for(double v:fixingV){
        // Turned profiles use XZ for the centre before the tray roll.
        const P axis{fixingU,-v};
        strip.add.push_back({profile::Feature::Turning,
            {{0.,web-.5},{2.96,web-.5},{2.96,web},{2.74,web+.46},
             {2.58,crown-.28},{2.32,crown},{0.,crown}},axis,0.,0.,40});
        strip.bore({{0.,foot-.5},{1.44,foot-.5},{1.44,foot},{1.2,foot+.24},
                    {1.2,stop},{0.,stop}},axis,40);
    }
}

void shelf(std::vector<Piece>& list){
    auto item=[&](std::string name,Mat mat)->Recipe&{
        list.push_back({name,mat,tray,slope,{},90.,trayYaw});
        return list.back().shape;
    };
    auto& seatPan=item("Charging shelf support",Graphite);
    level(seatPan,square(-4.,-90.,166.,90.,6.),-14.,-9.1);
    relief(seatPan,square(9.,-77.,58.,-17.,5.),-16.,-7.);
    // The spare module withdraws through the open underside. Keep a
    // separate frame around its rim rather than covering it with a slab.
    relief(seatPan,square(12.,-12.5,162.,81.,4.),-16.,-7.);
    // Parallel guides, with interruptions for the two visible plug-in ears.
    for(double y:{-88.,88.})level(seatPan,square(-2.,y-1.85,166.,y+1.85,1.),-10.,2.4);
    auto& rubber=item("Charging mat",Seal);
    level(rubber,square(0.,-85.,160.,85.,4.),-8.4,-3.);
    for(double y:{-67.5,67.5})level(rubber,square(157.,y-6.,171.,y+6.,1.5),-8.1,-5.);
    level(rubber,square(.5,-84.5,159.5,84.5,4.),-4.,1.);
    relief(rubber,square(-4.,-9.,153.,74.,4.),-2.8,4.);
    relief(rubber,square(11.,-75.,56.,-19.,4.5),-10.,5.);
    for(double y:{-10.9,75.9})level(rubber,square(15.,y-1.25,154.,y+1.25,1.15),.1,3.8);
    level(rubber,square(154.,-10.9,157.,75.9,1.3),-.2,3.8);
    // The face-down donor shows the rib network under the socket side
    // and a recessed rectangle. Blind reliefs only. No fixing pattern.
    for(int column=0;column<5;column++){
        for(int row=0;row<4-(column%2);row++){
            double y=-73.+17.*row+8.5*(column%2);
            if(column>1&&y>-69.&&y<-19.)continue;
            Poly hex;
            for(int i=0;i<6;i++)hex.push_back(P{76.+16.5*column,y}+polar(9.7,60.*i*deg));
            relief(rubber,hex,-10.,-3.5);
        }
    }
    relief(rubber,square(102.,-62.,153.,-26.,3.),-10.,-5.1);
    for(double u:{17.,136.})for(double y:{12.,68.})
        rubber.bore(profile::axis(5.,-10.,-7.25),{u,-y},40);
    auto& ports=item("Front socket carrier",Black);
    level(ports,square(12.,-74.,55.,-20.,4.),-20.,-3.);
    relief(ports,square(14.5,-71.5,52.5,-22.5,3.),-22.,-6.1);
    // The two USB-C receptacles run across the tray. The one beside
    // the grip has the white media surround in the 2024 donor.
    for(double y:{-58.,-36.}){
        relief(ports,square(24.2,y-6.45,30.8,y+6.45,3.21),-9.,0.);
        // A pair of slightly recessed, individually outlined seats.
        relief(ports,square(17.,y-10.5,36.4,y+10.5,3.9),-4.3,0.);
    }
    // 32389379 shell seen with a 2024 tray. Plate thickness, clearances,
    // clip engagement and the connector profile have not been measured.
    auto& ret=item("Charging module bezel",Graphite);
    level(ret,square(17.,-9.3,159.5,78.,5.),-12.9,-9.15);
    relief(ret,square(20.,-6.8,157.,75.5,3.4),-14.,-8.);
    level(ret,square(14.5,25.,18.8,44.,1.5),-12.,-9.15);
    level(ret,square(23.,-11.5,42.,-8.,.95),-12.1,-9.15);
    relief(ret,square(25.,-17.5,44.,-5.,1.),-14.,-8.);
    auto& lid=item("Charging module lid",Sill);
    level(lid,square(21.,-6.,156.,74.7,3.),-11.1,-9.05);
    auto& shell=item("Charging module enclosure",Black);
    level(shell,square(21.6,-5.35,155.4,74.,2.8),-20.6,-11.7);
    relief(shell,square(23.2,-3.75,153.8,72.4,1.8),-19.05,-10.);
    relief(shell,square(19.,23.8,25.3,44.9,.8),-18.7,-11.);
    auto& panel=item("Charging module backplate",Graphite);
    level(panel,square(24.,-3.,153.,71.7,2.4),-21.35,-21.);
    // External USB block. The raised socket hood on its rear face and
    // two screws are visible from below with the shelf removed.
    auto& usb=item("Front socket housing",Alloy);
    level(usb,square(15.,-70.5,40.5,-23.5,1.9),caseFloor,-20.7);
    relief(usb,square(16.35,-69.15,39.15,-24.85,1.3),caseInside,-20.);
    usb.bore(profile::axis(4.7,-44.,-39.),{31.,34.},40);
    for(double v:fixingV)usb.bore(profile::axis(1.37,-44.,-39.),{fixingU,-v},32);
    backingStrip(item(stripName,Graphite));
    auto& plates=item("Cup deck",Sill);
    // Use installed coordinates for this horizontal frame.
    list.back().origin={};list.back().tilt=list.back().yaw=0.;
    level(plates,square(2031.,-80.,2375.,80.,20.),601.5,607.8);
    relief(plates,square(2171.,-73.4,2337.,73.4,24.),597.,611.);
    plates.bore(profile::axis(50.5,599.,612.),{frontCup,0.},144);
}

void grips(std::vector<Piece>& list){
    for(int cup=0;cup<2;cup++)for(int i=0;i<4;i++){
        // Four bowed fingers in independent reliefs. No spring response.
        double top=cup?557.:587., bottom=cup?509.:535.;
        double offset=cup?1.2:0.;
        Poly bow=roundCorners({{48.,top},{49.7,top-3.},{48.9,top-12.},{39.7,top-23.},
            {38.6,top-30.},{46.8,bottom+1.55},{44.,bottom},{36.1,top-30.},
            {36.9,top-22.},{46.5,top-9.},{46.,top}},2.,5);
        for(auto& p:bow)p.x+=offset;
        std::string title=cup?"Removable cup grip ":"Fixed cup grip ";
        Recipe grip;
        grip.extrude(bow,-6.9,6.9);
        if(cup){
            // An exposed return wire winds around the small crosshead.
            grip.extrude(square(40.4,534.,55.7,536.8,1.05),-2.05,2.05);
            grip.pin(1.28,-7.32,7.32,{54.4,535.4},40);
        }
        list.push_back({title+std::to_string(i+1),Graphite,{cup?secondCup:frontCup,0.,0.},
                        0.,std::move(grip),0.,45.+90.*i});
    }
    for(int hand:{-1,1}){
        Recipe release;
        release.extrude(square(-10.,564.,10.,579.,1.8),59.3,65.8);
        release.extrude(square(-6.,567.,6.,573.,1.8),64.,67.2);
        release.extrude(square(-8.,576.5,8.,579.4,1.35),52.75,61.05);
        release.extrude(square(-6.,578.,6.,580.45,.9),55.4,57.2);
        release.cut.push_back({profile::Feature::Extrusion,
            square(-6.8,569.,6.8,573.9,1.),{},56.,62.});
        list.push_back({hand>0?"Cup release R":"Cup release L",Graphite,{secondCup,0.,0.},
                       0.,std::move(release),0.,hand>0?0.:180.});
    }
}

void wireDetails(Model& m){
    // Detached insert, underside. One continuous bent wire per finger.
    // Turns and seats indicate appearance only, with no preload model.
    std::vector<V> path{{49.75,6.85,517.},{51.85,6.85,526.}};
    for(int i=0;i<=44;i++){
        double a=pi+i*pi/11.;
        path.emplace_back(54.4+2.55*std::cos(a),6.85-3.35*i/44.,535.4-2.55*std::sin(a));
    }
    path.emplace_back(51.85,2.45,547.4);
    path.emplace_back(51.85,2.1,548.1);
    path.emplace_back(51.85,1.3,548.36);
    for(size_t i=path.size();i>0;--i){
        auto v=path[i-1];
        path.emplace_back(v.x,-v.y,v.z);
    }
    auto clip=tube(path,.46,10);
    for(int i=0;i<4;i++)
        put(m,"Removable cup wire "+std::to_string(i+1),Alloy,
            clip.Rotate(0.,0.,45.+90.*i).Translate({secondCup,0.,0.}),bays);
}

// Sweep along the tunnel. The deck flange and the pocket bezel are
// evaluated on the same waist as the body skin.
double waist(double x){
    return 117.-14.*ease((x-1670.)/315.)-17.*ease((x-1960.)/203.)
           +2.*ease((x-2245.)/130.)-4.*ease((x-2405.)/106.);
}
double undercut(double x){
    return 14.*ease((x-1625.)/141.)*ease((2072.-x)/160.);
}
double shellWidth(double x){return waist(x)-undercut(x);}
// The visible horizontal flank seam drops aft, passing the opening
// above the map pocket, before levelling out around the cup and lid.
double join(double x){
    return mix(737.-.081*(x-1900.),695.5,ease((x-2047.)/43.));
}
double crest(double x){
    return 822.-.167*(x-1900.)-14.*ease((x-1995.)/117.);
}
V caseTray(){return tray-caseOffset;}
double bridgeHeight(double x){
    double bed=caseTray().z+.5+std::min(0.,x-caseTray().x)*std::tan(slope*deg);
    double fascia=panelDatum.z-19.8+(panelDatum.x-x)*std::tan(deckRise*deg);
    return mix(bed,fascia,ease((x-caseTray().x)/16.));
}
// The upper return spreads around the screen. The storage pocket and
// the lower rim keep their own stations below this flare.
double flare(double x){return ease((1824.-x)/51.);}
double bridgeWidth(double x){return waist(x)+9.1*flare(x);}
double marginAt(double x){
    const double u=dialSketch.x+(x-panelDatum.x+2.33)/(panelScale*std::cos(deckRise*deg));
    return mix(91.85+17.3*flare(x),selectorWidth(u)*panelScale+2.45,ease((x-1838.)/38.));
}
std::vector<double> stations(double a,double b){
    int n=int(std::ceil((b-a)/4.6));
    std::vector<double> xs;
    for(int i=0;i<=n;i++)xs.push_back(mix(a,b,double(i)/n));
    return xs;
}
template<class F> Solid sweep(double a,double b,F shape){
    Bands loops;
    for(double x:stations(a,b)){
        auto& row=loops.emplace_back();
        for(P p:shape(x))row.push_back({x,p.x,p.y});
    }
    return loftRings(loops);
}
void handed(Model& m,const std::string& name,Mat mat,Solid part,const char* note=basis){
    put(m,name+" R",mat,part,note);
    put(m,name+" L",mat,mirror(part),note);
}
// Stamp the pocket back and lip with a common plan on the curved wall.
// A shallow return behind the rim passes through an actual side aperture.
Poly pocket(double d,int hand){
    double x=hand==1?0.:4.;
    // The opening follows the rising lower seam of the upholstered rail.
    // Its return and the rear pad share the same stations as the aperture.
    return roundCorners({{1713.+x+d,653.-.35*d},{1799.+x+d,718.-d},
         {1976.-d,708.-d},{2022.-d,679.-.25*d},{1998.-d,610.+d},
         {1751.+x+d,598.+d}},32.-d*.55,9);
}
Solid wrap(const Solid& s){
    return s.RefineToLength(15.).Warp([](V& p){p.y+=shellWidth(p.x);});
}
// The polished switch panel sits inside a U-shaped strip. Keep its rear
// corners tangent to both sides and use the same rebate on the two rails.
constexpr double returnX=2055.;
struct Facing {
    double start,width,inner,outer;
};
Facing facing(double x){
    x=std::min(x,returnX);
    double a=marginAt(x);
    double z=crest(x),d=std::min(z-7.,bridgeHeight(x));
    double t=ease((x-1995.)/(returnX-1995.));
    return {a+.8,std::min(19.,bridgeWidth(x)-a-4.7),
            mix(std::max(z-19.,d+4.5),765.25,t),mix(z+.55,774.65,t)};
}
Solid selectorInlay(){
    Bands rows;
    auto ring=[&](P inside,P normal,Facing section){
        auto& points=rows.emplace_back();
        for(P p:rect(0.,-2.35,section.width,0.,.72,6)){
            P xy=inside+normal*p.x;
            double z=mix(section.inner,section.outer,p.x/section.width);
            points.push_back({xy.x,xy.y,z+p.y});
        }
    };
    for(int i=0;i<=128;i++){
        double x=mix(1675.,returnX,i/128.);
        auto f=facing(x);
        ring({x,f.start},{0.,1.},f);
    }
    auto end=facing(returnX);
    double r=30.,y=end.start-r;
    for(int i=1;i<=24;i++){
        auto n=polar(1.,pi*.5*(1.-i/24.));
        ring(P{returnX,y}+n*r,n,end);
    }
    size_t middle=rows.size();
    ring({returnX+r,0.},{1.,0.},end);
    for(size_t i=middle;i>0;i--){
        auto row=rows[i-1];
        for(auto& p:row)p.y=-p.y;
        rows.push_back(std::move(row));
    }
    return loftRings(rows);
}
// The connector above the forward cup follows the same rounded U as
// the edge of the veneer. Offset it underneath the rolled lip. Cutting
// a straight transverse slot here leaves daylight behind the corners.
Solid rebateTool(){
    double y=facing(returnX).start-30.;
    Bands sections;
    for(const P rz:Poly{{28.3,761.4},{30.3,761.78},{49.5,771.28},
                          {49.68,771.7},{49.76,772.2},{49.9,781.}}){
        std::vector<V> row{{returnX,-y-rz.x,rz.y}};
        for(int i=1;i<=24;i++){
            auto n=polar(rz.x,pi*.5*(i/24.-1.));
            row.emplace_back(returnX+n.x,n.y-y,rz.y);
        }
        for(int i=0;i<=24;i++){
            auto n=polar(rz.x,pi*.5*i/24.);
            row.emplace_back(returnX+n.x,n.y+y,rz.y);
        }
        sections.emplace_back(std::move(row));
    }
    return loftRings(sections);
}
// The narrower case loses height at its side walls. Retain the duct
// section, floor fastenings and seat of the floor pan at carpet level.
constexpr double rise=-caseOffset.z;
void tunnelSides(Model& m){
    auto bottom=sweep(1571.,2505.,[](double x){
        double b=shellWidth(x)-8.;
        return rect(-b,448.4,b,452.,1.55,5);
    });
    auto plen=prism(roundCorners({{1602.,-72.},{1680.,-34.},{1980.,-29.},{2110.,-43.},
       {2321.,-40.},{2382.,-32.},{2382.,32.},{2321.,40.},{2110.,43.},{1980.,29.},
       {1680.,34.},{1602.,72.}},18.,6),442.,21.);
    put(m,"Tunnel",Sill,(bottom-plen).Translate({0.,0.,rise}));
    // A shallow open duct under the tray. Cross sections remain hollow.
    auto width=[](double x){
        return 35.+33.*ease((1698.-x)/113.)+9.*ease((x-1935.)/143.)-7.*ease((x-2297.)/84.);
    };
    auto under=sweep(1571.,2451.,[&](double x){
        double b=width(x);return rect(-b,453.,b,478.,6.5,7);
    });
    auto core=sweep(1569.,2453.,[&](double x){
        double b=width(x)-2.8;return rect(-b,455.8,b,475.2,4.,7);
    });
    put(m,"Tunnel air duct",WheelWell,(under-core).Translate({0.,0.,rise}));
    for(int hand:{-1,1}){
        auto name=[&](std::string what){return what+(hand>0?" R":" L");};
        auto orient=[&](const Solid& s){return hand>0?s:mirror(s);};
        auto shell=sweep(1665.,2502.,[](double x){
            double w=shellWidth(x),t=join(x);
            double u=waist(x);
            return roundCorners({{w-7.,449.+rise},{w-2.,449.+rise},{w+1.,464.+rise},{w+2.,511.},
                {w+1.5,t-16.},{u+.5,t-4.},{u-.5,t},{u-5.,t},{u-5.,t-2.},
                {w-3.7,t-13.},{w-3.6,511.},{w-4.,466.+rise}},1.7,4);
        });
        put(m,name("Tunnel cheek"),Sill,orient(shell-sectionPrism(pocket(5.,hand),38.,143.)));
        auto pan=side(pocket(6.7,hand),-34.,4.,6.);
        auto lip=side(pocket(-2.,hand),3.65,6.5,1.3);
        auto throat=side(pocket(13.5,hand),-29.8,19.,3.6);
        auto full=wrap((pan+lip)-throat);
        put(m,name("Tunnel pocket"),Graphite,orient(full),bays);
        auto inlay=wrap(side(pocket(22.5,hand),-29.1,-27.3,.8));
        put(m,name("Pocket back"),Seal,orient(inlay),bays);
    }
    // Split shoulders rise toward the tablet, exposing the beveled ledge
    // around the sloping tray and the narrower moving selector.
    auto trim=sweep(1665.,2080.,[](double x){
        double w=bridgeWidth(x),flank=waist(x);
        double a=marginAt(x),base=a-18.4*flare(x);
        double z=crest(x),f=join(x)+1.24;
        double d=bridgeHeight(x);
        d=std::min(z-7.,d);
        auto head=facing(x);
        double edge=head.start+head.width;
        double high=head.outer-3.75,low=head.inner-3.75;
        return roundCorners({{flank-1.,f},{flank+1.,f+6.},{w+1.3,high-3.5},
                   {w-1.,head.outer},{edge+.9,head.outer},{edge+.55,high},
                   {head.start,low},{a,low-.25},{base,d-7.},{base+3.,d-6.5},
                   {a+3.7-1.95*flare(x),low-4.1},{edge-2.+1.35*flare(x),high-4.6},{w-4.5,high-4.7},{flank-5.,f}},.74,5);
    });
    handed(m,"Console buttress",Fabric,trim);
    put(m,"Selector surround",LightAsh,selectorInlay());
    // Narrow folded returns behind the tray and switch panel.
    auto rim=sweep(1662.,2079.,[](double x){
        double a=marginAt(x)-.9-17.3*flare(x);
        double h=bridgeHeight(x)-7.5-3.7*(1.-ease((x-caseTray().x)/22.));
        return rect(a,h-9.,a+4.,h-.7,1.,4);
    });
    handed(m,"Bridge guide",Graphite,rim);
    // A raised return on the tunnel. The inner cup is recessed below
    // the end of the switch panel, with the near edge inside the scoop.
    // The sliding pad carries a low front flange along both sides of
    // the opening. Finish the steep part of the return ahead of the
    // pad at full extension. Track both faces of the rolled wall.
    auto crown=[](double x){
        return 774.65-50.65*ease((x-2102.)/44.)-13.75*ease((x-2157.)/43.);
    };
    auto bridge=sweep(2080.6,2200.,[&](double x){
        double w=waist(x)-.86;
        double z=crown(x);
        return rect(-w,join(x)+1.24,w,z,5.2,8);
    });
    auto rolled=Solid::Cylinder(104.,52.8,66.8,{160}).Translate({2175.,0.,694.});
    // The return is hollow. Leave a narrow flange along the edge of
    // the cup recess and remove the web underneath the cap.
    auto space=sweep(2085.2,2196.,[&](double x){
        double w=waist(x)-5.56;
        double z=std::min(756.,crown(x+3.75)-4.8);
        return rect(-w,670.,w,z,3.25,6);
    });
    auto cupGuard=Solid::Cylinder(106.,56.7,70.7,{160}).Translate({2175.,0.,693.});
    auto relief=rebateTool();
    auto skirt=(bridge-rolled)-(space-cupGuard)-relief-box({2166.,0.,687.65},{141.4,199.,32.});
    auto cap=slab(2132.,2233.,85.1,703.65,710.,6.,2.5);
    put(m,"Console surround",Fabric,(skirt+cap)-rolled);
    // Return ledge between the sidewalls and the stepped storage box.
    auto liner=slab(2169.,2375.,81.,608.7,622.,11.,2.9);
    auto hole=slab(2168.9,2339.1,76.3,605.,633.,26.,2.5);
    // Tie the rear deck into two shoulders beside the hinge recess.
    auto land=slab(2342.,2378.,41.,617.8,627.,5.,1.35);
    put(m,"Storage rim",Sill,(liner-hole-land).Translate(cupMount));
    put(m,"Console hinge apron",Seal,slab(2343.,2374.9,40.,618.6,622.,4.,1.1).Translate(cupMount));
    auto sill=sweep(2096.,2439.,[](double x){return rect(80.9,696.5,waist(x)-.2,702.65,1.5,4);});
    handed(m,"Deck rail",Graphite,sill);
}

void sockets(Model& m){
    for(int hand:{-1,1}){
        const double y=-47.+13.*hand, v=-47.+11.*hand;
        auto name=[&](std::string key){return "Charging "+key+(hand>0?" inner":" outer");};
        auto bed=roundedPlate(square(17.45,v-10.05,35.95,v+10.05,3.55),-3.94,-3.23,.24)
               -prism(square(24.,v-6.55,31.,v+6.55,3.4),-5.,3.);
        put(m,name("socket trim"),Sill,seat(bed),bays);
        auto socket=roundedPlate(square(25.25,v-5.18,29.75,v+5.18,2.2),-17.,-3.65,.28)
                -prism(square(25.72,v-4.71,29.28,v+4.71,1.73),-15.7,17.);
        put(m,name("socket"),Chrome,seat(socket),bays);
        auto tongue=roundedPlate(square(27.08,v-3.25,27.92,v+3.25,.32),-15.,-4.65,.18);
        put(m,name("contact"),Seal,seat(tongue),bays);
        auto rim=prism(square(24.58,v-6.,30.42,v+6.,2.84),-5.9,2.52)
             -prism(square(25.,v-5.51,30.,v+5.51,2.49),-6.2,3.3);
        put(m,name("socket rim"),hand>0?PlaqueWhite:Black,seat(rim),bays);
        // Only the flat cap swings. The rear strip, shoulders and pin
        // stay put. This axis approximates the fold of a supple cover.
        auto axle=[](double r,double a,double b){return cylinderY(r,a,b,usbU,usbH,36);};
        auto strip=roundedPlate(square(47.15,-12.5,53.7,12.5,1.4),-2.25,.62,.43);
        for(double a:{-11.55,7.55}){
            auto ear=roundedPlate(square(45.,a,48.6,a+4.,.48),-2.08,.36,.17);
            strip=strip+ear+axle(1.53,a,a+4.);
        }
        auto bore=axle(.91,-13.,13.);
        put(m,name("hinge"),Seal,seat((strip-bore).Translate({0.,y,0.})),bays);
        put(m,name("pivot"),Graphite,seat(axle(.64,y-11.9,y+11.9)),bays);
        auto lid=roundedPlate(square(14.2,-12.55,42.94,12.55,2.35),-2.42,.81,.59);
        auto shoulder=roundedPlate(square(40.,-7.,45.,7.,.63),-2.,.36,.18);
        auto flap=(lid+shoulder+axle(1.5,-7.,7.))-bore;
        // Moulded perimeter reveal on the underside, shown when open.
        auto well=prism(square(15.7,-11.1,41.45,11.1,1.82),-2.9,1.6);
        Poly crossLine={{16.1,-.48},{27.6,-.48},{27.6,-9.35},{28.32,-9.35},
                       {28.32,-.48},{41.1,-.48},{41.1,.35},{31.5,.35},
                       {31.5,9.74},{30.83,9.74},{30.83,.35},{16.1,.35}};
        flap=(flap-well)+prism(crossLine,-1.84,.7);
        put(m,name("cover"),Sill,seat(flap.Translate({0.,y,0.})),bays);
    }
    auto collar=turn({{3.35,-47.6},{5.7,-47.6},{5.7,-42.6},{4.22,-42.6},
                       {4.22,-39.6},{3.35,-39.6}},31.,-34.,48);
    put(m,"Front socket rear ferrule",Seal,seat(collar),bays);
    auto core=turn({{0.,-46.8},{1.2,-46.8},{1.2,-44.5},{2.75,-44.5},{2.75,-38.},{0.,-38.}},31.,-34.,40);
    put(m,"Front socket rear terminal",Alloy,seat(core),bays);
    // Reference the underside of the head. Keep the original shank
    // length, shoulder, bevel and hex recess together as one rigid part.
    for(double y:fixingV){
        auto fastener=turn({{0.,-1.56},{2.29,-1.56},{2.51,-1.18},{2.51,0.},
                            {1.,0.},{1.,7.44},{0.,7.44}},fixingU,y,36);
        auto socket=Solid::Cylinder(1.25,1.,1.,{6}).Translate({fixingU,y,-1.86});
        put(m,y< -45.?"Front socket housing screw outer":"Front socket housing screw inner",
            Graphite,seat((fastener-socket).Translate({0.,0.,caseFloor-seatGap})),stripStudy);
    }
}
void chargingModule(Model& m){
    // Short locating tabs on both sides of the backplate are visible
    // on the detached unit. The closed connector is a form reference.
    for(double y:{-5.35,74.}){
        const bool left=y>0.;
        auto edge=left?1.:-1.;
        auto foot=roundedPlate(square(31.,-1.45,54.,1.45,.65),-17.7,-14.1,.43);
        auto neck=roundedPlate(square(36.,-1.25,49.,1.25,.56),-18.6,-13.45,.38);
        auto foot2=foot+neck;
        put(m,left?"Charging module spring L":"Charging module spring R",
            Graphite,seat(foot2.Translate({0.,y+edge*1.95,0.})),bays);
    }
    auto hood=roundedPlate(square(16.,24.45,26.9,44.25,1.22),-18.25,-13.3,.51)
              -roundedPlate(square(14.,25.86,24.87,42.84,.86),-17.21,-14.15,.35);
    put(m,"Charging module header",Sill,seat(hood),bays);
    auto card=roundedPlate(square(17.5,26.7,23.95,42.,.42),-15.69,-15.04,.18);
    put(m,"Charging module keyway",Seal,seat(card),bays);
    auto edge=roundedPlate(square(136.,4.,151.,67.,1.5),-21.87,-21.64,.06);
    put(m,"Charging module label",Seal,seat(edge),bays);
}
void phone(Model& m){
    sockets(m);
    chargingModule(m);
    // Nine rows of six points surround a recessed pad marking. The
    // pitch is registered to photos, not an assumption of phone size.
    Shapes dots{roundedPlate(square(3.,-7.4,151.,72.4,4.),-2.15,-1.,.48)};
    for(int i=0;i<9;i++)for(int j=0;j<6;j++){
        double x=20.25+15.75*i,y=-4.5+15.*j;
        dots.push_back(Solid::Cylinder(.85,.79,.47,{16}).Translate({x,y,-1.26}));
    }
    put(m,"Phone ledge",Graphite,seat(unite(dots)),bays);
    const V centre{28.,33.,0.};
    auto rim=turn({{0.,-.86},{6.55,-.86},{6.55,-.19},{6.15,-.19},{6.15,-.67},{0.,-.67}},0.);
    for(double r:{4.48,5.49}){
        auto arc=turn({{r-.18,-.8},{r+.18,-.8},{r+.18,-.2},{r-.18,-.2}},0.);
        rim=rim+(arc-box({0.,0.,-.4},{12.,5.15,2.}));
    }
    put(m,"Phone outline",Sill,seat(rim.Translate(centre)),bays);
    auto icon=roundedPlate(square(-3.98,-1.93,3.85,1.93,.4),-.51,-.06,.09)
          +roundedPlate(square(3.49,-.79,4.29,.79,.24),-.49,-.08,.08);
    // Indented cell and coil motif. The underside is continuous.
    auto coil=turn({{1.02,-.33},{1.43,-.33},{1.43,.1},{1.02,.1}},0.);
    auto tail=prism({{2.35,.11},{-1.4,.11},{-1.4,.46},{-2.36,.46},{-2.36,-.46},{2.35,-.46}},-.31,.7);
    icon=icon-(coil+tail);
    put(m,"Phone symbol",Sill,seat(icon.Translate(centre)),bays);
}

void selectorBase(Model& m){
    auto dial=[](double margin,double lo,double hi){
        auto strip=slab(1772.-margin,1793.+margin,65.+margin,lo,hi,6.,1.15);
        auto drum=Solid::Cylinder(hi-lo,(21.8+margin)/panelScale,(21.8+margin)/panelScale,{80}).Translate({1782.5,0.,lo});
        return strip+drum;
    };
    auto cell=[](double d,double a,double b){
        return slab(1838.-d,1943.+d,32.+d,a,b,13.+d,1.3);
    };
    // The fascia has two real holes, four short bosses and a lower perimeter.
    auto top=roundedPlate(panelEdge(),597.,603.,1.9)-dial(1.,590.,610.)-cell(1.,590.,610.);
    put(m,"Selector panel",Black,top);
    selectorFrame(m);
    auto base=dial(.0,581.,604.);
    auto face=dial(-1.1,589.,607.);
    put(m,"Audio switch rim",Chrome,(base-face)-Solid::Cylinder(32.,18.7/panelScale,18.7/panelScale,{80}).Translate({1782.5,0.,577.}));
    // In the LHD cabin both demisters are passenger-side of the knob.
    auto key=roundedPlate(square(1774.1,20.,1790.9,62.7,3.8),590.,603.,1.3);
    key=key-Solid::Cylinder(35.,21.8/panelScale,21.8/panelScale,{88}).Translate({1782.5,0.,579.});
    put(m,"Hazard key",Black,mirror(key));
    put(m,"Windscreen demister key",Black,key^box({1782.,30.,596.},{28.,22.3,19.}));
    put(m,"Rear demister key",Black,key^box({1782.,53.5,596.},{28.,23.25,19.}));
    // Luminous key legends. The three arrow tails continue into the
    // return of each outline to keep one watertight legend per key.
    for(bool rear:{false,true}){
        auto rim=[&](double d,double z){
            Poly shape=rear?rect(-4.1+d,-5.75+d,4.1-d,5.75-d,.77,5):
                roundCorners({{-2.35+d,-6.68+d},{-3.69+d,-4.},{-4.4+d,0.},
                    {-3.69+d,4.},{-2.35+d,6.68-d},{4.26-d,4.31-d},
                    {3.51-d,0.},{4.26-d,-4.31+d}},.46,5);
            return prism(shape,z,.52);
        };
        auto mark=rim(0.,603.36)-rim(.87,603.18)-rim(.87,603.57);
        for(double y:{-2.75,0.,2.75}){
            auto arrow=roundCorners({{3.75,-.3},{2.04,-.36},{.3,-.68},{-.52,-.49},{-.52,-1.06},
                                     {-2.26,0.},{-.52,1.06},{-.52,.23},{.31,.11},{2.1,.39},{3.75,.3}},.09);
            mark=mark+prism(arrow,603.365,.494).Translate({0.,y,0.});
        }
        put(m,rear?"Rear demister legend":"Windscreen demister legend",Led,
              mark.Translate({1782.5,rear?52.2:31.8,0.}));
    }
    auto triangle=[](double r,double z){
        Poly p;
        for(int i=0;i<3;i++)p.push_back(P{1782.5,-43.}+polar(r,pi+2.*pi*i/3));
        return prism(roundCorners(p,.65,4),z,2.);
    };
    auto trianglePlate=(triangle(7.6,603.48)-triangle(4.75,603.15))^box({1782.,-43.,603.87},{24.,24.,.7});
    put(m,"Hazard triangle",Red,trianglePlate);
    // Raise the face relative to the fascia while keeping the skirt
    // seated in the bezel. Register the upper black rim to the dot field.
    constexpr double lift=-.4;
    put(m,"Knob skirt",Chrome,turn({{14.4,584.},{17.7,584.},{17.7,603.},
        {18.8,606.},{18.8,618.4+lift},{17.7,619.7+lift},{16.2,619.7+lift},{15.9,615.+lift},
        {14.4,614.+lift}},1782.5));
    put(m,"Knob",Black,turn({{0.,611.},{13.65,611.},{13.65,615.},
        {15.15,616.},{15.15,620.1},{14.25,621.},{0.,621.}},1782.5).Translate({0.,0.,lift}));
    auto play=prism(roundCorners({{1778.4,-5.45},{1782.5,1.03},{1786.6,-5.45}},.48),621.4,.36)
             -prism(roundCorners({{1780.07,-4.48},{1782.5,-.65},{1784.93,-4.48}},.33),621.21,.9);
    put(m,"Knob mark",Led,play.Translate({0.,0.,lift}));
    for(double y:{2.16,4.75}){
        auto bar=roundedPlate(square(1778.5,y-.88,1786.5,y+.88,.73),621.4,621.76,.095);
        put(m,y<3.?"Knob pause inner":"Knob pause outer",Led,
            (bar-prism(square(1779.14,y-.27,1785.86,y+.27,.21),621.1,1.)).Translate({0.,0.,lift}));
    }
    // Slim cassette and bright front lip stepped into the piano finish.
    put(m,"Shift bezel",Black,cell(0.,579.,604.1)-cell(-1.35,590.,607.));
    auto island=cell(-2.2,590.8,605.2)-slab(1844.,1909.,24.4,598.,608.,9.,1.)
                  -roundedPlate(square(1911.,-26.,1937.,-.6,4.),596.,610.,.6);
    put(m,"Shift gate",Black,island);
    auto button=square(1911.8,-25.2,1936.2,-1.4,3.8);
    put(m,"Park key",Graphite,roundedPlate(button,596.8,605.5,1.1));
}
// The hand opening faces the occupants, with its mouth tipped upward.
// Its inner throat and rear bright lip are independent closed returns.
Solid bow(Poly contour,const Poly& stations){
    Bands loops;
    for(auto p:stations){
        auto& row=loops.emplace_back();
        for(auto yz:contour){
            yz*=p.y;
            row.push_back({p.x-.40*yz.y,yz.x,646.65+.75*yz.y});
        }
    }
    return loftRings(loops,false);
}
void shifter(Model& m){
    Poly shape=roundCorners({{-19.,-33.},{19.,-33.},{34.,-10.5},{30.,29.},
                      {22.,34.},{-22.,34.},{-30.,29.},{-34.,-10.5}},6.7,8);
    auto shell=bow(shape,{{1849.,.72},{1849.,.84},{1849.8,.93},{1852.,.982},
         {1855.,1.},{1882.,1.},{1886.,.975},{1888.,.945},{1889.,.91},{1889.,.854},
         {1884.,.84},{1856.,.84},{1855.,.72}});
    auto stem=Solid::Hull({slab(1847.,1906.,21.8,599.,608.,6.,2.),
                    slab(1869.,1895.,16.,617.,620.85,4.,1.2)});
    put(m,"Shift boot",Seal,stem);
    put(m,"Hollow gear selector",SlateTrim,shell);
    auto inside=bow(shape,{{1856.7,.68},{1856.7,.816},{1887.,.816},{1887.,.671},
          {1860.,.643},{1857.,.65}});
    put(m,"Selector throat",Black,inside);
    put(m,"Selector cap",Black,bow(shape,{{1887.65,.675},{1887.65,.817},{1889.5,.82},
         {1890.3,.807},{1890.6,.748},{1889.7,.684}}));
    auto sign=[](double x,double y,double r){
        Poly p;
        for(int i=0;i<8;++i)p.push_back(P{x,y}+polar(i%2?r*.25:r,i*pi/4.));
        return p;
    };
    // Emblem on the lower inside wall, kept clear of the grip.
    put(m,"Selector light",Led,prism(sign(1880.,0.,7.),631.55,.46));
    // Small reliefs on the existing buttons, no simulated display state.
    auto line=[](char mark,double y){
        Shapes ink;
        auto stroke=[&](double u,double v,double w,double h){
            ink.push_back(roundedPlate(square(u,v,u+w,v+h,.13),0.,.38,.105));
        };
        if(mark=='P'||mark=='R'||mark=='D'){
            stroke(-2.5,-3.,.78,6.);
            stroke(-2.35,2.2,4.,.8);
            stroke(1.,mark=='D'?-2.5:-.15,.78,2.75+(mark=='D'?2.25:0.));
            stroke(-2.3,mark=='D'?-3.:-.45,3.85,.78);
            if(mark=='R'){
                auto leg=roundedPlate(square(-.35,-3.45,.4,.25,.2),0.,.38,.11);
                ink.push_back(leg.Rotate(0.,0.,34.5).Translate({.0,-.14,0.}));
            }
        }else{
            stroke(-2.35,-3.,.8,6.);
            stroke(1.5,-3.,.8,6.);
            ink.push_back(roundedPlate(square(-.42,-3.35,.42,3.35,.2),0.,.38,.1).Rotate(0.,0.,33.));
        }
        return unite(ink).Scale(mark=='P'?V{1.,1.,1.}:V{.823,.75,1.}).Rotate(0.,0.,90.).Translate({1924.,y,mark=='P'?605.91:605.61});
    };
    put(m,"Park letter",Led,line('P',-13.));
    // The PRND window reads front-to-back beside the square park key.
    for(int i=0;i<3;i++)
        put(m,std::string("Gear mark ")+"RND"[i],Led,
            line("RND"[i],13.2).Translate({6.3*(i-1),0.,0.}));
}

// One transverse hinge. The fixed cheeks have real through bores, and
// the centre barrel belongs to the tongue. A pair of recessed guide
// slots retains the sliding portion throughout the study stroke.
void armrest(Model& m){
    const auto x=lidSketch.x,z=lidSketch.z;
    auto sleeve=[&](double r,double a,double b){return cylinderY(r,a,b,x,z,80);};
    auto strut=side(roundCorners({{2378.,623.6},{2413.,623.6},{2406.,650.},
            {2389.,656.},{2378.,644.}},3.2,7),28.,51.,1.6);
    auto clevis=(strut+sleeve(13.6,27.5,51.5))-sleeve(7.4,25.,53.);
    handed(m,"Lid support",Graphite,clevis,mechanism);
    put(m,"Lid spindle",Chrome,sleeve(6.6,-55.,55.),mechanism);
    auto cap=(sleeve(10.5,52.2,57.8)-sleeve(7.35,51.,55.7));
    handed(m,"Lid spindle cover",Sill,cap,mechanism);
    auto floor=slab(2376.,2440.,82.1,601.4,622.7,8.,3.8);
    auto vent=slab(2384.,2448.,52.,589.,640.,8.,3.);
    auto bridge=slab(2376.,2439.,80.,616.,622.7,7.,2.);
    put(m,"Lid sill",Sill,(floor-vent)+bridge,mechanism);
    auto pad=slab(2183.,2369.,65.,624.15,631.6,13.,2.65);
    auto runner=sectionPrism(roundCorners({{2341.,624.76},{2379.,624.76},{2397.,634.},
                    {2398.,646.},{2383.,647.},{2374.,631.21},{2341.,631.21}},2.,6),-24.,24.);
    auto tongue=((pad+runner+sleeve(14.,-26.6,26.6))-sleeve(7.35,-29.,29.));
    auto channel=slab(2208.,2340.,36.,620.,627.8,5.,2.);
    auto notch=slab(2176.,2196.,14.,612.,637.,2.,1.);
    for(double s:{-1.,1.}){
        auto slot=roundCorners({{-7.,625.55},{7.,625.55},{7.,629.95},{4.1,629.95},
             {4.1,636.},{-4.1,636.},{-4.1,629.95},{-7.,629.95}},.46,5);
        notch+=back(slot,2177.,2347.,.2).Translate({0.,s*50.,0.});
    }
    put(m,"Armrest lid tongue",Seal,tongue-channel-notch,mechanism);
    auto glide=roundedPlate(square(2214.,-33.,2337.,33.,6.),623.4,627.1,1.);
    put(m,"Armrest lid slide",Graphite,glide,mechanism);
    auto keel=roundedPlate(square(2196.,68.,2350.,74.,2.65),625.,631.6,1.15);
    handed(m,"Armrest lid wear strip",Graphite,keel,mechanism);
    auto latch=side(roundCorners({{2171.,615.},{2179.,615.},{2184.,620.},
        {2184.,622.},{2180.,622.},{2180.,628.},{2181.,631.6},{2168.,631.6}},1.5,5),-12.,12.,.3);
    put(m,"Armrest lid catch",Black,latch.Translate({12.,0.,0.}),mechanism);
    // The pad overhang has a concave front edge, visible when lifted.
    // Crosswise crown rolls off into the lower seam along both sides.
    auto scallop=[](V& p){
        p.x+=18.*ease((2215.-p.x)/65.)*sqr(clamp(1.-sqr(p.y/83.)));
    };
    auto base=slab(2148.,2368.,85.,632.45,642.25,24.,4.2)
            -slab(2174.,2353.,70.,636.5,652.,19.,2.);
    auto carrier=base.RefineToLength(13.).Warp(scallop);
    put(m,"Armrest",Sill,carrier,mechanism);
    Bands cushion;
    for(P q:Poly{{9.,643.1},{5.,643.5},{2.,645.8},{.5,649.},{0.,652.},{.1,664.},
              {1.5,670.},{4.8,677.},{10.,682.},{17.,684.},{25.,684.6},{32.,684.9}}){
        auto& row=cushion.emplace_back();
        double d=q.x;
        auto outline=rect(2147.+d,-88.+d,2369.-d,88.-d,24.-d*.52,10);
        for(P a:outline)row.emplace_back(a.x,a.y,q.y);
    }
    auto foam=loftRings(cushion).RefineToLength(11.).Warp([&](V& p){
        scallop(p);
        p.z+=ease((p.z-646.)/38.)*(6.5*(1.-sqr(p.y/88.))-4.2*ease((p.x-2310.)/62.));
    });
    put(m,"Armrest insert",Fabric,foam,mechanism);
    auto button=roundedPlate(square(-23.,632.5,23.,641.,4.),2158.,2162.6,1.5);
    put(m,"Armrest lid button",Black,button.Rotate(90.,0.,90.),mechanism);
}

// Open elbow between the floor duct and the two tall rear outlets.
void riser(Model& m){
    auto shell=side(roundCorners({{2387.,358.+rise},{2414.,358.+rise},{2425.,379.+rise},{2425.,523.},
        {2440.,529.},{2440.,600.},{2405.,600.},{2387.,545.}},5.,5),-38.,38.,3.);
    auto core=side(roundCorners({{2379.,361.+rise},{2412.,361.+rise},{2421.,380.+rise},{2421.,525.},
        {2448.,532.},{2448.,596.},{2408.,596.},{2391.,543.},{2391.,380.+rise},{2379.,380.+rise}},
        3.,6),-34.8,34.8,1.35);
    put(m,"Tunnel outlet elbow",WheelWell,shell-core);
    // Outer skin turns onto the back face around two through cutouts.
    auto tail=back(square(-82.,353.9+rise,82.,622.5,18.),2438.,2494.,13.5);
    auto inside=back(square(-78.,358.+rise,78.,618.4,14.),2418.,2489.8,10.);
    auto top=back(square(-73.5,518.,73.5,612.6,13.),2434.,2513.,2.);
    auto lower=back(square(-58.,456.5,58.,509.,10.),2434.,2508.,1.);
    put(m,"Rear console cowl",Sill,tail-inside-top-lower);
    // Side rails close the narrow gaps where the rolled cap meets the skirt.
    auto pillar=side(roundCorners({{2437.95,371.+rise},{2459.,371.+rise},{2459.,605.},{2441.,605.},
                                  {2437.95,598.}},3.,6),73.55,76.8,1.3);
    handed(m,"Outlet side return",Sill,pillar);
    auto palette=back(square(-72.65,518.8,72.65,611.8,12.4),2440.8,2495.3,7.);
    auto voidbox=back(square(-68.6,522.8,68.6,607.8,9.5),2434.,2489.,3.5);
    auto opening=[](double y,double d){
        return back(square(y-23.-d,525.8-d,y+23.+d,604.8+d,9.+d),2464.,2507.,2.1);
    };
    put(m,"Rear vents",Graphite,palette-voidbox-opening(35.,0.)-opening(-35.,0.));
    auto crown=back(square(-71.,520.,71.,610.6,11.),2496.05,2498.1,1.);
    auto hole=back(square(-67.7,523.5,67.7,607.1,9.),2494.,2500.,.8);
    put(m,"Outlet piping",Sill,crown-hole);
    auto lining=back(square(12.8,526.6,57.2,604.,8.2),2462.,2498.9,3.);
    auto inner=back(square(16.,530.2,54.,600.4,6.),2455.,2504.,4.);
    handed(m,"Outlet well",Black,lining-inner);
    for(int i=0;i<7;i++){
        double z=536.+9.7*i;
        auto blade=back(square(17.5,z-1.05,52.5,z+1.05,.9),2466.,2480.,.68);
        handed(m,"Rear vent vane "+std::to_string(i+1),Seal,blade);
    }
    auto stem=back(square(27.4,533.,42.6,597.,5.5),2481.,2497.,2.5);
    auto corePin=Solid::Cylinder(24.,6.,6.,{56}).Rotate(0.,90.).Translate({2479.,35.,566.});
    handed(m,"Outlet slide",Black,stem-corePin);
    auto frame=back(square(25.4,532.,44.6,598.6,6.7),2497.8,2501.,1.45)
                 -back(square(28.15,535.5,41.85,595.1,4.9),2494.,2504.,.8);
    handed(m,"Outlet bright lip",Chrome,frame);
    auto knob=turn({{0.,2481.},{4.7,2481.},{5.2,2482.},{5.2,2502.},{9.4,2503.},
        {9.8,2510.},{9.,2511.5},{7.5,2512.},{0.,2512.}},0.,0.,64)
        .Rotate(0.,90.).Translate({0.,35.,566.});
    handed(m,"Outlet thumbwheel",Alloy,knob);
    auto dial=turn({{8.5,2503.4},{10.35,2503.4},{10.95,2504.2},{10.95,2509.1},
                     {10.4,2510.},{8.5,2510.}},0.,0.,64);
    auto ring=(dial-Solid::Cylinder(22.,10.27,10.27,{64}).Translate({0.,0.,2498.}))
        .Rotate(0.,90.).Translate({0.,35.,566.});
    handed(m,"Outlet dial edge",Graphite,ring);
}

// The round cap and the two seat keys below the outlets are different
// features. USB-C mouths remain separate behind the installed cap.
void rearSockets(Model& m){
    auto basin=back(square(-57.05,457.4,57.05,508.,9.),2455.,2493.6,5.);
    auto bowl=back(square(-53.,461.,53.,504.1,6.),2459.2,2501.,4.);
    auto seat=back(square(-4.,471.,44.,494.,3.1),2450.,2466.,1.);
    auto circle=[](double r,double a,double b){
        return Solid::Cylinder(b-a,r,r,{72}).Rotate(0.,90.).Translate({a,-28.,482.5});
    };
    put(m,"Rear socket recess",Seal,basin-bowl-seat-circle(18.5,2451.,2466.));
    auto mount=circle(17.8,2441.,2467.)-circle(15.,2436.,2463.6);
    auto lip=circle(18.9,2462.,2465.);
    for(double z:{476.6,488.4}){
        auto slot=back(square(-33.1,z-2.2,-22.9,z+2.2,2.),2455.,2471.,1.);
        mount=mount-slot;
        lip=lip-back(square(-35.3,z-4.25,-20.7,z+4.25,3.3),2456.,2470.,.85);
        auto edge=back(square(-34.6,z-3.6,-21.4,z+3.6,3.15),2450.,2462.8,.5)
                    -back(square(-33.6,z-2.7,-22.4,z+2.7,2.5),2448.,2465.,1.);
        bool upper=z>482.;
        put(m,upper?"Rear USB upper":"Rear USB lower",Chrome,edge);
        put(m,upper?"Rear port tongue upper":"Rear port tongue lower",Graphite,
            back(square(-31.,z-.45,-25.,z+.45,.35),2452.,2462.2,.16));
    }
    put(m,"Rear port module",Black,mount+lip);
    put(m,"Rear socket cover",Sill,back(ellipse({-28.,482.5},{18.4,18.4},72),2467.8,2473.,2.1));
    auto tab=back(square(-37.,478.,-19.,487.,2.),2473.6,2475.,.6);
    put(m,"Rear socket tab",Seal,tab);
    auto keys=back(square(-3.25,471.75,43.25,493.25,2.45),2434.,2468.,1.6);
    auto aperture=[](double y){
        return back(square(y-10.4,473.,y+10.4,492.,1.6),2450.,2476.,.9);
    };
    put(m,"Seat heater surround",Black,keys-aperture(9.)-aperture(31.));
    for(double y:{9.,31.}){
        auto key=back(square(y-9.74,473.6,y+9.74,491.4,1.35),2450.75,2471.,.95);
        std::string suffix=y<20.?" L":" R";
        put(m,"Seat heater key"+suffix,Graphite,key);
        Shapes seatLines={back(roundCorners({{y-5.2,485.4},{y-4.4,485.4},{y-2.45,478.75},
            {y+4.6,478.75},{y+4.6,478.},{y-3.,478.}},.23,3),2471.5,2471.95,.1)};
        for(int i=-1;i<=1;i++){
            double k=y+.8+2.4*i;
            seatLines.push_back(back(roundCorners({{k-.45,478.4},{k,480.2},{k-.65,481.4},
                {k+.1,483.1},{k+.8,483.1},{k,481.4},{k+.6,480.3},{k+.25,478.4}},.16,3),2471.52,2471.91,.06));
        }
        put(m,"Seat heater relief"+suffix,Alloy,unite(seatLines));
        for(int i=0;i<3;i++){
            double k=y+4.55*(i-1);
            put(m,"Heater lens "+std::to_string(i+1)+suffix,Black,
                back(square(k-1.75,487.7,k+1.75,489.1,.45),2471.5,2472.08,.20));
        }
    }
}

// A fixed shroud wraps the two stationary hinge cheeks. Its open centre
// clears the sliding tongue and the rotating barrel guard.
void hingeTrim(Model& m){
    auto roof=roundCorners({{2372.8,623.65},{2372.8,649.},{2377.,660.},
         {2388.,667.},{2406.,667.},{2440.,660.},{2464.,649.},
         {2486.,623.65}},9.,9);
    auto wrap=side(roof,-80.8,80.8,1.6);
    auto throat=sectionPrism(roundCorners({{2377.,608.},{2377.,646.},{2382.,658.},
         {2394.,662.8},{2407.,662.5},{2438.,656.},{2460.,645.},
         {2478.,623.7},{2478.,608.}},6.,7),-75.8,75.8);
    auto recess=slab(2364.,2412.,28.2,604.,678.,1.,.8);
    auto crescent=cylinderY(15.25,-59.,59.,lidSketch.x,lidSketch.z);
    put(m,"Hinge shroud",Sill,wrap-throat-recess-crescent,mechanism);
    auto face=cylinderY(18.,-25.7,25.7,lidSketch.x,lidSketch.z)
           -cylinderY(14.9,-27.,27.,lidSketch.x,lidSketch.z);
    auto notch=sectionPrism({{2363.,610.},{2404.,610.},{2404.,635.},
              {2376.,655.},{2363.,654.}},-28.,28.);
    put(m,"Armrest lid barrel guard",Black,face-notch,mechanism);
    auto rail=side(roundCorners({{2169.,608.7},{2374.,608.7},{2374.,620.5},
              {2365.,628.5},{2183.,628.5}},5.7,7),82.,87.,.8);
    handed(m,"Storage side fillet",Sill,rail,mechanism);
}
void saddles(Model& m){
    // The underside shows the route from a wide entry to a narrow duct.
    // Saddle stations are illustrative, no mounting pattern.
    for(int i=0;i<3;i++){
        double x=std::array{1731.,1975.,2206.}[i];
        double r=std::array{37.,39.,46.}[i];
        double z=i==2?480.2:486.;
        auto arch=roundCorners({{-r-19.,452.9},{-r,452.9},{-r,479.},
                   {r,479.},{r,452.9},{r+19.,452.9},{r+19.,457.5},
                   {r+5.,457.5},{r+5.,z},{-r-5.,z},{-r-5.,457.5},
                   {-r-19.,457.5}},1.9,5);
        put(m,"Tunnel duct saddle "+std::to_string(i+1),Graphite,
            prism(arch,x-10.,20.).Rotate(90.,0.,90.));
    }
}
} // namespace

std::vector<Piece> profiles(){
    std::vector<Piece> parts;
    wells(parts);
    grips(parts);
    for(int sign:{-1,1}){
        Recipe shoe;
        shoe.extrude(roundCorners({{-6.3,626.21},{6.3,626.21},{6.3,629.31},
                     {3.4,629.31},{3.4,631.8},{-3.4,631.8},{-3.4,629.31},{-6.3,629.31}},
                     .42,5),2195.,2341.);
        parts.push_back({sign>0?"Armrest runner R":"Armrest runner L",Graphite,
                         {0.,sign*50.,0.},0.,std::move(shoe),0.,-90.});
    }
    for(auto& piece:parts)piece.origin+=cupShift;
    shelf(parts);
    // The cup rail belongs to the rear cassette.
    parts.back().origin+=cupShift;
    selectorDetails(parts);
    return parts;
}

bool onInsert(std::string_view name){
    return name.starts_with("Removable cup ")||name.starts_with("Cup release ");
}
bool onSlide(std::string_view name){
    return name=="Armrest"||name=="Armrest insert"||name.starts_with("Armrest runner ")||
           name=="Armrest lid button";
}
bool onLid(std::string_view name){
    return name.starts_with("Armrest lid ")&&!onSlide(name);
}
void add(Model& m){
    for(const auto& p:profiles()){
        auto s=profile::mesh(p.shape).Rotate(p.roll,p.tilt,p.yaw).Translate(p.origin);
        put(m,p.name,p.material,s,p.name==stripName?stripStudy:bays);
    }

    Model rear;
    wireDetails(rear);
    riser(rear);
    hingeTrim(rear);
    rearSockets(rear);
    armrest(rear);
    for(auto& part:rear.parts)part.solid=part.solid.Translate(cupShift);
    m.append(rear);

    phone(m);
    // Local sketches share one rigid plane up to the cup-holder break.
    Model controls;
    selectorBase(controls);
    const size_t faceCount=controls.parts.size();
    shifter(controls);
    for(size_t i=0;i<controls.parts.size();i++){
        auto& part=controls.parts[i];
        auto flat=part.solid;
        if(!part.name.starts_with("Knob")){
            // Register the entire cassette to the loose-unit photos. The
            // height of the projecting lever comes from a separate view.
            const double height=i<faceCount?panelScale:1.;
            V about{dialSketch.x,0.,603.};
            flat=flat.Translate(-about).Scale({panelScale,panelScale,height}).Translate(about);
        }
        part.solid=flat.Translate(-dialSketch).Rotate(0.,deckRise,0.).Translate(dialCentre);
    }
    m.append(controls);
    Model housing;
    tunnelSides(housing);
    Model floor;
    saddles(floor);
    for(auto& p:floor.parts)p.solid=p.solid.Translate({caseOffset.x,0.,0.});
    m.append(floor);
    for(auto& p:housing.parts)p.solid=p.solid.Translate(caseOffset);
    m.append(housing);
    loom::append(m);
}
Json writePhone(const fs::path& dir,const PhoneBlock& q){
    if(!std::isfinite(q.length)||!std::isfinite(q.width)||!std::isfinite(q.thickness)||
       !std::isfinite(q.radius)||q.length<20.||q.length>320.||q.width<10.||q.width>220.||
       q.thickness<1.||q.thickness>60.||q.radius<.3||q.radius+.1>=.5*std::min(q.width,q.length))
        throw std::invalid_argument("Invalid phone study size or corner radius");
    fs::create_directories(dir);
    const auto body=roundedPlate(rect(0.,0.,q.length,q.width,q.radius,12),0.,q.thickness,
                                 std::min({.74,q.thickness*.28,q.radius*.62}));
    const double v=33.-.5*q.width;
    // Feed the leading edge below the screen from aft of the dial.
    // The earlier vertical approach crossed the display shroud.
    const V start{-167.,v,45.},land{-12.,v,.4},end{4.,v,.4};
    const auto u=V{-std::cos(slope*deg),0.,-std::sin(slope*deg)};
    const auto left=V{0.,-1.,0.},normal=cross(u,left);
    auto point=[&](V a){return tray+a.x*u+a.y*left+a.z*normal;};
    auto xyz=[](V a){return Json::array({a.x,a.y,a.z});};
    auto sweep=[&](V a,V b){
        std::vector<V> stock;
        for(auto root:{a,b})for(double x:{0.,q.length})
            for(double y:{0.,q.width})for(double z:{0.,q.thickness})
                stock.push_back(point(root+V{x,y,z}));
        return Solid::Hull(stock);
    };
    // A separate, conservative solid for each straight leg. A single
    // convex hull through the bend would test a path the gauge never takes.
    writeStlChecked(dir/"approach.stl",seat(body.Translate(start)));
    writeStlChecked(dir/"landed.stl",seat(body.Translate(land)));
    writeStlChecked(dir/"installed.stl",seat(body.Translate(end)));
    writeStlChecked(dir/"lowering.stl",sweep(start,land));
    writeStlChecked(dir/"slide.stl",sweep(land,end));
    writeStlChecked(dir/"block.stl",body);
    write3mf(dir/"block.3mf",body,1.,true);
    Json data={{"units","mm"},{"fit_verified",false},{"size_mm",{q.length,q.width,q.thickness}},
       {"corner_mm",q.radius},{"tray_origin_mm",xyz(tray)},{"forward",xyz(u)},
       {"left",xyz(left)},{"normal",xyz(normal)},{"pitch_down_deg",slope},
       {"path_mm",Json::array({xyz(point(start)),xyz(point(land)),xyz(point(end))})},
       {"moves",Json::array({Json{{"stl","approach.stl"},{"travel_mm",xyz(point(land)-point(start))}},
                           Json{{"stl","landed.stl"},{"travel_mm",xyz(point(end)-point(land))}}})},
       {"basis","Virtual rounded block for the LHD tray. No camera bump or coil. Both sweep files bound the entire unrounded box on a straight translation. Check them independently with p2 clearance."}};
    writeJson(dir/"path.json",data);
    return data;
}
} // namespace p2::tunnel
