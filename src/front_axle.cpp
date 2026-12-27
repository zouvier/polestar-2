#include "p2/impact.hpp"
#include "front_axle.hpp"
#include "p2/shocks.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

namespace p2 {
namespace {
// Coordinates in the reference vehicle. Both the mounting stations and the
// pressed sections are hypotheses. The two donor identifiers designate
// visual families, not interchangeable or dimensionally verified parts.
using std::string;
using Pieces=std::vector<Solid>;
using Basis=manifold::mat3x4;
constexpr V X{1.,0.,0.},Y{0.,1.,0.},Z{0.,0.,1.};
constexpr auto pan="Front cradle front crossmember";
constexpr auto deck="Front cradle rear crossmember";
constexpr auto wing="Front cradle wing R";
constexpr auto shelfNote="Estimated from the pictured 32388621 support. Stack and registration inferred";
constexpr auto hardware="Illustrative joint only. No fastening or interface specification";
constexpr auto armNote="Reconstructed front running gear. Link geometry and position unmeasured";
constexpr auto gearNote="Visual reference from 32373205 LHD. Steering interfaces and position inferred";
constexpr V leading{792.,426.,263.},trailing{1054.,428.,261.};
constexpr V ball{859.,706.,227.};
// Two local registrations of the 32395141 photographs. Keep the outer
// rear row on its existing model span. Use the central three apertures
// to station the paired bar saddles clear of the retained drive shafts.
// No absolute hardpoint, section depth or bore size is known.
constexpr P rearOuter{1091.,462.},rearInner{1091.,331.35},rearThird{1006.7,420.1};
constexpr P intermediate{890.3,465.1};
constexpr V bush{811.25,337.2,325.};
constexpr double halfPitch=45.45;

double ramp(double v,double a,double b){return ease((v-a)/(b-a));}
// Suppress slivers where a bore exits almost tangentially. Reset the
// precision tag before any subsequent assembly operation.
Solid cleaned(const Solid& s){
    return s.WithPrecision(3.6e-6).RemoveDegenerates().WithPrecision(s.GetPrecision());
}
// Rows go fore to aft. Control points run from the near edge to the far
// edge across the car. Both walls follow the draw including the ribs.
BodyPanel sheet(const string& name,const Bands& rows,double gauge){
    Patch skin{name+" stamping",{},false};
    for(const auto& row:rows){
        if(skin.poles.empty())skin.poles.resize(row.size());
        for(size_t i=0;i<row.size();++i)skin.poles[i].push_back(row[i]);
    }
    return {name,closeSheet(std::move(skin),-Z*gauge)};
}
void addRow(Bands& rows,Loop row){
    if(row.front().y>0.){
        auto opposite=row;
        for(auto& p:opposite)p.y=-p.y;
        rows.insert(rows.begin(),std::move(opposite));
    }
    rows.push_back(std::move(row));
}
// Broad lower shell. Vary the first and last X in each row for the
// throat under the cooling package and the sweep around the steering gear.
// The triangular beads below are actual draws on both sides of the sheet.
BodyPanel sole(){
    Bands rows;
    for(double y:{0.,61.,94.,118.,132.,143.,152.,160.,170.,184.,192.,200.,212.,228.,245.,260.,267.,274.,
                  281.,288.,296.,309.,322.,335.,347.,361.,380.,403.,427.,448.,461.,474.,482.,486.}){
        const double cheek=ramp(y,290.,387.);
        const double nose=541.-20.*ramp(y,62.,302.)-147.*ramp(y,256.,357.)+13.*ramp(y,455.,486.);
        const double tail=952.+173.*ramp(y,203.,312.)-16.*ramp(y,458.,486.);
        const double crest=ramp(y,168.,198.)*ramp(y,294.,269.);
        const double width=14.+40.*ramp(y,188.,274.);
        double base=197.+33.*cheek;
        Loop row;
        auto pt=[&](double x,double d){
            double scallop=(1.-ramp(x,582.,727.))*ramp(x,450.,557.);
            double edge=ramp(y,375.,486.);
            double a=y-edge*(20.*(1.-ramp(x,450.,842.))+42.*scallop);
            // Recess around the three-hole island and its two small
            // lateral notches in the trailing bead. Fade before the
            // triangular draws, leaving smooth shoulders between them.
            double bed=ramp(y,172.,149.)*ramp(x,683.,702.)*ramp(x,868.,844.);
            double land=ramp(x,709.,732.)*ramp(x,795.,778.)*ramp(y,150.,121.);
            double slit=ramp(x,797.,806.)*ramp(x,822.,811.)*ramp(y,91.,122.);
            double relief=-9.7*bed*(1.-std::max(land,slit));
            row.emplace_back(x,a,base+d*(1.-cheek)+3.*ramp(x,557.,415.)
                                   +2.*ramp(y,462.,486.)+relief);
        };
        pt(nose,1.);pt(mix(nose,594.,.29),.5);pt(mix(nose,594.,.7),0.);
        pt(592.,0.);pt(604.,-1.);pt(610.,-9.);pt(620.,-10.);pt(648.,-10.);
        pt(656.,-9.);pt(660.,-1.);pt(666.,0.);
        // A bead with rounded ends. Its two flanks converge as the
        // cross section approaches the inboard apex.
        double a=775.-width,b=775.+width;
        double end=std::max(ramp(y,257.,274.),ramp(y,207.,190.));
        pt(681.,0.);pt(695.,0.);pt(std::min(705.,a-21.),0.);
        pt(mix(a-17.,719.,ramp(y,228.,185.)),0.);pt(a-8.,0.);pt(a-3.,-11.*crest);pt(a+4.,-11.*crest);
        pt(a+10.,-1.*crest-9.*crest*end);
        pt(775.,-10.*crest*end);pt(b-10.,-1.*crest-9.*crest*end);
        pt(b-4.,-11.*crest);pt(b+3.,-11.*crest);pt(b+8.,0.);pt(b+17.,0.);
        pt(std::max(818.,b+21.),0.);pt(std::max(836.,b+26.),0.);
        pt(std::max(849.,b+30.),0.);pt(864.,0.);pt(882.,0.);pt(887.,-10.);pt(897.,-12.);pt(910.,-12.);
        pt(918.,-10.);pt(923.,0.);pt(930.,0.);
        pt(mix(930.,tail,.34),0.);pt(mix(930.,tail,.85),1.);pt(tail,1.);
        addRow(rows,std::move(row));
    }
    return sheet(pan,rows,3.6);
}

BodyPanel crown(){
    // Raised transverse bead at the front, a shallow bed below the motor
    // and side boxes tall enough to receive two pierced arm ears.
    Bands rows;
    for(double y:{0.,48.,68.,75.,86.,109.,145.,186.,218.,243.,257.,269.,281.,292.,311.,334.,
                  348.,365.,387.,405.,421.,444.,460.,474.,479.}){
        double out=ramp(y,248.,368.),rib=ramp(y,156.,260.);
        double first=554.-18.*ramp(y,103.,297.);
        double last=941.+171.*ramp(y,215.,349.)-4.*ramp(y,455.,479.);
        Loop row;
        auto pt=[&](double x,double base,double side){
            double edge=ramp(y,356.,479.);
            double b=y-edge*(59.*ramp(x,789.,550.)-8.*ramp(x,808.,886.));
            double z=mix(base,side,out);
            // Short transverse pressed swages over the outboard boxes.
            double span=ramp(y,296.,345.)*ramp(y,445.,395.);
            z+=span*(7.5*ramp(x,657.,674.)*ramp(x,716.,686.)
                     +6.5*ramp(x,851.,882.)*ramp(x,923.,896.));
            // Flatten the paired clamp lands. Retain clearance for
            // the rack boot at the inner corner of the trailing flange.
            double saddle=ramp(x,688.,745.)*ramp(x,912.,863.)
                         *ramp(y,285.,316.)*ramp(y,390.,365.);
            z=mix(z,300.,saddle);
            double land=ramp(x,950.,1020.)*ramp(y,327.,360.)
                        +ramp(x,1047.,1065.)*ramp(y,300.,311.)*ramp(y,360.,327.);
            z=mix(z,294.,land);
            z-=6.5*ramp(x,1000.,1042.)*ramp(x,1100.,1071.)
                  *ramp(y,341.,377.)*ramp(y,410.,383.);
            row.emplace_back(x,b,z);
        };
        double mouth=ramp(y,112.,52.);
        pt(first,208.+62.*mouth,268.);pt(first+6.,211.+64.*mouth,275.);pt(first+13.,226.+51.*mouth,286.);
        pt(587.,274.,296.);pt(592.,282.,304.);pt(615.,285.,306.);
        pt(638.,285.,306.);pt(652.,278.,301.);pt(656.,242.,298.);
        pt(672.,222.,297.);pt(690.,216.,299.);pt(721.,209.,301.);
        pt(757.,207.,301.);pt(791.,207.,302.);pt(821.,207.,301.);pt(852.,208.,296.);
        pt(879.,209.,295.);pt(896.,210.+rib*14.,287.);
        pt(908.,213.+rib*21.,293.);pt(919.,217.+rib*22.,291.);
        pt(928.,215.+rib*17.,284.);
        pt(mix(928.,last,.36),214.+rib*7.,288.);
        pt(mix(928.,last,.71),211.,295.);
        // Widen only the trailing return around the inner aperture B.
        double end=mix(last+2.,1120.,ramp(y,289.,311.)*ramp(y,387.,343.));
        pt(mix(928.,last,.82),210.,295.);
        pt(mix(928.,last,.92),208.,296.);
        pt(last,207.,295.);pt(end,207.,295.);
        addRow(rows,std::move(row));
    }
    return sheet(deck,rows,4.);
}
BodyPanel snout(bool left){
    // Open-bottom hat under the retained outrigger. The forward
    // station is independent of the re-registered transverse sockets.
    Bands rows;
    for(double x:{374.,381.,391.,420.,448.,469.,492.,510.,525.,534.}){
        double a=ramp(x,376.,534.);
        double y=420.-47.*a,h=299.+6.*a;
        Loop row;
        for(auto p:Poly{{-61.,236.},{-47.,236.},{-43.,243.},{-40.,h-11.},
                  {-34.,h},{-24.,h+2.},{23.,h+2.},{31.,h},{36.,h-11.},
                  {39.,246.},{40.,241.},{45.,239.}}){
            double offset=p.x*(1.+a*.35);
            row.emplace_back(x,(left?-1.:1.)*(y+offset),p.y);
        }
        if(left)std::reverse(row.begin(),row.end());
        rows.push_back(std::move(row));
    }
    string label=wing;
    if(left)label.back()='L';
    auto inside=rows;
    for(auto& row:inside){
        for(size_t i=0;i<row.size();++i){
            auto& p=row[i];
            p.z-=3.5;
            const size_t j=left?row.size()-1-i:i;
            if(j>=2&&j<=4)p.y+=left?-2.7:2.7;
            if(j>=7&&j<=9)p.y+=left?2.7:-2.7;
        }
    }
    return {label,closeSheet({label+" channel",std::move(rows),false},
                            {label+" return",std::move(inside),false})};
}
} // namespace

std::vector<BodyPanel> frontCarrier(){return {snout(false),snout(true),sole(),crown()};}
namespace foreAxle {
Solid mesh(const BodyPanel& p){return cleaned(openings::pierce(adaptiveBand(p.faces,.092),p.name));}
void holes(const string& name,std::vector<openings::Hole>& out){
    bool bottom=name==pan;
    auto bore=[&](double x,double y,double r,int n=40){
        out.push_back({{x,y,253.},Z,r,96.,n});
    };
    if(!bottom&&name!=deck){
        if(name==wing||name=="Front cradle wing L"){
            double s=name==wing?1.:-1.;
            bore(416.,410.*s,8.2);
            bore(507.,382.*s,6.2);
        }
        return;
    }
    for(double y:{-101.,0.,101.})bore(756.,y,14.2,64);
    bore(628.,-24.,10.5);
    bore(620.,71.,7.4);
    for(double d:{-1.,1.}){
        for(auto p:Poly{{608.,217.},{623.,375.},{891.,284.},{924.,355.}})bore(p.x,d*p.y,6.25);
        // B and C are seen through larger lower access windows.
        // A lies beyond the cap. The small depressed pilot d has no
        // visible lower counterpart. Assigning functions is provisional.
        if(!bottom){
            bore(rearOuter.x,d*rearOuter.y,8.,56);
            bore(1062.7,382.3*d,4.6);
        }
        for(auto p:{rearInner,rearThird})bore(p.x,d*p.y,bottom?20.8:8.,64);
        bore(intermediate.x,d*intermediate.y,bottom?14.:7.4,56);
        bore(739.,344.5*d,9.5);
        for(double dx:{-halfPitch,halfPitch})bore(bush.x+dx,d*bush.y,5.35);
        bore(trailing.x,trailing.y*d,9.);
        if(bottom){
            bore(416.,410.*d,8.2);
            bore(507.,382.*d,10.);
            bore(750.,413.*d,7.2);
            bore(838.,413.*d,7.2);
        }
    }
}
void slots(const string& name,std::vector<openings::Slot>& out){
    if(name!=deck && name!=pan)return;
    for(double d:{-1.,1.}){
        auto cut=[&](Poly p){
            for(auto& q:p)q.y*=d;
            if(d<0.)std::reverse(p.begin(),p.end());
            out.push_back({{{0.,0.,0.},Z},std::move(p),152.,338.});
        };
        cut(rect(793.,345.6,826.6,359.6,6.9,6));
        if(name==pan){
            cut(roundCorners({{1068.,505.},{1068.,459.},{1081.,443.},
                              {1137.,440.},{1137.,505.}},8.,5));
            // Clearance around the rising rear ends of the lower frame.
            cut(rect(668.,349.,701.,429.,6.,5));
        }
    }
}

std::vector<AxlePart> clamps(){
    // Recipes use a common, right-handed local frame. The same paired
    // parts feed the native assembly and the installed triangle model.
    std::vector<AxlePart> out;
    auto make=[&](string name,Mat mat,V base)->AxlePart&{
        return out.emplace_back(AxlePart{"Front Stabilizer "+name,mat,{X,Y,Z,base},{},{},{}});
    };
    auto& liner=make("bush",Seal,bush);
    liner.y.turn({{10.9,-18.},{17.,-18.},{17.,18.},{10.9,18.}},64);
    liner.y.cut.push_back({profile::Feature::Extrusion,rect(-.8,-22.,.8,-8.,.2),{},-20.,20.});
    auto& strap=make("saddle",Graphite,bush);
    strap.y.extrude(roundCorners({{-56.,-24.},{-23.,-24.},{-21.,-5.},{-17.,14.},
                       {-8.,21.},{8.,21.},{17.,14.},{21.,-5.},{23.,-24.},
                       {56.,-24.},{56.,-18.8},{28.,-18.8},{25.,-4.},{21.,16.},
                       {10.,25.},{-10.,25.},{-21.,16.},{-25.,-4.},{-28.,-18.8},
                       {-56.,-18.8}},2.,4),-13.,13.);
    for(double dx:{-halfPitch,halfPitch})
        strap.z.bore(profile::axis(5.25,-30.,-15.),{dx,0.},48);
    for(double dx:{-halfPitch,halfPitch}){
        V land{bush.x+dx,bush.y,0.};
        string q=dx>0.?"":" forward";
        auto hex=[](double r){
            Poly p;
            for(int i=0;i<6;++i)p.push_back(polar(r,i*pi/3.));
            return p;
        };
        auto& screw=make("saddle"+q+" pin",Alloy,land).z;
        screw.turn({{0.,201.},{9.,201.},{9.6,201.6},{9.6,203.7},{4.45,203.7},
                    {4.45,318.},{3.7,319.},{0.,319.}},48);
        screw.extrude(hex(8.3),194.,202.);
        auto& lock=make("saddle"+q+" nut",Graphite,land).z;
        lock.pin(9.3,306.8,308.8,{},48);
        lock.extrude(hex(8.1),308.,316.6);
        lock.bore(profile::axis(4.96,306.,318.),{},48);
        make("spacer"+q,Alloy,land).z.turn({{5.25,219.},{9.,219.},
                                          {9.,289.},{5.25,289.}},48);
    }
    return out;
}

std::vector<AxlePart> webs(){
    std::vector<AxlePart> out;
    auto make=[&](string name,Mat mat=Graphite,V at=V{0.,0.,0.})->AxlePart&{
        return out.emplace_back(AxlePart{"Front "+name,mat,{X,Y,Z,at},{},{},{}});
    };
    auto& box=make("Forward box wall");
    box.y.extrude(roundCorners({{539.,232.},{570.,232.},{587.,235.},
                  {647.,235.},{662.,247.},{662.,281.},{650.,292.},
                  {612.,298.},{573.,285.},{540.,270.}},8.),407.,411.);
    for(P p:Poly{{579.,258.},{637.,262.}})box.y.bore(profile::axis(9.2,389.,429.),p,44);
    // A Z-axis extrusion uses (X,-Y) in the profile.
    box.z.extrude(roundCorners({{541.,-410.},{658.,-410.},{659.,-402.},
                  {653.,-396.},{545.,-396.}},3.),231.3,235.8);
    auto& rib=make("Crossmember rib").y;
    rib.extrude(roundCorners({{746.,230.},{755.,227.2},{1021.,227.2},{1040.,239.},
                {1040.,279.},{996.,279.},{938.,278.},{859.,283.},{765.,287.},
                {746.,285.}},8.),364.,368.);
    for(P p:Poly{{780.,256.},{838.,253.},{1012.,255.}})rib.bore(profile::axis(12.,356.,382.),p,44);
    auto& aft=make("Trailing box wall");
    aft.y.extrude(roundCorners({{1044.,232.},{1108.,232.},{1108.,283.},
                  {1029.,280.},{1006.,276.},{1006.,253.}},7.),384.6,388.6);
    aft.x.extrude(roundCorners({{-384.,283.},{-437.,285.},{-437.,234.},{-385.,232.}},4.),
                  1102.,1106.);

    // Reassign the existing aft sleeve and cup IDs to intermediate
    // ring candidate D. No sleeve bridges the exposed land at A.
    V p{intermediate.x,intermediate.y,0.};
    make("Aft cup",Graphite,p).z.turn({{14.5,219.},{17.,219.},{19.,221.},{19.,222.},
                                      {17.,222.},{16.,225.},{14.5,225.}},56);
    make("Aft sleeve",Alloy,p).z.turn({{3.9,219.7},{11.,219.7},{13.5,221.7},{13.5,224.7},
                      {5.5,224.7},{5.5,296.},{10.8,296.},{10.8,300.},{10.,301.},{3.9,301.}},56);
    make("Aft tube",Graphite,p).z.turn({{7.2,233.},{9.2,233.},{9.2,280.},{7.2,280.}},56);
    return out;
}
} // namespace foreAxle
namespace {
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
Solid rod(V a,V b,double radius,int n=40){
    return cylinderY(radius,0.,length(b-a),0.,0.,n).Transform(axis(a,b-a));
}
Solid post(double r,double z0,double z1,double x,double y,int n=48){
    return Solid::Cylinder(z1-z0,r,r,{n}).Translate({x,y,z0});
}

// Estimated outer joint in the existing 38 x 27 end. The joint drawing
// gives the arrangement only. Keep the original ear, stud axis, upper
// diameter and reach. One closed socket represents the installed state,
// including the turned-in lip. No threads, liner or forming process.
struct SteeringTip {
    static constexpr double floor=304., face=331., pivot=(floor+face)/2.;
    static constexpr double ballRadius=10.5, stem=6.1, relief=.35;
    static constexpr int facets=48, bootFacets=56;
    static constexpr double pilotInner=11.9, pilotOuter=13.7, pilotGap=.3;

    // Coincident meridians over the lower bearing band. Elsewhere
    // relieve the cup to the equator and turn back over the ball.
    static P arc(double r,int latitude){
        return {r*std::cos(latitude*deg),pivot+r*std::sin(latitude*deg)};
    }
    static Solid stud(const Basis& end){
        constexpr double shoulder=326.8;
        Poly p{{0.,pivot-ballRadius}};
        for(int a=-85;a<=50;a+=5)p.push_back(arc(ballRadius,a));
        p.insert(p.end(),{{stem+.15,326.15},{stem,shoulder},{0.,shoulder}});
        // Use the existing post for the straight portion so both packed
        // end faces keep the same mirrored triangulation.
        return ring(p,facets).Transform(end)+post(stem,shoulder,382.,end[3].x,end[3].y,facets);
    }
    static Solid pocket(){
        Poly p{{0.,pivot-ballRadius-relief}};
        for(int a=-85;a<=40;a+=5){
            // Blend into either side of the -60 to -50 degree seat.
            double t=(std::abs(a+55)-5)/15.;
            p.push_back(arc(ballRadius+relief*ease(t),a));
        }
        p.insert(p.end(),{{9.6,face},{9.6,face+2.},{0.,face+2.}});
        return ring(p,facets);
    }
    static Solid registerCut(){
        return tubeWall(pilotInner-pilotGap,pilotOuter+pilotGap,face-2.1,face+2.,bootFacets);
    }
    static Solid gaiter(){
        // Annular pilot below the two seating faces. Leave the fold
        // hollow and keep the wiper clear of the smooth display stem.
        return ring({{10.,face},{pilotInner,face},{pilotInner,face-1.75},{pilotOuter,face-1.75},
            {pilotOuter,face},{15.,face},{15.,332.},{18.,335.},{18.,339.},
            {12.,343.},{11.,349.},{7.,349.},{7.,346.},{8.,344.},
            {9.75,341.},{14.2,337.7},{13.8,335.7},{10.,332.}},bootFacets);
    }
};

Solid gate(Poly outline,double x0,double x1){
    // Orthogonal YZ profiles extruded in the aft direction.
    return sectionPrism(outline,-x1,-x0).Rotate(0.,0.,90.);
}
struct Study {
    Model& m;
    void sub(const string& label,Mat mat,const Solid& s,const char* note=foreAxle::datum)const{
        m.both("Subframes","Front "+label,mat,s,Print::Skip,note);
    }
    void pair(const string& label,Mat mat,const Solid& s,const char* note=armNote)const{
        m.both("Suspension","Front "+label,mat,s,Print::Skip,note);
    }
    void single(const string& label,Mat mat,const Solid& s,const char* note=gearNote)const{
        m.add("Suspension","Front "+label,mat,s,Print::Skip,note);
    }
    void bolt(const string& label,Basis f,double r,double low,double high,bool frame=false)const{
        auto add=[&](const string& n,Mat mat,Solid s){
            if(frame)sub(label+" "+n,mat,s.Transform(f),hardware);
            else pair(label+" "+n,mat,s.Transform(f),hardware);
        };
        add("pin",Alloy,pin(r,low,high));
        add("nut",Graphite,nut(r,high));
    }
    void receivers()const{
        impact::addReceivers(m);
        // Arch from the roll of the front pressing out to the rail.
        // Rolled hollow oval with a separate vertical tube at the end.
        Bands rings,core;
        for(V p:Loop{{456.,386.,307.},{456.,387.,316.},{456.,393.,335.},
              {458.,402.,364.},{462.,417.,384.},{468.,438.,397.},
              {478.,465.,402.},{485.,490.,400.},{490.,508.,396.},{491.,523.,393.}}){
            double t=ramp(p.y,386.,474.);
            double a=t*1.66;
            auto& row=rings.emplace_back();
            auto& inner=core.emplace_back();
            for(int i=0;i<36;++i){
                auto q=polar(1.,i*2*pi/36.);
                V b{0.,std::cos(a),-std::sin(a)};
                row.push_back(p+X*q.x*(34.-15.*t)+b*q.y*(20.-7.*t));
                inner.push_back(p+X*q.x*(30.-15.*t)+b*q.y*(16.-7.*t)-(p.z<311.?4.:0.)*Z);
            }
        }
        auto climb=sampleCapped(rings,4,1)-sampleCapped(core,4,1);
        V c{492.,522.,0.};
        climb=climb+post(17.,363.,422.,c.x,c.y);
        auto stud=post(10.1,355.,430.,c.x,c.y);
        sub("Swept outrigger",Graphite,cleaned(climb-stud));
        sub("Outrigger ferrule",Alloy,tubeWall(7.,9.4,361.,423.).Transform(axis(c,Z)),hardware);
        sub("Outrigger seat",Seal,tubeWall(7.4,16.,423.7,430.1).Transform(axis(c,Z)));
    }
    // The smaller front bush runs fore/aft. The larger trailing eye has
    // a vertical sleeve. The supplier diameters are proportion checks.
    void pivots()const{
        for(bool back:{false,true}){
            double d=back?32.55:22.55,span=back?21.:25.;
            auto frame=axis(back?trailing:leading,back?Z:X);
            string key=back?"Wishbone aft ":"Wishbone leading ";
            pair(key+"liner",Alloy,tubeWall(d-2.2,d,-span,span).Transform(frame));
            auto bush=tubeWall(11.4,d-2.95,-span+.5,span-.5);
            if(back){
                for(double sign:{-1.,1.}){
                    auto relief=roundCorners({{sign*14.,-7.},{sign*19.,-14.},{sign*23.,-13.},
                              {sign*26.,-4.},{sign*26.,5.},{sign*21.,14.},{sign*14.,8.}},3.);
                    bush=bush-sectionPrism(relief,-30.,30.);
                }
            }
            pair(key+"bush",Seal,bush.Transform(frame));
            double span2=back?27.2:28.;
            pair(key+"sleeve",Chrome,tubeWall(7.2,10.6,-span2,span2).Transform(frame));
            if(back){
                bolt("Wishbone aft",frame,6.45,-35.8,35.);
                continue;
            }
            auto leaf=roundCorners({{390.,235.},{393.,231.},{457.,231.},{465.,242.},
                                   {465.,273.},{451.,293.},{400.,293.},{391.,279.}},5.);
            Pieces channel{gate(leaf,757.,763.),gate(leaf,821.,827.),
                           box({792.,388.,260.},{70.,7.,50.})};
            auto pass=rod(leading-X*51.,leading+X*51.,7.25,52);
            sub("Wishbone clevis",Graphite,unite(channel)-pass);
            bolt("Wishbone leading",frame,6.2,-36.,36.);
        }
    }
    static Poly bladeContour(double a){
        // Keep both eyes and the ball joint fixed. The inward relief
        // near C and wider existing oval around D are packaging estimates,
        // not features measured on a matched wishbone.
        return roundCorners({{788.+a,438.+a},{814.-a,438.+a},{816.-a,471.+a},
              {834.+a,473.+a},{854.+a,437.+a},
              {926.,416.+a},{971.,406.+a},{992.,436.+a},{1017.,438.+a},
              {1039.-a,403.+a},{1055.-a,400.+a},{1064.-a,449.-a},
              {1023.,460.-a},{970.,470.-a},{933.+1.-a,493.-a},
              {909.-a,523.-a},{897.-a,570.-a},{895.-a,666.-a},{822.+a,666.-a},
              {818.+a,579.},{805.+a,523.},{788.+a,485.}},14.,5);
    }
    static Solid bladeStamp(){
        const auto oval=rect(846.,447.,906.,501.,16.,9);
        auto turn=pad(bladeContour(0.),-18.,4.,3.8);
        auto web=pad(bladeContour(4.5),-27.,-.5,3.);
        auto collar=pad(rect(840.,441.,912.,507.,21.,9),-14.,2.,3.);
        // Stop the channel short of the three drilled lands.
        web=web-box({846.,666.,0.},{190.,135.,70.});
        auto blank=((turn-web)+collar)-prism(oval,-29.,60.);
        // Gentle dihedral across the span. Retain parallel walls at
        // the eye by boring it in the installed frame.
        return blank.Transform({X,Y-Z*.086,Z,V{0.,0.,302.636}});
    }
    static Poly rivets(){return {{859.,610.},{841.,641.},{877.,641.}};}
    static Solid ballBores(){
        Pieces punches;
        for(P q:rivets())punches.push_back(post(5.8,192.,276.,q.x,q.y));
        punches.push_back(post(5.4,192.,276.,859.,574.));
        return unite(punches);
    }
    void wishbone()const{
        auto eye=axis(leading,X),rear=axis(trailing,Z);
        auto first=tubeWall(22.8,28.4,-23.,23.).Transform(eye);
        auto second=tubeWall(32.8,38.5,-18.,18.).Transform(rear);
        auto punch=cylinderY(23.35,-35.,35.,0.,0.,64).Transform(eye);
        auto shape=bladeStamp()+first+second;
        shape=shape-punch-post(33.4,218.,308.,trailing.x,trailing.y,64);
        pair("Wishbone arm",Graphite,cleaned(shape-ballBores()));
        // A separate joint foot and its three through heads. Leave the
        // existing closed knuckle surface intact above the illustrated stud.
        auto shoe=pad(roundCorners({{833.,597.},{884.,597.},{889.,639.},
                      {881.,695.},{874.,712.},{844.,712.},{835.,689.}},8.),210.,224.,3.);
        auto cup=ring({{0.,203.},{19.,203.},{22.,206.},{22.,226.},
                     {20.,230.},{16.5,230.},{16.5,220.},{0.,220.}}).Rotate(90.);
        auto mounting=shoe+cup.Translate({ball.x,ball.y,0.});
        mounting=mounting-post(16.5,218.,259.,ball.x,ball.y);
        pair("Ball joint carrier",Alloy,cleaned(mounting-ballBores()));
        auto frame=axis({ball.x,ball.y,0.},Z);
        pair("Ball joint gaiter",Seal,ring({{11.5,225.},{15.4,225.},{15.6,231.},
            {19.,233.},{20.,235.},{19.,239.},{15.,242.},{11.5,242.}}).Transform(frame));
        pair("Ball joint stem",Chrome,ring({{0.,219.},{14.,219.},{14.,223.},{10.5,224.},
             {10.5,254.},{9.,260.8},{0.,260.8}}).Transform(frame),hardware);
        int i=0;
        for(auto q:rivets()){
            double upper=302.636-.086*q.y+5.65;
            bolt("Ball joint "+std::to_string(++i),axis({q.x,q.y,0.},-Z),4.8,-upper,-209.2);
        }
        pivots();
    }
    // LHD column on the driver's side, parallel assist barrel, circular
    // outboard cover, two concertinas and bent outer rods. Keep the
    // envelope of the host rail and the knuckle fixed.
    static constexpr V rack{1080.,0.,316.};
    void steering()const{
        auto axle=axis(rack,Y);
        auto barrel=tubeWall(12.,18.8,-257.,257.).Transform(axle);
        auto gear=rod({1019.,186.,267.},{1098.,186.,267.},43.);
        auto shoulder=pad(roundCorners({{1024.,164.},{1050.,140.},{1093.,156.},
                     {1097.,204.},{1073.,231.},{1037.,211.}},9.),263.,324.,3.);
        auto stem=V{1056.,-210.,311.};
        auto angle=normalize(V{.024,-.25,1.});
        Basis tilt=axis(stem,angle);
        auto tower=ring({{0.,-26.},{36.,-26.},{38.,-21.},{38.,20.},
                          {30.,30.},{30.,44.},{0.,44.}}).Transform(tilt);
        auto foot=ovalBox({1062.,-211.,288.},{52.,65.,50.},9.);
        Pieces unit{barrel,gear,shoulder,tower,foot};
        for(double s:{-1.,1.}){
            unit.push_back(cylinderY(22.,s*245.-12.,s*245.+12.,rack.x,rack.z,48));
            // Saddle and web either side of the rack casting.
            auto shelf=pad(roundCorners({{996.,232.},{1045.,231.},{1073.,196.},{1081.,221.},
                    {1056.,258.},{995.,258.}},5.),278.,289.,2.2);
            auto rib=Solid::Hull({post(9.,280.,286.,1014.,246.),post(12.,311.,320.,1073.,229.)});
            auto boss=post(15.,258.,296.,1007.,245.);
            auto side=(shelf+rib+boss)-post(7.,247.,303.,1007.,245.);
            unit.push_back(s<0.?side.Mirror(Y):side);
        }
        auto pass=cylinderY(12.,-286.,286.,rack.x,rack.z,56);
        single("Steering rack",Alloy,cleaned(unite(unit)-pass));
        single("Rack shaft",Chrome,cylinderY(10.7,-268.,268.,rack.x,rack.z,40));
        auto motor=ring({{0.,-135.},{29.,-135.},{34.,-130.},{34.,112.},
                         {35.,114.},{35.,124.},{29.,127.},{29.,142.},{0.,142.}});
        single("Rack assist barrel",Chrome,motor.Translate({1035.,0.,243.}));
        single("Rack assist cap",Graphite,ring({{0.,-162.},{22.,-162.},{33.,-155.},
                       {34.,-151.},{34.,-136.},{0.,-136.}}).Translate({1035.,0.,243.}));
        auto flange=axis({1099.,186.,267.},X);
        auto cover=ring({{0.,0.},{41.,0.},{41.,6.},{39.,8.},{35.,8.},{34.,6.},{0.,6.}});
        for(int i=0;i<8;++i){
            auto q=polar(28.,i*pi/4.);
            cover=cover-cylinderY(4.2,4.,10.,q.x,q.y,24);
        }
        single("Rack gear cover",Graphite,cover.Transform(flange));
        single("Rack input collar",Seal,ring({{12.,44.9},{31.,44.9},{31.,48.},
              {31.,57.},{30.,59.},{29.,59.},{26.,54.},{12.,54.}}).Transform(tilt));
        single("Rack input stub",Chrome,ring({{0.,45.},{10.,45.},{10.,68.},
              {8.,69.},{8.,88.},{7.,89.},{0.,89.}}).Transform(tilt));

        // 200 long replacement boot reference. Both walls follow every fold.
        Poly outer{{26.,258.},{26.6,259.},{25.8,267.},{24.5,272.}};
        for(int i=0;i<14;++i){
            double v=273.+11.5*i,r=27.5-11.*ramp(i,1.,14.)-2.*ramp(i,3.,0.);
            outer.push_back({r-5.,v});outer.push_back({r-5.,v+2.});
            outer.push_back({r,v+6.});outer.push_back({r,v+8.});
        }
        outer.insert(outer.end(),{{12.,436.},{11.,441.},{11.,456.},{10.,458.}});
        Poly bell=outer;
        for(auto it=outer.rbegin();it!=outer.rend();++it)bell.push_back({it->x-1.65,it->y});
        // The bellows follow the inclination of the rod. Cross sections
        // stay parallel to the collar where the rubber meets the casing.
        V slope{-.212,0.,.081};
        axle={X,Y+slope,Z,rack-258.*slope};
        pair("Steering rack boot",Seal,ring(bell,48).Transform(axle),gearNote);
        pair("Steering boot ring",Chrome,tubeWall(11.6,13.,444.,450.,40).Transform(axle),gearNote);
        pair("Steering joint",Graphite,ring({{0.,269.},{13.,269.},{16.,273.},{16.,288.},
                       {11.,295.},{7.,298.},{7.,477.},{0.,477.}}).Transform(axle),gearNote);
        pair("Steering sleeve",Chrome,(cylinderY(11.8,461.,473.,0.,0.,6)-cylinderY(7.7,460.,474.,0.,0.,36)).Transform(axle),gearNote);
        V kn{996.,676.,0.};
        auto end=axis(kn,Z);
        auto bend=tube(openSpline(Loop{{1032.,481.,334.},{1028.,496.,334.},
                       {1001.,513.,333.},{994.,544.,332.},{996.,600.,327.},
                       {998.,645.,320.},{996.,663.,319.},{996.,675.,319.}},4),10.,24);
        using Tip=SteeringTip;
        auto head=ring({{0.,Tip::floor},{15.,Tip::floor},{19.,308.},{19.,326.},
                        {16.,Tip::face},{0.,Tip::face}});
        auto shank=cylinderY(12.,478.,494.,0.,0.,36).Transform(axle);
        // Cut after joining. The swept rod runs nearly to the stud axis.
        auto link=cleaned(bend+shank+head.Transform(end));
        link=link-Tip::pocket().Transform(end)-Tip::registerCut().Transform(end);
        constexpr auto tipNote="Estimated captive steering joint. Seat, seal and clearances unmeasured";
        pair("Steering link",Alloy,link,tipNote);
        pair("Steering tip seal",Seal,Tip::gaiter().Transform(end),tipNote);
        auto toe=Solid::Hull({post(15.,350.,368.,kn.x,kn.y),
                       ovalBox({964.,676.,373.},{21.,12.,15.},4.)});
        pair("Steering ear",Chrome,toe-post(7.2,341.,395.,kn.x,kn.y)-post(15.7,370.,395.,kn.x,kn.y),gearNote);
        pair("Steering tip pin",Chrome,Tip::stud(end),tipNote);
        pair("Steering tip nut",Graphite,nut(6.1,371.).Transform(end),hardware);
    }

    void saddles()const{
        // The rack feet sit inboard of the tall corner boxes. Draw a
        // bracket from each ear down to the inclined outer draw.
        auto side=gate(roundCorners({{228.,251.},{228.,257.},{270.,257.},
                         {277.,240.},{287.,241.},{303.,255.},{307.,259.},
                         {310.,257.},{288.,236.7},{274.,230.7},{266.,251.}},2.4),993.,1021.);
        pair("Rack seat",Graphite,side-post(7.,234.,273.,1007.,245.),gearNote);
        bolt("Rack seat",axis({1007.,245.,0.},Z),5.9,250.,297.);
    }

    void stabilizer()const{
        const auto f=shock::frame(true);
        V eye=f[3]+55.2*f[0]+232.5*f[2], high=eye-23.*f[1];
        V low{951.,559.,high.z-std::sqrt(277.*277.-std::pow(high.x-951.,2)-std::pow(high.y-559.,2))};
        V land=low-25.*Y;
        // Inferred forward dogleg around the motor. Keep the strut
        // brackets, two drop links and their existing joint axes fixed.
        Loop elbow{{700.,153.,264.},{700.,215.,264.},{721.,253.,276.},
                   {753.,280.,311.},{799.,290.,325.},{bush.x,300.,bush.z},{bush.x,312.,bush.z},
                   bush,{bush.x,383.,bush.z},{807.,465.,323.},{810.,500.,307.},
                   {840.,516.,298.},{877.,523.,295.},{909.,530.,290.},
                   {921.,534.,low.z+15.},{932.,534.,low.z}};
        auto path=openSpline(elbow,5);
        Loop line;
        for(auto q=path.rbegin();q!=path.rend();++q)line.push_back({q->x,-q->y,q->z});
        line.insert(line.end(),path.begin(),path.end());
        auto bar=tube(line,10.,40);
        auto blade=Solid::Hull({cylinderY(15.,land.y-5.,land.y+5.,land.x,land.z,40),
                                rod(land-X*24.,land-X*29.,9.8,32)});
        auto earring=blade-cylinderY(6.5,land.y-20.,land.y+20.,land.x,land.z,44);
        single("Stabilizer",Graphite,cleaned(bar+earring+earring.Mirror(Y)),armNote);

        for(const auto& part:foreAxle::clamps()){
            auto body=profile::fromAxes(part.x,part.y,part.z,part.label);
            m.both("Suspension",part.label,part.finish,body.Transform(part.frame),Print::Skip,
                   "Paired clamp from 32281623 and 32395141 proportions. Inferred routing, stack and location");
        }

        // The existing strut bracket has a transverse opening in the
        // damper basis. Keep the two track ends as separate through studs.
        auto up=axis(high,f[1]),dn=axis(low,-Y);
        auto socket=ring({{6.35,-12.},{10.,-12.},{13.,-9.},{13.,5.},{11.,8.},{6.35,8.}},40);
        auto bead=ring({{6.35,8.75},{11.,8.75},{12.,11.},{11.2,14.},{9.,16.5},{6.35,16.5}},40);
        for(bool top:{true,false}){
            auto basis=top?up:dn;
            string side=top?"Roll link upper":"Roll link lower";
            pair(side+" seal",Seal,bead.Transform(basis));
            bolt(side,basis,5.25,-12.8,top?28.:34.5);
        }
        // A shallow dogleg clears the steering end and the upright.
        auto link=tube(openSpline(Loop{high-Z*9.,high-Z*42.,{974.,563.,418.},
                      {961.,557.,365.},{952.,558.,320.},low+Z*31.,low+Z*9.},5),6.4,28);
        pair("Roll link",Graphite,cleaned(link+socket.Transform(up)+socket.Transform(dn)));
    }

    // Upper casting. The 32388621 photo shows a shallow concave edge,
    // open lightening windows and a network of triangular ribs beneath.
    // Register the two cups to the separate MY24 drive eyes already present.
    // The registration and the choice of which edge faces forward are inferred.
    static Poly plan(double a){
        Poly p{{873.+a,34.},{865.+a,107.},{841.+a,155.},{792.+a,227.},
               {694.+a,349.-a},{704.+a,358.-a},{975.-a,348.-a},
               {1018.-a,292.-a},{1028.-a,208.},{1032.-a,70.}};
        auto r=p;
        // Leave a flat at the left heel for the LHD scuttle fittings.
        r.push_back({1032.-a,-70.});
        r.push_back({1028.-a,-215.});
        r.push_back({959.-a,-281.});
        r.push_back({956.-a,-348.+a});
        for(int j=4;j>=0;--j)r.push_back({p[j].x,-p[j].y});
        return roundCorners(r,16.,6);
    }
    static Poly aperture(bool outboard,double grow){
        if(outboard)return roundCorners({{755.-grow*2.,309.+grow},{775.-grow,279.-grow},
                   {810.+grow,243.-grow},{822.+grow,248.-grow},{822.+grow,292.+grow},
                   {804.+grow,309.+grow}},10.,5);
        return roundCorners({{912.-grow,93.+grow},{951.,32.-1.8*grow},
                             {993.+grow,93.+grow}},10.,6);
    }
    static Poly octagon(double radius){
        Poly p;
        for(int i=0;i<8;++i)p.push_back(polar(radius,(i+.5)*pi/4.));
        return roundCorners(p,7.,4);
    }
    static Poly ears(bool left){
        // 32388621. The pair faces the scoop-side window on both hands.
        // Estimated from the eye span in local aft/outboard coordinates.
        // L offsets preserve the modeled brake clearance and adjacent bore.
        if(left)return {{64.,-11.},{-53.,-34.},{-53.,39.}};
        return {{64.,0.},{-53.,-38.},{-53.,35.}};
    }
    void shelf()const{
        auto rim=pad(plan(0.),561.,594.,2.);
        auto frame=rim-prism(plan(4.),554.,34.);
        Pieces ribs,cuts;
        for(double s:{-1.,1.}){
            auto hand=[&](Solid b){return s>0.?b:mirror(b);};
            for(bool outboard:{false,true}){
                ribs.push_back(hand(prism(aperture(outboard,4.),562.,29.)));
                cuts.push_back(hand(prism(aperture(outboard,0.),554.,64.)));
            }
            auto web=[&](Poly path,double z=568.){
                ribs.push_back(hand(prism(stroke(path,3.4),z,591.-z)));
            };
            web({{893.,-3.5},{894.,109.},{859.,176.},{851.,317.},{851.,360.}},563.);
            web({{1011.,-2.},{1009.,168.},{996.,264.},{983.,341.}},563.);
            if(s>0.)web({{873.,0.},{944.,0.},{1041.,0.}},565.);
            web({{862.,45.},{895.,47.},{915.,60.}});
            web({{866.,114.},{1037.,114.}});
            web({{905.,119.},{882.,80.},{863.,92.}});
            web({{861.,81.},{889.,49.},{862.,25.}});
            web({{866.,134.},{893.,166.},{870.,214.},{887.,258.},{873.,302.},{879.,359.}});
            web({{874.,189.},{826.,233.},{832.,320.},{817.,360.}},564.);
            web({{844.,135.},{866.,184.},{806.,206.},{843.,249.},
                    {763.,264.},{761.,305.},{718.,300.},{757.,357.}},566.);
            web({{705.,341.},{763.,327.},{838.,329.},{881.,341.}},563.);
            web({{766.,317.},{795.,356.},{811.,312.},{846.,354.},{879.,318.}},566.);
            web({{856.,118.},{878.,139.},{901.,115.},{984.,110.}});
            web({{886.,138.},{952.,-1.},{1020.,132.}},564.);
            web({{826.,338.},{829.,312.},{876.,279.},{1000.,318.}},567.);
            for(P site:Poly{{742.,329.},{868.,163.},{1007.,132.},{886.,54.}}){
                double r=site.x<800.?12.:8.;
                frame=frame+hand(post(r,561.4,596.7,site.x,site.y,40));
                cuts.push_back(hand(post(r*.52,550.,604.,site.x,site.y,36)));
            }
            auto lip=hand(pad(roundCorners({{841.,337.},{877.,300.},{974.,297.},
                          {985.,336.},{965.,357.},{860.,362.}},9.),565.,601.,2.));
            if(s<0.)lip=lip.Translate({-31.,0.,0.});
            frame=frame+lip;

            // Two independent asymmetric rubber seat stacks. Preserve
            // through access along the existing drive-unit eye axes.
            V c=s>0.?V{905.,232.,0.}:V{918.,-216.,0.};
            double top=s>0.?558.7:547.7;
            auto move=[&](Solid b){return hand(b).Translate(c);};
            auto cup=prism(octagon(56.5),561.8,s>0.?40.4:34.);
            auto pocket=prism(octagon(51.2),550.,68.);
            frame=frame+move(cup);
            cuts.push_back(move(pocket));
            string suffix=s>0.?" R":" L";
            auto put=[&](const string& key,Mat mat,const Solid& shape){
                m.add("Subframes","Front Drive shelf "+key+suffix,mat,move(shape),Print::Skip,shelfNote);
            };
            const auto seats=ears(s<0.);
            int i=0;
            for(auto p:seats){
                frame=frame+move(post(13.,561.5,602.3,p.x,p.y));
                cuts.push_back(move(post(5.6,555.,632.,p.x,p.y)));
                string key="seat "+std::to_string(++i);
                auto location=axis({p.x,p.y,0.},-Z);
                put(key+" pin",Alloy,pin(4.65,-610.,-560.7).Transform(location));
                put(key+" nut",Graphite,nut(4.65,-560.7).Transform(location));
            }
            auto vertical=axis({0.,0.,0.},Z);
            auto block=ring({{17.,top+1.3},{30.,top+1.3},{35.,top+6.},
                 {37.,570.},{37.,583.},{44.,588.},{44.,603.},{42.,605.},
                 {40.,605.},{40.,613.},{33.,619.},{17.,619.}}).Transform(vertical);
            put("cushion",Seal,block);
            // Broad top flange and shallow concave edge between paired
            // heads. The narrower L return is a local clearance estimate.
            auto land=[](P p){return post(12.,603.1,609.,p.x,p.y,40);};
            auto flange=post(56.,603.1,609.,s>0.?0.:-10.,0.,64);
            auto root=s>0.?flange:post(26.,603.1,609.,8.,-30.);
            auto plate=Solid::Hull({flange,root,land(seats[1]),land(seats[2])})
                      +Solid::Hull({root,land(seats[0])});
            plate=plate-post(108.,601.,612.,-167.5,(seats[1].y+seats[2].y)*.5,128);
            auto carrier=post(46.4,587.,609.,0.,0.,64)+plate;
            for(auto p:seats)carrier=carrier-post(5.7,596.,614.,p.x,p.y);
            put("ring",Alloy,carrier-post(44.9,555.,625.,0.,0.,64));
            put("collar",Chrome,tubeWall(8.1,15.3,top+1.,618.5).Transform(vertical));
            Poly bridge{{-32.,0.},{-17.,-61.},{17.,-61.},{32.,0.},{17.,61.},{-17.,61.}};
            auto tray=pad(roundCorners(bridge,6.),620.,624.,1.2);
            for(double side:{-1.,1.}){
                auto rail=[&](double dx,double length,double w,double h){
                    Poly v{{side*dx,-length},{side*(dx+length*.24),0.},{side*dx,length}};
                    return prism(roundCorners(stroke(v,w),1.),622.,h);
                };
                tray=tray+rail(16.,57.,3.,10.)+rail(11.,31.,5.,5.);
            }
            put("bridge",Graphite,cleaned(tray-post(8.5,610.,640.,0.,0.)));
            put("bridge insert",Chrome,tubeWall(5.,7.35,top-31.,625.).Transform(vertical));

            // An inferred centre post and lower seat in the existing sleeve.
            // Recess both faces to clear its projecting ends. The lower lip
            // faces the eye, inside the wider drive bridge opening. The post
            // follows this bore only. No thread, locking or OE identity.
            auto centre=[&](const string& name,Mat mat,const Solid& shape){
                m.add("Subframes","Front Drive shelf centre "+name+suffix,mat,
                      move(shape.Transform(vertical)),Print::Skip,
                      "Inferred display joint in the model bore. No thread, retention or verified part match");
            };
            const double toe=top-31.;
            auto stem=ring({{0.,toe-11.2},{3.7,toe-11.2},{4.6,toe-10.3},
                  {4.6,625.3},{7.8,625.3},{7.8,624.2},{10.6,624.2},{11.,624.6},
                  {11.,626.4},{10.5,626.9},{0.,626.9}},56);
            auto cap=ring({{0.,626.2},{8.6,626.2},{8.6,631.6},{7.6,632.6},{0.,632.6}},6);
            centre("post",Alloy,stem+cap);
            centre("seat",Graphite,ring({{5.,toe-9.2},{9.7,toe-9.2},{10.6,toe-8.3},
                  {10.6,toe+6.1},{7.8,toe+6.1},{7.8,toe-.3},{5.,toe-.3}},56));

            auto rest=gate(roundCorners({{308.,602.2},{364.,602.2},{373.,590.},{380.,545.},
                      {414.,545.},{414.,553.},{390.,553.},{382.,598.},{369.,610.},{308.,610.}},4.),864.,966.);
            for(double x:{876.,949.}){
                rest=rest+gate(roundCorners({{366.,606.},{397.,590.},{397.,553.},{384.,549.}},
                                            3.),x,x+6.);
                rest=rest-post(6.5,530.,568.,x+3.,401.);
            }
            rest=rest+gate(roundCorners({{328.,608.},{390.,608.},{403.,629.},
                          {417.,629.},{417.,636.},{398.,636.},{385.,617.},{328.,617.}},2.),888.,939.);
            if(s<0.)rest=rest.Translate({-29.,0.,0.});
            m.add("Subframes","Front Drive shelf wing"+suffix,Alloy,hand(rest),Print::Skip,shelfNote);
        }
        auto ribsOnly=unite(ribs)^prism(plan(2.),558.,40.);
        auto casting=cleaned((frame+ribsOnly)-unite(cuts));
        m.add("Subframes","Front Drive shelf casting",Alloy,casting,Print::Skip,shelfNote);
    }

    void returns()const{
        // Nested webs retain the open front throat, two clevis bays and
        // drain gaps. Deliberately keep daylight between separate pressings.
        auto tie=sectionPrism(roundCorners({{560.,199.},{668.,199.},{651.,234.},
              {625.,245.},{594.,241.},{581.,221.},{562.,218.}},5.),91.,95.);
        tie=tie-sectionPrism(ellipse({616.,220.},{15.,10.},36),80.,100.);
        sub("Throat partition",Graphite,tie);
        for(const auto& part:foreAxle::webs()){
            auto body=profile::fromAxes(part.x,part.y,part.z,part.label);
            m.both("Subframes",part.label,part.finish,body.Transform(part.frame),Print::Skip,
                   "Estimated socket returns, pressed clearances and intermediate ring. No verified attachment or section");
        }
        // The first through-bush joins the two walls of the projecting
        // toe. Leave the adjacent aperture free.
        auto front=axis({416.,410.,0.},Z);
        auto sleeve=ring({{4.85,222.},{14.,222.},{16.,225.},{16.,228.},
                      {7.45,228.},{7.45,303.6},{11.,303.6},{11.,307.},{4.85,307.}});
        sub("Toe ferrule",Graphite,sleeve.Transform(front));
        auto f=axis({623.,375.,0.},Z);
        auto ferrule=ring({{3.9,199.},{11.,199.},{13.5,201.},{13.5,204.},{5.5,204.},
                         {5.5,307.4},{10.8,307.4},{10.8,311.4},{10.,312.4},{3.9,312.4}});
        sub("Forward sleeve",Alloy,ferrule.Transform(f),hardware);
        sub("Forward tube",Graphite,tubeWall(7.2,9.2,231.,300.).Transform(f));
    }

    void add()const{
        receivers();
        returns();
        shelf();
        saddles();
        stabilizer();
        steering();
        wishbone();
    }
};
} // namespace
void addFrontAxle(Model& model){Study{model}.add();}
} // namespace p2
