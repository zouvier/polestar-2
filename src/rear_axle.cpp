#include "rear_axle.hpp"
#include "p2/shocks.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace p2 {
namespace {
// Exterior reconstruction from the MY24 623657 donor series. Registration,
// section sizes and hardware are local hypotheses in the project frame.
using std::string;
using Pieces=std::vector<Solid>;
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
constexpr double wheelX=Car::rear,wheelZ=Car::centerZ;
constexpr auto casting="Inferred from MY24 32346389 photographs. No measured interfaces";
constexpr auto joint="Visual joint only. Axis, size and engagement unverified";
constexpr auto shape="Form estimated from donor arm and supplier illustrations. No fit data";
constexpr auto frontRail="Rear cradle front crossmember";
constexpr auto backRail="Rear cradle rear crossmember";
constexpr auto rightRail="Rear cradle wing R";
constexpr auto leftRail="Rear cradle wing L";

V outer(bool aft){return aft?V{3857.,472.,380.}:V{3369.,472.,355.};}
// The eye on each side follows the independently drawn rear drive.
V inner(bool left){return left?V{3697.,-322.,428.}:V{3694.,322.,451.};}
constexpr V crossSeat{3361.,155.,302.};
// Static section of the rear bar bracket. Frame X is the screw axis.
// Only the nominal fastener envelope has a catalogue basis. The pocket,
// bearing lands and closed end are estimates in this casting.
constexpr V barSeat{3294.,313.,289.};
constexpr double earOffset=32.,headSeat=14.,shoulderRoot=22.,tabSeat=34.;
constexpr double screwLength=30.,endOfSocket=headSeat+screwLength+2.5;
struct Station {double s,lo,hi,base,top;};
using Stations=std::vector<Station>;

// A pair of tensor faces. Each control row spans the width of the casting.
// Roll the two long edges and pull the ends back to the seat pads.
BodyPanel section(const string& name,const Stations& path,bool across){
    Patch top{name+" crown",{},false},bottom{name+" return",{},false};
    for(auto [s,lo,hi,base,cap]:path){
        Loop up,down;
        double width=hi-lo,r=std::min(10.,width*.15);
        double end=std::min(s-path.front().s,path.back().s-s);
        for(P p:Poly{{0.,1.},{.23*r,.41},{r,.07},{.28*width,0.},{.68*width,0.},
                      {width-r,.07},{width-.23*r,.41},{width,1.}}){
            double edge=8.*p.y+4.*clamp(1.-end/8.);
            V a=across?V{hi-p.x,s,0.}:V{s,lo+p.x,0.};
            up.push_back(a+(cap-edge)*Z);
            down.push_back(a+(base+edge)*Z);
        }
        top.poles.emplace_back(std::move(up));
        bottom.poles.emplace_back(std::move(down));
    }
    return {name,closeSheet(std::move(top),std::move(bottom))};
}
BodyPanel bridge(bool aft){
    // The wide scalloped apron, loop end and inboard spring pivots occur
    // together on the same member. The opposite beam has the two ports.
    Stations half=aft?Stations{
        {0,3841,3938,245,320},{55,3832,3939,238,320},{99,3818,3939,231,321},
        {155,3812,3938,229,321},{214,3812,3934,232,321},{249,3812,3926,235,322},
        {295,3812,3917,241,320},{327,3812,3910,251,323},{355,3812,3906,269,344},
        {390,3812,3902,316,399},{416,3806,3902,329,411},{462,3804,3903,338,419},
        {495,3808,3904,338,419},{510,3819,3895,338,417},{519,3837,3875,342,413},
        {521,3849,3866,344,410}}
        :Stations{
        {0,3305,3402,239,360},{69,3309,3398,237,359},{120,3312,3412,238,360},
        {165,3315,3416,237,360},{220,3317,3406,241,360},{256,3318,3415,242,360},{278,3320,3417,239,361},
        {319,3321,3417,240,366},{351,3321,3417,246,370},{377,3320,3417,260,374},
        {399,3319,3417,284,381},{438,3319,3417,306,389},{467,3320,3417,307,391},
        {496,3323,3415,308,391},{513,3333,3407,311,389},{519,3351,3388,313,387},
        {521,3359,3378,315,385}};
    Stations full;
    for(auto i=half.rbegin();i!=half.rend()&&i->s>0.;++i){
        full.push_back(*i);full.back().s*=-1.;
    }
    full.insert(full.end(),half.begin(),half.end());
    return section(aft?backRail:frontRail,full,true);
}
BodyPanel wing(bool left){
    // Raised yoke over the halfshaft window. Ahead of the opening, two
    // smaller lugs locate the transverse links. The lower edge sweeps up
    // to leave the long spring carrier an unobstructed path underneath.
    const double h=inner(left).z;
    auto p=section(left?leftRail:rightRail,{
        {3418.5,230,382,254,364},{3427,259,377,253,373},{3445,281,365,251,393},
        {3470,283,364,246,408},{3518,286,359,248,423},{3552,288,355,251,431},
        {3600,288,355,253,435},{3638,284,359,252,439},{3656,284,361,270,h+36},
        {3678,283,365,286,h+57},{3696,283,365,291,h+61},{3726,283,364,293,h+56},
        {3750,283,364,293,h+19},{3774,278,362,292,353},{3799,269,363,287,332},
        {3810.5,245,362,279,319}},false);
    if(left)for(auto& face:p.faces){
        face.flip=!face.flip;
        for(auto& row:face.poles)for(auto& point:row)point=mirrorY(point);
    }
    return p;
}
// Bore exits on almost tangent surfaces create very short triangles.
Solid cleaned(const Solid& s){
    return s.WithPrecision(4.0e-7).RemoveDegenerates().WithPrecision(s.GetPrecision());
}
} // namespace

std::vector<BodyPanel> rearCarrier(){
    return {wing(false),wing(true),bridge(false),bridge(true)};
}

namespace aft {
Solid mesh(const BodyPanel& panel){
    return cleaned(openings::pierce(adaptiveBand(panel.faces,.065),panel.name));
}
void holes(const string& name,std::vector<openings::Hole>& out){
    if(name==rightRail||name==leftRail){
        bool left=name==leftRail;
        out.push_back({{wheelX,left?-322.:322.,wheelZ},Y,69.,72.,96});
        out.push_back({inner(left),Y,42.,71.,80});
        out.push_back({{3497.,left?-323.:323.,330.},Z,12.,151.});
        for(double x:{3542.,3632.})
            out.push_back({{x,left?-322.:322.,440.},Z,4.9,22.});
        return;
    }
    if(name!=frontRail&&name!=backRail)return;
    bool back=name==backRail;
    if(back)out.push_back({{3905.,0.,273.},Z,15.,81.});
    for(double d:{-1.,1.}){
        V a=outer(back);a.y*=d;
        out.push_back({a,Z,37.,90.,72});
        if(back){
            out.push_back({{3859.,d*400.,354.},Z,11.8,106.});
            out.push_back({{3844.,d*94.,278.},Z,13.,84.});
        }else{
            for(double sign:{-1.,1.}){
                V p{barSeat.x,d*barSeat.y,barSeat.z+sign*earOffset};
                // Recess and blind receiver use the same tools in mesh and CAD.
                auto recess=[&](double radius,double end){
                    double half=(end-shoulderRoot)*.5;
                    out.push_back({p+X*(end-half),X,radius,half,64});
                };
                recess(9.3,tabSeat);
                recess(5.2,endOfSocket);
            }
            V c=crossSeat;c.y*=d;
            out.push_back({c,X,40.,74.,72});
            out.push_back({{3367.,d*269.,310.},Z,12.,101.});
            out.push_back({{3362.,d*411.,345.},Z,13.,87.});
            out.push_back({{3349.,d*91.,268.},Z,8.7,65.});
        }
    }
}
void slots(const string& name,std::vector<openings::Slot>& out){
    if(name==frontRail){
        for(double d:{-1.,1.}){
            out.push_back({{{3360.,d*45.,294.},X},rect(-33.,-27.,33.,27.,16.,5),-70.,75.});
            out.push_back({{{3360.,d*371.,324.},Z},rect(-18.,-11.,18.,11.,9.,4),-99.,97.});
            out.push_back({{{3365.,d*163.,248.},Z},rect(-21.,-46.,21.,46.,14.,5),-38.,9.});
        }
    }
    if(name==backRail){
        for(double d:{-1.,1.}){
            out.push_back({{{3869.,d*68.,282.},X},rect(-40.,-14.,40.,14.,12.,5),-74.,87.});
            out.push_back({{{3858.,d*310.,284.},Z},rect(-22.,-10.,22.,10.,9.,4),-73.,97.});
            // Recess the casting around the lower lugs, retaining a
            // short transverse web and triangular rib on the outer side.
            out.push_back({{{3865.,d*162.,223.},Z},rect(-39.,-32.,4.,32.,9.,4),-15.,49.});
            out.push_back({{{3865.,d*162.,223.},Z},rect(14.,-32.,56.,32.,9.,4),-15.,40.});
            out.push_back({{{3865.,d*232.,223.},Z},roundCorners(
                {{-36.,-26.*d},{38.,-20.*d},{-29.,30.*d}},7.,4),-15.,45.});
        }
    }
}

// Estimated outboard centres in vehicle coordinates. Both the integral
// cheeks in knuckles.cpp and the separate links consume these same seats.
V bladeSeat(bool high){return high?V{3440.,654.75,353.}:V{3447.,654.75,254.};}
V outerLink(bool high){return high?V{3504.,694.,475.}:V{3478.,690.,301.};}
} // namespace aft


namespace {
using Basis=manifold::mat3x4;
Basis axis(V p,V direction){
    V n=normalize(direction);
    V i=std::abs(n.x)>.93?Y:X;
    V k=normalize(cross(i,n));
    return {cross(n,k),n,k,p};
}
Solid ring(const Poly& p,int samples=56){return revolved(p,samples);}
Solid tubeWall(double innerR,double outerR,double a,double b,int samples=56){
    return ring({{innerR,a},{outerR,a},{outerR,b},{innerR,b}},samples);
}
Solid pad(Poly outline,double a,double b,double bevel=1.35){
    return roundedPlate(std::move(outline),a,b,bevel,3);
}

// A mock through-fastener. Only the head, shoulder and outer nut appear.
// Keep the passage continuous and do not encode thread or mating geometry.
Solid pin(double r,double low,double high){
    auto stem=ring({{0.,low-4.},{r,low-4.},{r,high+11.},
                   {r-1.,high+12.},{0.,high+12.}},32);
    auto cap=ring({{0.,low-10.},{1.65*r,low-10.},{1.88*r,low-9.},
                   {1.88*r,low-1.},{0.,low-1.}},6);
    auto flange=ring({{0.,low-2.4},{2.18*r,low-2.4},{2.25*r,low-1.6},
                      {2.25*r,low-.3},{2.*r,low},{0.,low}},36);
    return stem+cap+flange;
}
Solid nut(double r,double y){
    auto collar=tubeWall(r+.56,2.13*r,y,y+2.,36);
    auto hex=ring({{0.,y+1.2},{r*1.84,y+1.2},{r*1.84,y+8.6},
                   {r*1.63,y+9.6},{0.,y+9.6}},6);
    return collar+(hex-cylinderY(r+.56,y,y+11.,0.,0.,36));
}
struct AxleStudy {
    Model& m;
    void support(const string& title,Mat mat,const Solid& s,const char* note=casting)const{
        m.both("Subframes","Rear "+title,mat,s,Print::Skip,note);
    }
    void suspension(const string& title,Mat mat,const Solid& s,const char* note=shape)const{
        m.both("Suspension","Rear "+title,mat,s,Print::Skip,note);
    }
    void bolt(const string& label,Basis f,double r,double a,double b)const{
        suspension(label+" pin",Alloy,pin(r,a,b).Transform(f),joint);
        suspension(label+" nut",Graphite,nut(r,b).Transform(f),joint);
    }
    // Keep the current model head envelope independent of the smooth grip.
    // The terminal diameter bounds a nominal thread. No helix or pitch.
    static Solid seatScrew(double headScale,double radius,double seat,double grip,double reach){
        const double step=seat+grip,tip=seat+reach,r=headScale;
        auto shank=ring({{0.,seat-2.4},{2.18*r,seat-2.4},{2.25*r,seat-1.6},
                         {2.25*r,seat-.3},{2.*r,seat},{radius-.1,seat},
                         {radius-.1,step-.5},{radius,step},{radius,tip-1.},
                         {radius-1.,tip},{0.,tip}},64);
        auto cap=ring({{0.,seat-10.},{1.65*r,seat-10.},{1.88*r,seat-9.},
                       {1.88*r,seat-1.},{0.,seat-1.}},6);
        return shank+cap;
    }
    void outerMount(bool rear)const{
        // The paired loops are at the apron end. The other row has the
        // broad end cap. The four vertical seats are independently named.
        string n=rear?"Aft rail ":"Forward rail ";
        auto f=axis(outer(rear),Z);
        auto add=[&](string part,Mat mat,Solid body){
            support(n+part,mat,body.Transform(f));
        };
        add("liner",Alloy,tubeWall(32.5,36.1,-43.,36.));
        Pieces elastomer{tubeWall(12.,16.,-42.,39.),tubeWall(28.,31.9,-42.,35.)};
        int count=rear?6:4;
        for(int k=0;k<count;++k){
            double a=360.*k/count+(rear?15.:0.);
            elastomer.push_back(box({22.,-4.,0.},{15.,70.,rear?6.:11.}).Rotate(0,a));
        }
        add("bush",Seal,unite(elastomer));
        add("sleeve",Chrome,ring({{7.1,-46.},{10.,-46.},{11.4,-43.},
                      {11.4,38.},{10.5,rear?46.:41.},{7.1,rear?46.:41.}}));
        auto cover=ring({{12.,rear?-50.:-53.},{32.,rear?-50.:-53.},
                         {34.,rear?-49.:-52.},{34.,rear?-46.:-49.},
                         {27.,rear?-45.:-47.},{12.,rear?-45.:-47.}});
        add("cup",rear?Graphite:Alloy,cover);
        // In the two donor face views the front seats have broad bright
        // caps, while the aft centres leave a wider dark ring visible.
        auto plate=tubeWall(15.2,rear?24.:34.,40.,44.,64);
        for(int i=0;i<3;++i){
            double a=120.*i+15.;
            auto punch=cylinderY(rear?5.8:2.95,37.,47.,rear?24.:28.,0.,28);
            plate=plate-punch.Rotate(0.,a);
        }
        add("face ring",Chrome,plate);
        add("stud",Alloy,pin(6.3,rear?-50.8:-53.8,rear?47.:42.));
        add("collar",Graphite,nut(6.3,rear?47.:42.));
        if(rear){
            const Poly tab=roundCorners({{3897.,434.},{3940.,434.},{3960.,445.},{3969.,463.},
                  {3969.,481.},{3959.,499.},{3940.,510.},{3897.,510.}},14.);
            auto hole=Solid::Cylinder(27.,28.,28.,{60}).Translate({3932.,472.,377.});
            support("Apron loop",Chrome,(pad(tab,390.,397.)-hole).Translate({8.,0.,0.}));
        }
    }
    void cushions()const{
        // The forward transverse web has two longitudinal openings. Their
        // leading face plates and the four-spoke centres remain separate.
        auto f=axis(crossSeat,X);
        support("Bridge eye liner",Alloy,tubeWall(36.7,39.3,-47.,56.).Transform(f));
        auto cushion=tubeWall(14.,35.9,-46.,57.);
        for(int i=0;i<4;++i)
            cushion=cushion-cylinderY(7.7,-49.,61.,24.8,0.,32).Rotate(0.,22.5+i*90.);
        support("Bridge eye bush",Seal,cushion.Transform(f));
        support("Bridge eye sleeve",Chrome,tubeWall(7.5,13.3,-49.,60.).Transform(f));
        for(bool left:{false,true}){
            // These non-identical heights follow the local case-side eyes,
            // not presumed symmetric mount stations.
            auto mount=axis(inner(left),left?-Y:Y);
            auto add=[&](const string& item,Mat mat,const Solid& s){
                m.add("Subframes","Rear Tower "+item+(left?" L":" R"),mat,
                      s.Transform(mount),Print::Skip,joint);
            };
            add("liner",Alloy,tubeWall(38.,41.1,-40.,44.));
            auto spokes=tubeWall(11.5,37.4,-39.,43.);
            for(int i=0;i<5;++i)
                spokes=spokes-cylinderY(8.,-44.,49.,25.,0.,32).Rotate(0.,22.5+72.*i);
            add("bush",Graphite,cleaned(spokes));
            double innerEnd=left?-88.:-72.;
            add("sleeve",Chrome,ring({{6.45,innerEnd},{9.,innerEnd},{9.,-41.},
                  {10.85,-39.},{10.85,45.},{6.45,45.}}));
            // Plain tip projecting inside the case-side ferrule.
            add("pin",Alloy,pin(5.2,-46.,left?97.:81.).Rotate(180.));
        }
    }
    static V springAxis(){return {3697.,485.,0.};}
    void roadSpring()const{
        // The seat bears on the rounded return in the arm. Preserve a
        // visible through-centre, two separate annular isolators and a
        // spring with a reduced end diameter and close-wound end turns.
        const V hub=springAxis();
        auto stack=[&](string part,Mat finish,Poly outline){
            suspension(part,finish,ring(outline,80).Rotate(90.).Translate(hub));
        };
        stack("Coil lower seat",Seal,{{18.,235.},{54.,235.},{57.,238.},{57.,243.},
                   {55.,246.},{39.,246.},{34.,249.},{28.,266.},{25.,268.},{18.,268.}});
        stack("Coil upper seat",Seal,{{16.,395.},{26.,395.},{29.,398.},{34.,412.},
                  {39.,415.},{55.,415.},{59.,418.},{59.,425.},{57.,427.},{16.,427.}});
        stack("Coil upper dish",Graphite,{{15.,415.},{15.,428.1},{57.8,428.1},
                  {61.5,424.},{65.,423.},{65.,427.},{60.,433.},{35.,437.},
                  {14.,438.},{13.,429.},{13.,415.}});
        Loop wire;
        for(int i=0;i<=288;i++){
            double t=i/288.,h=t-.5*std::sin(2*pi*t)/(2*pi);
            auto q=polar(53.-8.*ease((std::abs(t-.5)-.31)/.18),2*pi*(.14+4.28*t));
            wire.emplace_back(q.x,q.y,mix(254.,407.,h));
        }
        suspension("Road coil",Graphite,tube(wire,7.1,16).Translate(hub));
    }

    // A rolled eye with separate compliant layer and visible metal liner.
    void bushing(string title,Basis f,double r,double span,double bore)const{
        suspension(title+" bush",Seal,ring({{bore+3.9,-span},{r-2.,-span},{r,-span+2.},
             {r,span-2.},{r-2.,span},{bore+3.9,span}}).Transform(f),joint);
        suspension(title+" sleeve",Alloy,tubeWall(bore,bore+3.3,-span-.9,span+.9).Transform(f),joint);
    }
    static V lowerAxis(){return {3766.8,164.,243.};}
    static V lowerTip(){return {3666.,705.,244.};}
    void inboard()const{
        auto f=axis(lowerAxis(),X);
        bushing("Lower pivot",f,18.1,20.,6.1);
        auto leaf=roundCorners({{-26.,-6.},{-18.,-20.},{14.,-20.},
               {25.,-11.},{27.,35.},{-27.,35.}},8.);
        auto fork=sectionPrism(leaf,-29.,-22.)+sectionPrism(leaf,22.,29.)+
                 pad(rect(-28.,-29.,32.5,44.,5.),30.,37.);
        fork=fork-cylinderY(6.45,-35.,37.,0.,0.,40);
        support("Apron clevis",Alloy,fork.Mirror(Z).Transform(f),joint);
        bolt("Lower pivot",f,5.45,-29.7,29.7);
    }
    void shockClevis(Pieces& press)const{
        // Project the opening on the supplied inclined axis. Keep both side
        // cheeks outside the existing flared sleeve throughout their depth.
        auto f=shock::frame(false);
        const auto cheek=roundCorners({{-27.,-54.},{15.,-54.},{20.,-34.},
                  {20.,0.},{16.,13.},{4.,19.},{-9.,18.},{-20.,9.}},8.);
        auto bore=cylinderY(6.,-36.,36.,0.,0.,44);
        for(double d:{-1.,1.}){
            double y=d*26.;
            press.push_back((sectionPrism(cheek,y-3.,y+3.)-bore).Transform(f));
        }
        auto sill=deckFoot();
        press.push_back(sill.Transform(f));
        bolt("Lower damper",f,5.23,-29.7,29.7);
    }
    static Solid deckFoot(){
        return pad(roundCorners({{-54.,-37.},{14.,-34.},{20.,-14.},{19.,31.},
                    {-5.,33.},{-39.,23.}},7.),-58.,-49.);
    }
    void lower()const{
        // Cup position and plan taper follow both sides of stock 623657.
        // Stations are (Y, X centre, half width, pan base, rim height).
        Bands rows;
        for(auto [y,x,r,z,h]:Stations{
            {180,3767,17,228,252},{206,3766,20,222,255},{242,3761,24,220,253},
            {298,3753,29,221,259},{343,3743,38,222,266},{384,3731,56,224,271},
            {411,3721,80,224,278},{440,3715,97,223,283},{473,3704,105,222,285},
            {507,3698,104,222,286},{542,3689,85,222,282},{574,3682,80,223,271},
            {601,3679,67,224,256},{627,3680,51,224,251},{658,3670,39,224,251},
            {674,3666,34,224,254}}){
            const auto row=roundCorners({{-r,h},{-r+3.,z+9.},{-r+9.,z},
                 {r-9.,z},{r-3.,z+9.},{r,h},{r-5.,h-1.5},{r-8.,z+11.},
                 {r-12.,z+5.},{-r+12.,z+5.},{-r+8.,z+11.},{-r+5.,h-1.5}},3.2,3);
            Loop ring;
            for(auto p:row)ring.emplace_back(x+p.x,y,p.y);
            rows.push_back(std::move(ring));
        }
        auto f=axis(lowerAxis(),X);
        Pieces press{loftRings(rows),cylinderY(24.,-19.,19.,0.,0.,56).Transform(f)};
        auto c=springAxis();
        // Rolled dish and raised outer lip formed into the pressing.
        auto dish=ring({{13.,224.},{70.,224.},{74.,229.},{80.,266.},{85.,272.},
             {88.,272.},{88.,277.},{82.,277.},{75.,271.},{68.,236.},{64.,234.},
             {17.,234.},{13.,231.}},80).Rotate(90.).Translate(c);
        press.push_back(dish);
        // Underside of the press. Small neck slots and the two lateral
        // swages on the cup floor show in the opposite face of 623657.
        auto patch=pad(rect(-65.,-48.,65.,48.,18.,7),215.,225.,4.4);
        press.push_back(patch.Translate(c));
        for(double d:{-1.,1.}){
            auto bead=pad(rect(-52.,-7.,52.,7.,6.),211.,220.,3.6);
            press.push_back(bead.Translate(c+d*35.*Y));
        }
        for(double d:{-1.,1.}){
            double x=lowerTip().x+25.*d;
            auto end=sectionPrism(roundCorners({{649.,222.},{681.,224.},{717.,229.},
                 {726.,244.},{715.,262.},{688.,262.},{652.,250.}},8.),-x-3.5,-x+3.5);
            press.push_back(end.Rotate(0.,0.,90.));
        }
        shockClevis(press);
        auto arm=unite(press);
        Pieces holes{cylinderY(18.9,-26.,26.,0.,0.,56).Transform(f),
             cylinderY(6.45,-41.,41.,0.,0.,40).Transform(axis(lowerTip(),X)),
             Solid::Cylinder(48.,12.,12.,{44}).Translate(c+Z*207.),
             Solid::Cylinder(36.,5.5,5.5,{32}).Translate(c+V{6.,-72.,206.}),
             Solid::Cylinder(43.,4.6,4.6,{32}).Translate({3766.,257.,205.}),
             prism(rect(3747.,280.,3761.,303.,6.),203.,70.),
             prism(rect(3733.,337.,3752.,367.,8.),203.,70.),
             prism(rect(3682.,577.,3699.,602.,7.),201.,74.)};
        suspension("Lower spring arm",Graphite,cleaned(arm-unite(holes)));
        inboard();
    }
    void outerPivot()const{
        auto f=axis(lowerTip(),X);
        bushing("Spring fork",f,15.,18.5,6.1);
        bolt("Spring fork",f,5.4,-29.2,29.2);
    }
    // The high strap is visibly bowed in side views of the installed
    // assembly. The other strap is shallow and sits below the bow.
    static V transverse(bool upper,bool outside){
        if(outside)return aft::outerLink(upper);
        return upper?V{3481.,393.,397.}:V{3462.,400.,280.};
    }
    static Solid folded(bool upper,V a,V b){
        Bands rows;
        for(int i=0;i<=42;++i){
            double t=i/42.;
            V p=a+(b-a)*t; p.y+=13.-26.*t;
            if(upper){
                // Longer tail at the hub. Keep a lip on both long edges.
                double u=t<.535?t/.535:(1.-t)/.465;
                p.x+=15.75*std::sin(pi*t);
                p.z-=82.*ease(u);
            }else p.z-=6.*std::sin(pi*t);
            double r=(upper?21.:14.)+(upper?-5.:5.)*std::pow(2*t-1.,2);
            double w=upper?13.:12.;
            Loop q;
            for(auto e:roundCorners({{-w,r},{-w,-r},{w,-r},{w,-r+4.},
                 {-w+5.,-r+5.},{-w+5.,r-5.},{w,r-4.},{w,r}},1.7,3))
                q.push_back(p+X*e.x+Z*e.y);
            rows.push_back(std::move(q));
        }
        return loftRings(rows);
    }
    void transverseArm(bool upper)const{
        string name=upper?"Camber":"Toe";
        V a=transverse(upper,false),b=transverse(upper,true);
        Pieces cast{folded(upper,a,b)},cuts;
        for(bool tip:{false,true}){
            string side=name+(tip?" outer":" inner");
            auto frame=axis(tip?b:a,X);
            cast.push_back(cylinderY(23.4,-16.,16.,0.,0.,56).Transform(frame));
            cuts.push_back(cylinderY(18.9,-30.,30.,0.,0.,56).Transform(frame));
            bushing(side,frame,18.15,17.,6.1);
            bolt(side,frame,5.4,-27.,27.);
            if(!tip)transverseLug(side,frame);
        }
        if(upper){
            auto p=upperDrop();
            cast.push_back(cylinderY(11.8,-42.,-30.,0.,0.,40).Transform(axis(p,X)));
            cuts.push_back(dropPassage(p,X));
        }
        auto link=unite(cast)-unite(cuts);
        suspension(name+" link",Graphite,upper?cleaned(link):link);
    }
    void transverseLug(const string& side,Basis frame)const{
        // Paired pierced cheeks and short end seats in the local pin frame.
        auto cheek=roundCorners({{-27.,-18.},{-11.,-21.},{9.,-18.},
             {20.,-6.},{18.,10.},{10.,19.},{-26.,20.}},8.);
        auto lug=sectionPrism(cheek,-26.3,-19.)+sectionPrism(cheek,19.,26.3)+
                 prism(rect(-27.,-26.,-24.8,26.,.8),-16.,33.);
        auto tool=cylinderY(6.3,-36.,36.,0.,0.,40);
        support(side+" yoke",Chrome,(lug-tool).Transform(frame),joint);
    }
    static V leading(){return {3193.,534.,279.};}
    void leadingEnd()const{
        // Return round three sides of the leading eye. A gap separates the
        // cover and each folded ear. The covered top follows the kick-up.
        V p=leading();auto f=axis(p,Y);
        auto side=roundCorners({{-46.,9.5},{-29.,-13.},{-12.,-19.},
            {16.,-20.},{28.,-8.},{32.,18.},{14.,31.},{-16.,20.}},8.);
        auto inside=sectionPrism(side,-27.,-22.);
        auto outside=sectionPrism(side,22.,27.);
        auto top=sectionPrism(roundCorners({{5.,32.},{14.,28.},{28.,24.},
            {41.,21.},{46.,22.},{48.,28.},{36.,32.},{13.,37.},
            {4.,38.8}},2.),-27.,27.);
        auto cap=sectionPrism(roundCorners({{-37.,6.},{-10.,23.},{18.,32.},
            {36.,26.},{39.,-3.},{16.,-19.},{-16.,-20.}},10.),29.,32.);
        auto opening=cylinderY(6.8,-32.,35.,0.,0.,42);
        auto window=cylinderY(15.4,25.,36.,0.,0.,48);
        auto wrap=inside+outside+top;
        suspension("Blade front bracket",Graphite,(wrap-opening).Translate(p),joint);
        suspension("Blade outer cover",Alloy,(cap-window).Translate(p),joint);
        auto spokes=tubeWall(10.15,24.2,-19.,19.);
        for(int i=0;i<3;i++)
            spokes=spokes-cylinderY(4.6,-23.,24.,17.,0.,32).Rotate(0.,120.*i+8.);
        suspension("Blade leading bush",Seal,spokes.Translate(p),joint);
        suspension("Blade leading sleeve",Alloy,tubeWall(6.6,9.55,-21.,21.).Translate(p),joint);
        bolt("Blade leading",f,5.9,-27.7,27.7);
    }
    static Solid blade(){
        // Follow the narrow inside of the model liner, then sweep out to
        // the two machined pads. The section stays normal to the turn.
        struct Step {double x,y,z,r,depth;};
        const std::vector<Step> path{
            {3210,528,276,21,10},{3226,526,272,23,10},{3244,524,263,26,11},
            {3258,524,256,27,12},{3276,525,246,27,12},{3298,526,239,27,12},
            {3325,526,235,26,12},{3354,523,234,26,12},{3371,523,235,26,11},
            {3382,525,236,27,10},{3391,530,237,28,9},{3398,537,238,29,8},
            {3403,546,240,31,8},{3406,557,242,33,8},{3407,574,246,37,8},
            {3407,601,252,42,9},{3408,615,257,46,8},{3412,629,262,50,7},
            {3418,638,269,56,6},{3425,645,273,59,4},{3431,647,274,59,2}};
        Bands sections;
        for(size_t i=0;i<path.size();++i){
            auto [x,y,z,r,d]=path[i];
            auto a=path[i?i-1:i],b=path[std::min(i+1,path.size()-1)];
            V n=normalize(V{a.y-b.y,b.x-a.x,0.});
            Loop ring;
            for(auto q:roundCorners({{0.,-r},{4.7,-r},{4.7,6.-r},{d+4.7,12.-r},
                 {d+4.7,r-12.},{4.7,r-6.},{4.7,r},{0.,r},{0.,r-10.},
                 {d,r-15.},{d,15.-r},{0.,10.-r}},1.75,3))
                ring.push_back(V{x,y,z}+n*q.x+Z*q.y);
            sections.push_back(std::move(ring));
        }
        V p=leading();
        auto eye=cylinderY(30.,-18.,18.,0.,0.,56).Translate(p);
        auto stamp=loftRings(sections);
        auto flange=sectionPrism(roundCorners({{3426.,215.},{3462.,221.},{3465.,255.},
            {3457.,351.},{3450.,372.},{3426.,369.},{3415.,331.},{3416.,306.},
            {3418.,283.},{3422.,250.}},11.),647.,654.);
        return (eye+stamp+flange)-cylinderY(25.,-30.,30.,0.,0.,56).Translate(p);
    }
    void trailing()const{
        leadingEnd();
        Pieces holes;
        for(bool high:{false,true}){
            V p=aft::bladeSeat(high);
            holes.push_back(cylinderY(6.5,-16.,3.,0.,0.,48).Translate(p));
            // Head on the blade side. The visible casting carries the
            // opposing seat. No separate far-side nut is evident.
            suspension(high?"Blade upper pin":"Blade lower pin",Alloy,
                       pin(5.55,-8.45,13.).Translate(p),joint);
        }
        suspension("Forward link arm",Graphite,cleaned(blade()-unite(holes)));
    }
    // External reference for the bent stabilizer seen with 32346389.
    // The ends are registered to this model. The inclination, joint order
    // and link attachment are inferred, with no prescribed motion.
    static V upperDrop(){return {3537.,570.,364.};}
    static V lowerDrop(){return {3516.,570.,219.};}
    static Solid dropPassage(V p,V dir){
        return cylinderY(5.75,-61.,34.,0.,0.,36).Transform(axis(p,dir));
    }
    static Loop barPath(){
        Loop points{{3284.,0.,324.},{3284.,138.,324.},{3294.,246.,289.},
             {3294.,365.,289.},{3299.,422.,239.},{3321.,442.,225.},
             {3390.,472.,224.},{3464.,545.,219.},{3502.6,545.,219.}};
        Loop half;
        for(size_t i=1;i+1<points.size();++i){
            V q=points[i],v=points[i-1]-q,w=points[i+1]-q;
            V a=q+v*std::min(.425,31./length(v));
            V b=q+w*std::min(.425,31./length(w));
            for(int j=0;j<=10;++j){
                double t=j*.1;
                half.push_back(a*sqr(1.-t)+q*(2.*t*(1.-t))+b*sqr(t));
            }
        }
        half.push_back(points.back());
        Loop path;
        for(auto i=half.rbegin();i!=half.rend();++i)path.push_back(mirrorY(*i));
        path.insert(path.end(),half.begin(),half.end());
        return path;
    }
    void saddle()const{
        // Ring within a returned strap and a pierced tab at each end.
        const V p=barSeat;
        suspension("Stabilizer bush",Seal,tubeWall(11.9,17.6,-15.,15.).Translate(p),joint);
        auto cheek=sectionPrism(roundCorners({{-23.,-13.},{-10.,-21.},{10.,-25.},
          {12.,-42.},{25.,-42.},{25.,42.},{12.,42.},{10.,25.},{-10.,21.},
          {-23.,13.}},3.5),-13.,13.)-cylinderY(18.4,-20.,20.,0.,0.,56);
        for(double d:{-1.,1.}){
            V c=Z*(d*earOffset);
            auto f=axis(c,X);
            // Form a full annular shoulder in the tab opposite each head.
            auto boss=ring({{0.,shoulderRoot},{8.9,shoulderRoot},{8.9,tabSeat-.45},
                            {8.45,tabSeat},{0.,tabSeat}},64);
            cheek=cheek+boss.Transform(f);
            cheek=cheek-cylinderY(10.4,-30.,headSeat,0.,0.,48).Transform(f);
            cheek=cheek-cylinderY(5.35,-30.,tabSeat+1.,0.,0.,64).Transform(f);
            auto plug=seatScrew(4.1,5.,headSeat,tabSeat-headSeat,screwLength).Transform(f).Translate(p);
            suspension(d<0?"Stabilizer strap lower stud":"Stabilizer strap upper stud",Alloy,plug,joint);
        }
        support("Bar strap",Graphite,cleaned(cheek.Translate(p)),joint);
    }
    void stabilizer()const{
        saddle();
        auto a=upperDrop(),b=lowerDrop();
        auto end=sectionPrism(roundCorners({{3498.,208.},{3523.,205.},{3532.,212.},
            {3532.,227.},{3525.,234.},{3498.,229.}},7.),538.,552.);
        auto hole=dropPassage(b,Y);
        auto bar=tube(barPath(),10.75,28);
        m.add("Suspension","Rear Stabilizer",Graphite,cleaned((bar+end+mirror(end))-hole-mirror(hole)),
              Print::Skip,shape);
        auto upper=axis(a,X),lower=axis(b,Y);
        auto yoke=tubeWall(9.9,14.6,-9.,9.,44);
        auto post=tube({b+normalize(a-b)*11.,a-normalize(a-b)*11.},7.3,18);
        auto link=post+yoke.Transform(upper)+yoke.Transform(lower);
        suspension("Stabilizer drop link",Graphite,link,joint);
        auto liner=tubeWall(5.8,9.3,-9.8,9.8,44);
        suspension("Drop link upper sleeve",Alloy,liner.Transform(upper),joint);
        suspension("Drop link lower sleeve",Alloy,liner.Transform(lower),joint);
        suspension("Drop link upper shoulder",Seal,
                   tubeWall(5.8,10.8,-29.,-10.6,44).Transform(upper),joint);
        suspension("Drop link lower shoulder",Seal,
                   tubeWall(5.8,11.,-17.2,-10.6,44).Transform(lower),joint);
        bolt("Drop link upper",upper,5.,-43.,10.6);
        bolt("Drop link lower",lower,5.,-32.7,10.6);
    }
    void make()const{
        outerMount(false);outerMount(true);cushions();
        lower();roadSpring();outerPivot();
        transverseArm(true);transverseArm(false);trailing();stabilizer();
    }
};
} // namespace
void addRearAxle(Model& m){AxleStudy{m}.make();}
} // namespace p2
