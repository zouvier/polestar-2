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
// Side faces of the 2024 donor show two mounting sites on the small
// spring foot and two under the linkage. The rail's return is narrow.
// Positions, folded sections and low captive collars are estimates.
// No threads, clamp force, ball sockets or pedestrian deployment model.
struct SideSeat {
    const char* name;
    double x,z,face,back,out;
};
constexpr SideSeat rail[]={{"rail forward",695.,800.,814.28,810.52,820.6},
                           {"rail aft",722.,804.,816.35,812.59,820.6},
                           {"shoe forward",1044.,843.,819.42,816.3,825.},
                           {"shoe aft",1150.,826.,815.81,812.31,825.}};
void sideFix(Items& kit,const SideSeat& p){
    Frame f=at({p.x,0.,p.z});
    double a=p.back-2.69,b=p.out+.42;
    std::string name=p.name;
    auto& screw=add(kit,name+" screw",Brake,f).y;
    screw.turn({{0,a},{2.28,a},{2.56,a+.34},{2.56,b},{5.3,b},
                {5.3,b+.97},{4.78,b+1.46},{0,b+1.46}},48);
    screw.extrude(ellipse({0,0},{4.56,4.56},6),b+.9,b+4.42);
    auto& nut=add(kit,name+" collar",Alloy,f).y;
    nut.turn({{2.88,p.back-2.32},{4.28,p.back-2.32},{4.96,p.back-1.84},
              {4.96,p.back},{2.88,p.back}},48);
}
void pad(Piece& part,const SideSeat& p){
    part.y.pin(5.62,p.face,p.out-1.,{p.x,p.z},48);
    part.y.bore(axis(3.11,p.face-1.,p.out+1.),{p.x,p.z},48);
}
void lidFix(Items& kit,const LidSeat& p){
    auto f=at({p.x,p.y,p.face});
    std::string name=p.name;
    double head=p.foot-p.face-.45;
    auto& screw=add(kit,name+" screw",Brake,f).z;
    screw.turn({{0,head-1.52},{5.74,head-1.52},{6.33,head-.85},{6.33,head},
                  {3.,head},{3.,7.76},{2.41,8.35},{0,8.35}},48);
    screw.extrude(ellipse({0,0},{5.16,5.16},6),head-4.95,head-.8);
    auto& nut=add(kit,name+" nut",Alloy,f);
    nut.z.pin(6.4,.4,3.6,{0,0},48);
    nut.z.extrude(ellipse({0,0},{5.48,5.48},6),3.2,7.32);
    nut.z.bore(axis(3.36,-1.,9.),{0.,0.},48);
    nut.y.cut.push_back({profile::Feature::Extrusion,
        {{-8.,-1.},{8.,-1.},{8.,1.65+8.*p.slope},{-8.,1.65-8.*p.slope}},{},-9.,9.});
}
void landing(Piece& part,const LidSeat& p){
    // Machine a raked seat at the support face. Keep the screw vertical.
    part.z.pin(7.32,p.foot,p.face-3.7,{p.x,-p.y},56);
    part.z.pin(5.55,p.face-4.5,p.face+1.,{p.x,-p.y},56);
    part.z.bore(axis(3.53,p.foot-1.,p.face+2.),{p.x,-p.y},48);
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
        {1114.,877.},{1087.,870.},{1034.,852.}},4.,5),820.6,825.);
    for(int i:{2,3})pad(shoe,rail[i]);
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
        {700.,825.5},{683.,825.5}},3.,5),817.,820.6);
    lug.y.extrude(rect(679.,820.5,701.,825.5,1.6,5),796.,819.);
    lug.y.extrude(roundCorners({{679.,822.},{701.,822.},{700.,840.},
        {695.,846.},{685.,846.},{680.,840.}},3.,5),795.,800.);
    bush(lug,springBase,791.,800.,9.86,4.94);
    for(int i:{0,1})pad(lug,rail[i]);
    spindle(kit,"rail boss",springBase,777.44,800.6,4.46);
    spindle(kit,"upper eye pin",springHead,758.4,790.56,4.46);
    for(const auto& p:rail)sideFix(kit,p);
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
            list.push_back({{p.x,s*p.y,p.face},Z,3.63,6.,48});
        if(part==(s>0?"Front fender stay R":"Front fender stay L"))for(const auto& p:rail)
            list.push_back({{p.x,s*(p.face-1.5),p.z},Y,3.17,4.,48});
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
