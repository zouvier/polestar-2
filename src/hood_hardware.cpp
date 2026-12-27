#include "hood_hardware.hpp"
#include "bonnet_form.hpp"
#include "p2/linkages.hpp"
#include <stdexcept>

namespace p2::bonnet {
namespace {
using Items=std::vector<Piece>;
using Frame=manifold::mat3x4;
using profile::axis;
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
Frame at(V p){return {X,Y,Z,p};}
Piece& add(Items& kit,std::string name,Mat color,Frame frame=at(V{0.})){
    return kit.emplace_back(Piece{"Hood "+name,color,frame,{},{},{}});
}
// The donor shows two sites on each spring foot and two on each shoe.
// B025 positions 3, 4 and 7 suggest M8x20 SEMS on the lid, M8x25
// flange screws on the shoes and M6x14 on the spring rail. Assignment
// is provisional. Length starts under the hex (including the captive
// washer) or at the flange bearing face. All seats, heads, bores and
// contact offsets are estimates in mm. Smooth envelopes stand in for
// threads. No clamp force, ball sockets or pedestrian deployment model.
constexpr double m8Radius=4.,hexRadius=13./std::numbers::sqrt3;
constexpr double passage(double r){return r+.5;}
constexpr double sheetBore(double r){return r+.6;}
constexpr double receiver(double r){return r+.18;}
// Keep a small inspection gap between each bearing face and its plate.
constexpr double witness=.28,washer=1.6,seatDepth=7.3;

struct SideSeat {
    const char* name;
    double x,z,face,back,rake;
};
struct SideJoint {
    SideSeat sites[2];
    double inner,outer;                 // bracket faces in Y
    double radius,length,flange,hex,height; // flange and hex are radii
    double barrel,pad,protrusion;
};
// The narrow return turns in opposite directions at the two brackets.
// The third catalogue dimension on the spring fixing is treated as
// flange OD. Each receiver clears the web behind the return separately.
constexpr SideJoint rail{
    {{"rail forward",695.,800.,813.74,810.94,-.077},
     {"rail aft",722.,804.,815.82,813.,-.077}},
    817.,820.6,3.,14.,8.6,10./std::numbers::sqrt3,5.2,4.75,5.15,.75};
constexpr SideJoint shoeMount{
    {{"shoe forward",1044.,843.,819.32,816.30,.012},
     {"shoe aft",1150.,826.,815.48,812.80,.064}},
    820.6,825.,m8Radius,25.,8.7,hexRadius,6.3,6.,6.25,2.9};

// Face both ends of the stack to the same rake. A Z extrusion uses
// X and negative Y in the sketch, keeping the screw axis transverse.
void seatCut(profile::Recipe& z,P centre,double face,double rake,bool outside){
    double x=centre.x,h=face+(outside?-2.:2.);
    z.cut.push_back({profile::Feature::Extrusion,
        {{x-7.,-h},{x+7.,-h},{x+7.,-face+7.*rake},{x-7.,-face-7.*rake}},
        {},centre.y-7.,centre.y+7.});
}
void pads(Piece& part,const SideJoint& joint){
    for(const auto& p:joint.sites){
        P centre{p.x,p.z};
        // Restore the full bearing width at the rolled plate edge.
        part.y.pin(joint.flange+.7,joint.inner,joint.outer,centre,64);
        part.y.pin(joint.pad,p.face-.6,joint.outer-1.,centre,64);
        seatCut(part.z,centre,p.face,p.rake,true);
        part.y.bore(axis(passage(joint.radius),p.face-1.,joint.outer+1.),centre,64);
    }
}
void sideFix(Items& kit,const SideJoint& joint){
    const double head=joint.outer+witness,tip=head-joint.length;
    const double r=joint.radius,flange=joint.flange,hex=joint.hex;
    const double end=tip+joint.protrusion,bore=receiver(r);
    for(const auto& p:joint.sites){
        auto frame=at({p.x,0.,p.z});
        std::string name=p.name;
        auto& screw=add(kit,name+" screw",Brake,frame).y;
        screw.turn({{0,tip},{r-.5,tip},{r,tip+.5},{r,head},{flange-.3,head},
                    {flange,head+.3},{flange,head+1.06},{hex-1.2,head+1.97},{0,head+1.97}},64);
        screw.extrude(ellipse({0,0},{hex,hex},6),head+.94,head+joint.height);
        // The collar bears behind the stay. Local relief in the web
        // clears the barrel without including that panel in the stack.
        auto& nut=add(kit,name+" collar",Alloy,frame);
        nut.y.turn({{bore,end},{joint.barrel-.45,end},{joint.barrel,end+.45},
                    {joint.barrel,p.back-1.8},{joint.pad,p.back-1.55},
                    {joint.pad,p.back+.6},{bore,p.back+.6}},64);
        seatCut(nut.z,{0.,0.},p.back,p.rake,false);
    }
}
void lidFix(Items& kit,const LidSeat& p){
    auto f=at({p.x,p.y,p.face});
    std::string name=p.name;
    const double head=-seatDepth-witness-washer,tip=head+20.;
    // The SEMS head and captive washer remain one selectable solid.
    auto& screw=add(kit,name+" screw",Brake,f).z;
    screw.turn({{0,head-.7},{6.25,head-.7},{6.25,head},{8.8,head},{9.,head+.2},
                {9.,head+washer-.2},{8.8,head+washer},{m8Radius,head+washer},
                {m8Radius,tip-.65},{3.35,tip},{0,tip}},64);
    screw.extrude(ellipse({0,0},{hexRadius,hexRadius},6),head-5.3,head-.16);
    auto& nut=add(kit,name+" nut",Alloy,f);
    nut.z.pin(8.,-.3,3.6,{0,0},64);
    nut.z.extrude(ellipse({0,0},{hexRadius,hexRadius},6),3.2,8.8);
    nut.z.bore(axis(receiver(m8Radius),-1.,10.),{0.,0.},64);
    nut.y.cut.push_back({profile::Feature::Extrusion,
        {{-9.,-1.},{9.,-1.},{9.,1.12+9.*p.slope},{-9.,1.12-9.*p.slope}},{},-9.,9.});
}
void landing(Piece& part,const LidSeat& p){
    // Wrap the folded bracket around the washer. The open underside
    // brings the bearing face up close to the raked inner pressing.
    P centre{p.x,-p.y};
    part.z.pin(12.6,p.face-23.,p.face-4.,centre,64);
    part.z.pin(7.,p.face-4.5,p.face+1.,centre,64);
    part.z.bore(axis(10.,p.foot-16.,p.face-seatDepth),centre,64);
    part.z.bore(axis(passage(m8Radius),p.face-seatDepth-1.,p.face+2.),centre,64);
    double z=p.face-p.setback;
    part.y.cut.push_back({profile::Feature::Extrusion,
        {{p.x-8.,z-8.*p.slope},{p.x+8.,z+8.*p.slope},
         {p.x+8.,z+5.},{p.x-8.,z+5.}},{},p.y-8.,p.y+8.});
}
void spindle(Items& kit,std::string name,V centre,double low,double high,double radius){
    auto& post=add(kit,name,Graphite,at({centre.x,0.,centre.z})).y;
    post.turn({{0,low-1.88},{5.28,low-1.88},{6.33,low-1.26},{6.33,low},
               {radius,low},{radius,high},{6.94,high},{6.94,high+1.74},
               {5.8,high+2.67},{0,high+2.67}},56);
}
void band(Piece& part,const Poly& outline,double y,double width){
    part.y.extrude(roundCorners(outline,6.,7),y,y+width);
}
void bush(Piece& p,V v,double start,double end,double ro,double ri){
    p.y.pin(ro,start,end,{v.x,v.z},56);
    p.y.bore(axis(ri,start-10.,end+10.),{v.x,v.z},56);
}
void arm(Items& kit,std::string name,V start,V end,double y,double bend){
    auto& link=add(kit,name,Paint);
    auto direction=normalize(P{end.x-start.x,end.z-start.z});
    P side{-direction.y,direction.x},p{start.x,start.z},q{end.x,end.z};
    auto r=p+.45*(q-p)+bend*side;
    band(link,{p-side*10.,r-side*8.,q-side*9.,q+side*9.,r+side*8.,p+side*10.},y,6.);
    for(auto v:{start,end})bush(link,v,y,y+6.,10.5,5.2);
}
void hinges(Items& kit){
    using namespace links;
    auto& upper=add(kit,"upper bracket",Paint);
    // Preserve the two hood lands while bringing the eye below the first.
    band(upper,{{989,908},{996,894},{1009,891},{1020,912},{1034,915},{1085,915},{1150,909},{1193,932},
                {1198,945},{1163,947},{1106,942},{1038,936},{995,922}},767,5);
    band(upper,{{997,905},{1007,896},{1020,916},{1045,922},{1041,938},{995,920}},759,12);
    band(upper,{{1094,928},{1133,923},{1183,933},{1185,951},{1143,948},{1095,944}},763,8);
    // This transverse fold reaches the outboard links from the same
    // mounting lands. The depth and individual bearing widths are estimates.
    band(upper,{{1178,938},{1200,938},{1203,948},{1178,950}},769,42);
    band(upper,{{1185,940},{1210,920},{1265,915},{1318,928},{1341,936},
                {1336,951},{1320,952},{1258,939},{1194,949}},808.,5);
    bush(upper,hoodEndA,805.,812.,8.1,5.15);
    bush(upper,hoodEndB,809.,818.,8.1,5.15);
    bush(upper,springHead,759.,777.,8.65,4.94);
    for(const auto& p:lidSeats)landing(upper,p);
    auto& shoe=add(kit,"hinge shoe",Paint);
    // Fold over the stay to the pierced return. Stack the two links
    // on opposite faces within the existing opening beside the cowl.
    band(shoe,{{1077,867},{1107,871},{1131,864},{1160,879},{1197,889},{1211,889},
               {1222,869},{1239,867},{1246,874},{1243,889},
               {1220,903},{1175,898},{1128,887},{1079,883}},809,7);
    shoe.y.extrude(roundCorners({{1073.,865.},{1092.,865.},{1114.,872.},
        {1114.,877.},{1092.,870.3},{1073.,870.3}},2.,5),811.,823.);
    shoe.y.extrude(roundCorners({{1034.,833.},{1070.,831.},{1160.,816.},{1160.,837.},
        {1114.,877.},{1087.,870.},{1034.,852.}},4.,5),shoeMount.inner,shoeMount.outer);
    pads(shoe,shoeMount);
    bush(shoe,hoodFootA,805.,815.,8.1,5.15);
    bush(shoe,hoodFootB,810.,818.,8.1,5.15);
    arm(kit,"hinge forward link",hoodFootA,hoodEndA,798.,5.);
    arm(kit,"hinge aft link",hoodFootB,hoodEndB,819.,-5.);
    spindle(kit,"forward spindle",hoodFootA,797.1,816.7,4.55);
    spindle(kit,"aft spindle",hoodFootB,808.4,825.7,4.55);
    spindle(kit,"upper forward spindle",hoodEndA,797.1,813.7,4.55);
    spindle(kit,"upper aft spindle",hoodEndB,807.3,825.7,4.55);
    for(const auto& p:lidSeats)lidFix(kit,p);
}
void support(Items& kit){
    using namespace links;
    auto& lug=add(kit,"rail lug",Paint);
    // Loose 32234554/55 suggest a 27 mm pitch and about 38 mm
    // perpendicular to it. The return and transverse pin are estimates.
    lug.y.extrude(roundCorners({{683.,792.},{730.,796.},{730.,811.},{713.,813.},
        {700.,825.5},{683.,825.5}},3.,5),rail.inner,rail.outer);
    lug.y.extrude(rect(679.,820.5,701.,825.5,1.6,5),796.,819.);
    lug.y.extrude(roundCorners({{679.,822.},{701.,822.},{700.,840.},
        {695.,846.},{685.,846.},{680.,840.}},3.,5),795.,800.);
    bush(lug,springBase,791.,800.,9.86,4.94);
    pads(lug,rail);
    spindle(kit,"rail boss",springBase,777.44,800.6,4.46);
    spindle(kit,"upper eye pin",springHead,758.4,790.56,4.46);
    sideFix(kit,rail);
    sideFix(kit,shoeMount);
}
void spring(Items& kit){
    auto foot=links::springBase,head=links::springHead;
    auto u=normalize(head-foot),w=cross(u,Y);
    Frame line{Y,u,-w,foot};
    double span=length(head-foot),lip=span-280.;
    // The glass-side case slides over the rod. Both hollow ends receive
    // separate bored eyes with axial tenons. Internal piston omitted.
    auto& cover=add(kit,"strut case",Seal,line).y;
    cover.turn({{5.4,lip},{7,lip},{7,lip+3},{10,lip+5},{10,lip+12},{9.5,lip+14},
        {9.5,span-24},{8,span-22},{8,span-11},{4.15,span-11},{4.15,span-27},
        {0,span-27},{0,span-54},{5.4,span-54}},64);
    auto& guide=add(kit,"strut guide",Graphite,line).y;
    guide.turn({{4.8,lip-5.},{6.85,lip-5.},{7.,lip-3.},{7.,lip-.42},{4.8,lip-.42}},64);
    auto& rod=add(kit,"strut rod",Chrome,line).y;
    rod.turn({{4.15,11},{6.1,11},{6.1,29},{4,31},{4,256},{0,256},{0,27},{4.15,27}},64);
    for(bool top:{false,true}){
        auto& eye=add(kit,top?"strut upper eye":"strut lower eye",Graphite,
            Frame{top?-u:u,Y,top?-w:w,top?head:foot});
        eye.y.turn({{4.98,-6.},{8.,-6.},{10.,-3.5},{10.,3.5},{8.,6.},{4.98,6.}},56);
        eye.x.pin(3.73,7.,26.45,{0,0},48);
    }
}
} // namespace
std::vector<Piece> fittings(){
    Items kit;
    hinges(kit);support(kit);spring(kit);
    return kit;
}
void holes(const std::string& part,std::vector<openings::Hole>& list){
    if(part=="Hood inner pressing")apertures(list);
    for(double s:{-1.,1.}){
        if(part=="Hood inner pressing")for(const auto& p:lidSeats)
            list.push_back({{p.x,s*p.y,p.face},Z,sheetBore(m8Radius),6.,64});
        for(const auto* joint:{&rail,&shoeMount})for(const auto& p:joint->sites){
            if(part==(s>0?"Front fender stay R":"Front fender stay L"))
                list.push_back({{p.x,s*(p.face+p.back)*.5,p.z},Y,sheetBore(joint->radius),4.,64});
            if(part==(s>0?"Front upper rail web R":"Front upper rail web L"))
                list.push_back({{p.x,s*(p.back-7.),p.z},Y,joint->barrel+.55,7.,64});
        }
    }
}
void slots(const std::string& part,std::vector<openings::Slot>& list){
    if(part=="Hood inner pressing")windows(list);
    if(part=="Front side service shroud L"||part=="Front side service shroud R"){
        // Open-car views show a longitudinal spring channel inside the
        // fender. The clearance envelope here is particular to this model.
        double y=part.ends_with(" R")?788.:-788.;
        list.push_back({{{810.,y,860.},Z},rect(-135.,-17.5,135.,17.5,5.,8),-40.,40.});
    }
}
void install(Model& m){
    for(const auto& p:fittings()){
        auto shape=profile::fromAxes(p.x,p.y,p.z,p.label).Transform(p.frame);
        if(shape.Decompose().size()!=1)throw std::runtime_error("Disconnected "+p.label);
        m.both("Bonnet hardware",p.label,p.finish,shape,Print::Skip,
               "Donor-based four-bar study. Mounts, dimensions, fasteners and travel unmeasured");
    }
}
} // namespace p2::bonnet
