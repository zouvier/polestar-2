#include "shield_fittings.hpp"
#include "p2/front_floor.hpp"
#include "front_sections.hpp"
#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace p2::foredeck {
namespace {
constexpr auto guard="Front splash shield",tray="Front service shield",stay="Front lower transverse panel";
const Poly arc={{63.,131.},{85.,388.},{184.,607.},{337.,762.}};
const Poly mainFix={{332.,0.},{332.,360.},{430.,487.},{686.,283.}};
const Poly sideFix={{485.,503.},{680.,461.},{799.,447.}};
const Poly aftFix={{1014.,349.},{1014.,191.}};
constexpr auto duct="Lower radiator support";
const Poly rearSeats={{976.,226.},{976.,-231.},{867.,-83.}};

double curve(const Poly& rows,double y){
    if(y<=rows.front().x)return rows.front().y;
    size_t i=1;
    while(i<rows.size()&&y>rows[i].x)++i;
    if(i==rows.size())return rows.back().y;
    auto a=rows[i-1],b=rows[i];
    return mix(a.y,b.y,(y-a.x)/(b.x-a.x));
}
double base(double x){
    return 146.+30.*sqr(clamp((590.-x)/425.))+4.1*ease((x-935.)/437.);
}
double edge(double y){
    // Inside edge of the lower lip at the rear of its turned flange.
    static const Poly outer={{0.,75.},{130.,77.},{195.,80.},{260.,84.},{324.,91.},
        {386.,99.},{444.,112.},{498.,132.},{550.,161.},{598.,195.},{643.,235.},
        {686.,280.},{716.,315.},{733.,332.},{751.,349.},{769.,362.},{785.,371.},
        {796.,376.},{805.,384.},{816.,406.},{830.,453.}};
    return curve(outer,y);
}
double heel(double x){
    static const Poly z={{0.,216.},{120.,216.},{150.,214.8},{185.,211.5},{225.,206.6},
        {271.,200.2},{306.,195.3},{337.,191.1},{360.,187.8},{383.,184.3},{410.,182.},{453.,180.}};
    return curve(z,x)-nose::returnDrop(x);
}
double flare(double x,double y){
    double e=edge(y);
    // Leave an interleaved lip above the bumper return. Gradually lose
    // the slope toward the flatter middle shield.
    double entry=heel(x)+5.95;
    double blend=ease((x-e-9.)/std::min(186.,std::max(50.,456.-e)));
    return mix(entry,base(x)+16.97+4.*ease((y-519.)/210.),blend);
}
template<typename Fn>void bothSides(const Poly& points,Fn fn){
    for(auto p:points){fn(p);if(p.y!=0)fn({p.x,-p.y});}
}
BodyPanel shield(){
    // Aft edge with three rectangular ears, followed by the two
    // shoulders and a broader return immediately ahead of each tyre.
    static const Poly rear={{0.,360.},{41.,360.},{48.,358.},{53.,347.},{54.,292.},
        {58.,281.},{70.,280.},{289.,280.},{302.,281.},{308.,298.},{310.,347.},
        {318.,359.},{396.,398.},{426.,411.},{444.,422.},{451.,449.},
        {466.,452.},{507.,452.},{528.,447.},{550.,444.},{731.,446.},{806.,449.},{824.,445.}};
    std::vector<double> ys;
    for(auto a:rear)ys.push_back(a.x);
    for(double y:{9.,23.,62.,107.,117.,123.,136.,142.,187.,197.,203.,216.,223.,244.,
             262.,269.,276.,333.,339.,353.,361.,368.,375.,384.,395.,403.,414.,421.,
             437.,456.,479.,492.,541.,564.,584.,596.,602.,607.,613.,618.,624.,
             641.,655.,675.,692.,714.,733.,744.,750.,755.,761.,767.,774.,781.,791.,
             794.,799.,810.,815.,820.})ys.push_back(y);
    for(double center:{62.,185.,309.})for(double d:{-38.,-28.,-23.,-17.,16.,23.,28.,38.})
        ys.push_back(center+d);
    std::sort(ys.begin(),ys.end());
    ys.erase(std::unique(ys.begin(),ys.end()),ys.end());
    Patch p{guard,{},false};
    int count=int(ys.size())-1;
    for(int i=-count;i<=count;++i){
        double y=ys[std::abs(i)],reach=curve(rear,y);
        double tab=0.;
        for(auto q:arc)tab=std::max(tab,ease((30.-std::abs(y-q.y))/12.));
        double start=edge(y)-7.-(21.+4.3*ease((y-486.)/70.))*tab;
        auto& row=p.poles.emplace_back();
        for(double t:{0.,.025,.057,.09,.12,.147,.173,.19,.22,.275,.33,.41,.52,.62,.71,
                     .768,.806,.825,.841,.855,.876,.92,.953,.981,1.}){
            double x=mix(start,reach,t);
            double rib=0.;
            for(double h:{62.,185.,309.})
                rib=std::max(rib,ease((28.-std::abs(y-h))/9.));
            double outer=ease((33.-std::abs(y-430.))/15.);
            double line=ease((x-101.)/19.)*ease((255.-x)/15.);
            double z=flare(x,y)+(5.1*rib+10.3*outer)*line;
            row.emplace_back(x,i<0?-y:y,z);
        }
    }
    return {guard,closeSheet(p,{0.,0.,4.1})};
}
double serviceWidth(double x){
    static const Poly sides={{292.,365.},{301.,383.},{370.,493.},{392.,525.},
          {408.,531.},{459.,531.},{488.,529.},{504.,501.},{551.,481.},{607.,468.},
          {622.,470.},{655.,480.},{762.,471.},{805.,460.},{821.,442.},{825.,411.},
          {830.,400.},{856.,398.},{1034.,398.}};
    return curve(sides,x);
}
double serviceZ(double x,double y){
    double d=30.;
    for(auto q:mainFix)d=std::min(d,length(P{x,y}-q));
    // Seven countersunk wells and the five long and two short stiffeners.
    double amount=ease((x-350.)/48.)*ease((996.-x)/55.);
    double rib=0.;
    for(double h:{0.,152.,304.,408.}){
        double roll=ease((21.-std::abs(y-h))/9.);
        if(h>400.)roll*=ease((x-429.)/19.)*ease((644.-x)/58.);
        rib=std::max(rib,roll);
    }
    return base(x)+6.3*(1.-amount*rib*ease((d-20.)/10.))+5.*ease((30.-d)/13.);
}
BodyPanel service(){
    Patch p{tray,{},false};
    std::vector<double> ys{0,8,13,18,23,35,76,111,190,220,252,262,277,281,
        289,297,302,314,320,328,337,345,356,365,377,390,401,415,420,426,439,456,468,484,497,508,519,531};
    for(double d:{-34.,-24.,-20.,-13.,13.,20.,24.,34.})ys.push_back(152.+d);
    std::sort(ys.begin(),ys.end());
    int count=int(ys.size())-1;
    for(double x:{292.,295.,301.,307.,313.,320.,330.,339.,350.,356.,363.,372.,388.,397.,403.,
                  409.,417.,425.,430.,439.,447.,454.,461.,476.,485.,492.,504.,528.,561.,594.,
                  614.,625.,636.,651.,658.,664.,670.,678.,686.,696.,703.,711.,722.,740.,
                  760.,792.,805.,815.,821.,825.,830.,842.,865.,906.,942.,963.,978.,996.,1015.,1028.,1034.}){
        auto& row=p.poles.emplace_back();
        for(int j=-count;j<=count;j++){
            double y=ys[std::abs(j)],w=serviceWidth(x);
            if(y>337.)y=mix(337.,w,(y-337.)/(531.-337.));
            row.emplace_back(x,j<0?-y:y,serviceZ(x,y));
        }
    }
    return {tray,closeSheet(p,{0.,0.,4.6})};
}
BodyPanel transverse(){
    Patch p{stay,{},false};
    for(double x:{995.,1004.,1015.,1036.,1043.,1057.,1073.,1090.,1109.,1128.,1158.,1194.,
                  1220.,1251.,1276.,1294.,1311.,1344.,1370.,1390.,1402.,1409.,1414.}){
        auto& row=p.poles.emplace_back();
        double width=387.+68.*ease((x-1030.)/80.)+185.*ease((x-1256.)/117.);
        for(int i=-4;i<=4;i++)for(auto a:Poly{{-58,0},{-39,0},{-29,0},{-23,1},{-18,1},{16,1},{22,1},{30,0},{38,0}}){
            double y=116.*i+a.x;
            y*=width/522.;
            double fold=9.1*ease((1089.-x)/52.);
            double z=base(x)+5.9+fold-5.9*a.y*ease((x-1084.)/43.)*ease((1395.-x)/37.)
                       +10.*ease((std::abs(y)-462.)/163.);
            row.emplace_back(x,y,z);
        }
        row.emplace_back(x,width,base(x)+5.9+9.1*ease((1089.-x)/52.)+10.*ease((width-462.)/163.));
    }
    return {stay,closeSheet(p,{0.,0.,4.5})};
}
BodyPanel support(){
    // The MY24 removal view shows another plate with transverse draws
    // and two shoulders once the main shield is removed. Reconstruct
    // this layer independently from the large longitudinal ribs.
    Patch p{duct,{},false};
    for(auto k:Poly{{248,306},{252,335},{260,358},{272,385},{289,402},{313,419},{327,437},
                 {341,452},{354,471},{369,491},{382,508},{397,516},{412,518},{433,519},
                 {448,516},{455,510},{463,484},{472,478},{497,465},{517,448},{525,432},
                 {539,392},{558,374},{580,361},{608,352},{622,348},{637,339},{646,323},{649,290}}){
        double x=k.x;
        auto& row=p.poles.emplace_back();
        for(int j=0;j<=42;j++){
            double u=greville(j,43)*2.-1.,y=u*k.y;
            double z=base(x)+25.1+6.2*ease((312.-x)/65.);
            for(double across:{360.,476.,574.})
                z+=6.7*ease((27.-std::abs(x-across))/14.)*ease((.88-std::abs(u))/.21);
            row.emplace_back(x,y,z+3.8*ease((std::abs(y)-380.)/90.));
        }
    }
    return {duct,closeSheet(p,{0,0,4.8})};
}
// Fit references only. The large seven and the smaller perimeter
// retainers are separate operations in the MY24 bumper instructions.
// Spotfaces align the flange of each screw with the sloping return.
// These are local surface stations, not prescribed drilling coordinates.
double bearing(P p){
    return p.x==63.?201.56:p.x==85.?201.72:p.x==184.?197.28:190.07;
}
double backSeat(P p){
    // Opposing clamp land. The thin return stays continuous under
    // the annular foot of the air guide, with .12 mm model relief.
    return p.x==63.?203.8:p.x==85.?203.8:p.x==184.?199.03:192.28;
}

// Installed envelopes of a removable collar and a support sleeve with
// a rolled lip. This is one inferred stack for the short screws. Depths
// are +Z from the unchanged head plane. Bracket the two faces of the
// tray and the support at their annular lands, allowing for their rake.
// The last pair grips only the lower wall of the hollow rear rail.
struct Grip {double trayIn,trayOut,supportIn,supportOut;};
Grip grip(P p){
    if(p.x==332.){
        if(!p.y)return {1.89,8.32,17.54,24.49};
        return {1.89,8.32,16.72,22.45};
    }
    if(p.x==430.)return {2.04,8.04,19.89,25.94};
    if(p.x==686.)return {2.35,7.74,12.16,15.44};
    throw std::logic_error("No tray sleeve section for this station");
}
void guide(profile::Recipe& collar,Grip g){
    // Removable shoulder in the 10.8 tray opening. The small axial break
    // lets this collar leave with the service shield below the fixed lip.
    collar.turn({{3.72,.22},{7.96,.22},{8.2,.46},{8.2,g.trayIn},{4.86,g.trayIn},
                 {4.86,g.trayOut-.24},{3.72,g.trayOut-.24}},48);
}
void railKeeper(profile::Recipe& sleeve,Grip g){
    double b=g.trayOut,c=g.supportIn,d=g.supportOut;
    // The rear rail retains its parallel faces and shorter sleeve.
    // The neck clears the existing 10.4 opening in the lower wall.
    double end=std::max(d+2.6,22.7);
    sleeve.turn({{3.72,b},{6.8,b},{6.8,b+.86},{5.05,b+1.52},
                 {5.05,c-1.52},{6.8,c-.86},{6.8,c},{4.86,c},
                 {4.86,d},{6.8,d},{6.8,d+.74},{4.86,d+1.84},
                 {4.86,end-.36},{4.5,end},{3.26,end},
                 {3.26,b+.65},{3.72,b+.19}},48);
}
// Estimated swaged shape in service, independent of the catalogue screw.
// A section across each draw approximates the lower skin of the support.
// Face both shoulders on that section so the neck stays on the original
// vertical bore. For the off-centre pair at x=332, local X follows
// the oblique draw toward each side of the vehicle.
void formedKeeper(Fastener& part,Grip g,P at){
    Poly skin;
    double relief=.17;
    if(at.x==430.){
        skin={{-7.25,20.90},{7.25,20.12}};
    }else if(at.y==0.){
        skin={{-7.25,17.78},{-4.5,17.85},{0.,18.34},{4.5,19.04},{7.25,19.52}};
    }else{
        double a=std::copysign(70.*pi/180.,at.y);
        part.frame[0]={std::cos(a),std::sin(a),0.};
        part.frame[1]={-std::sin(a),std::cos(a),0.};
        skin={{-7.25,17.25},{-4.5,17.31},{0.,17.33},{4.5,17.11},{7.25,16.95}};
        relief=.21;
    }
    const double b=g.trayOut,c=g.supportIn,d=g.supportOut,end=d+2.6;
    // Leave the two lands joined outside the finished diameter while
    // forming the blank. One radial trim and one bore finish the part.
    Poly lands={{-7.25,c-.58},{7.65,c-.58},{7.65,d+.53},{-7.25,d+.53}};
    for(auto p:skin)lands.push_back({p.x,p.y+4.8+relief});
    for(auto it=skin.rbegin();it!=skin.rend();++it)lands.push_back({it->x,it->y-relief});
    part.y.extrude(lands,-7.25,7.25);
    part.z.turn({{0.,b},{6.8,b},{6.8,b+.86},{5.05,b+1.52},{5.05,c-1.52},
                 {6.8,c-.86},{6.8,c-.42},{4.86,c-.42},{4.86,d+.38},
                 {6.8,d+.38},{6.8,d+.74},{4.86,d+1.84},{4.86,end-.36},
                 {4.5,end},{0.,end}},48);
    part.z.bore({{6.8,c-1.1},{11.,c-1.1},{11.,d+1.1},{6.8,d+1.1}},{},48);
    part.z.bore({{0.,b-1.},{3.72,b-1.},{3.72,b+.19},{3.26,b+.65},
                 {3.26,end+1.},{0.,end+1.}},{},48);
}
// Removable three-piece study at the four overlapping aft bores only.
// +Z from the existing screw bearing. The lower guide is a top hat in
// the service shield. Its flange fits the small under-head allowance.
// The independent spacer can leave with the shield, sliding off the
// barrel. The flanged keeper can lift free of the transverse panel.
void edgeGuide(profile::Recipe& guide){
    guide.turn({{3.32,.16},{7.25,.16},{7.45,.36},{7.45,.66},
                {3.66,.66},{3.66,5.12},{3.53,5.25},{3.18,5.25},
                {3.18,.30}},48);
}
void edgeSpacer(profile::Recipe& spacer){
    // Opposed lands in the 4.10 gap, with relief for the panel rake.
    spacer.turn({{4.11,5.73},{7.10,5.73},{7.40,6.03},{7.40,9.04},
                 {7.10,9.34},{4.11,9.34},{3.89,9.12},{3.89,5.95}},48);
}
void edgeKeeper(profile::Recipe& nut){
    // Slip in through the unchanged 7.70 transverse opening. Run the
    // smooth barrel into the spacer so the short tip beyond the panel
    // is not the only axial overlap. Opposed flats on the upper flange.
    nut.turn({{3.24,5.97},{3.66,5.97},{3.66,14.32},{7.16,14.32},
              {7.44,14.60},{7.44,16.18},{7.08,16.54},{3.38,16.54},
              {3.08,16.24},{3.08,6.13}},48);
    for(double x:{-7.6,7.6})
        nut.cut.push_back({profile::Feature::Extrusion,rect(x-1.5,-9.,x+1.5,9.),{},14.,17.});
}
// The forward clip straddles the existing 4.1 splash return, just
// outboard of the main seat. A short jog drops the barrel behind the
// edge. Its counterbore locates the bridge without piercing the guard.
// Release aft with the service shield and its bridge lowered.
void sideClip(Fastener& part,double hand){
    auto p=sideFix.front();
    P c{p.x,-hand*p.y};
    part.y.extrude(roundCorners({{445.6,164.72},{454.,164.72},{463.,161.24},
        {494.,161.24},{494.,164.35},{467.,164.35},{455.5,172.42},
        {445.6,172.42},{445.6,170.8},{452.55,170.8},{452.55,165.9},
        {445.6,165.9}},.56,5),hand>0.?495.:-511.,hand>0.?511.:-495.);
    part.z.turn({{0.,163.4},{7.45,163.4},{7.45,165.1},{6.85,168.05},
                 {6.50,168.4},{0.,168.4}},48);
    part.z.add.back().center=c;
    part.z.bore({{0.,160.},{5.32,160.},{5.32,162.78},{3.25,162.78},
                 {3.08,162.95},{3.08,168.18},{3.30,168.4},{3.30,169.},{0.,169.}},c,48);
}
// Index the forward bearing faces to the local tray slope. Keep the
// screw axis vertical through both faces. Dimensions in vehicle mm.
double sideLand(double dx){
    auto p=sideFix.front();
    double slope=(serviceZ(p.x+8.,p.y)-serviceZ(p.x-8.,p.y))/16.;
    return serviceZ(p.x,p.y)+slope*dx;
}
// Removable top hats like the aft guides. Shorten the neck to avoid
// bottoming on the bridge before the two faces can approach the tray.
void sideGuide(Fastener& part,bool front){
    if(!front){
        part.z.turn({{3.32,.16},{7.25,.16},{7.45,.36},{7.45,.66},{3.66,.66},
                     {3.66,4.82},{3.53,4.95},{3.18,4.95},{3.18,.30}},48);
        return;
    }
    double head=sideLand(0.)-.88;
    part.y.extrude({{-8.,.32},{8.,.32},{8.,sideLand(8.)-head-.18},
                    {-8.,sideLand(-8.)-head-.18}},-8.,8.);
    part.z.turn({{0.,.16},{7.31,.16},{7.45,.30},{7.45,.38},{3.66,.38},
                 {3.66,4.67},{3.53,4.8},{0.,4.8}},48);
    part.z.bore({{7.45,0.},{12.,0.},{12.,1.2},{7.45,1.2}},{},48);
    part.z.bore({{0.,0.},{3.32,0.},{3.32,.16},{3.18,.30},{3.18,5.},{0.,5.}},{},48);
}
// One ribbed bridge per side travels with the service shield. The step
// bears under the rail end, without a hook inside the rail. Smooth envelope
// estimates only. No spring, thread, preload or capacity is inferred.
void sideKeeper(Fastener& part,double hand){
    auto pad=[&](Poly shape,double fillet,double lo,double hi){
        auto plan=roundCorners(shape,fillet,5);
        for(auto& p:plan)p.y*=-hand;
        if(hand>0.)std::reverse(plan.begin(),plan.end());
        part.z.extrude(plan,lo,hi);
    };
    pad({{475.,492.},{509.,492.},{580.,449.},{658.,447.},{659.,467.},
         {584.,470.},{506.,513.},{475.,513.}},4.,159.35,160.97);
    auto nose=sideFix.front();
    part.y.extrude(roundCorners({{nose.x-8.5,sideLand(-8.5)+4.82},
        {nose.x+8.5,sideLand(8.5)+4.82},{nose.x+9.4,159.7},{nose.x-8.5,159.7}},.32,4),
        hand*nose.y-8.3,hand*nose.y+8.3);
    pad({{510.,492.},{580.,449.},{658.,447.},{659.,467.},
         {584.,470.},{510.,510.}},4.,160.,162.46);
    pad({{512.,501.},{582.,460.},{662.,456.},{662.,459.},
         {583.,463.},{512.,504.}},1.2,161.,165.6);
    // A broad saddle transfers the middle pad to the bottom of the rail.
    // The flared rear arm tapers to the last screw, clear of the arch.
    pad({{646.,447.},{662.,429.},{662.,370.},{695.,370.},{695.,419.},
          {711.,435.},{810.,433.},{810.,457.},{675.,473.},{646.,466.}},5.,157.2,161.2);
    pad({{666.,376.},{691.,376.},{691.,409.},{684.,416.},{666.,416.}},3.,160.,166.54);
    pad({{663.,406.},{667.,406.},{667.,431.},{684.,442.},{800.,436.},
         {800.,439.},{683.,445.},{663.,433.}},1.35,160.,165.7);
    pad({{670.,392.3},{687.,392.3},{687.,396.},{670.,396.}},1.25,164.,172.);
    for(auto at:sideFix){
        const bool first=at.x==sideFix.front().x;
        const P c{at.x,-hand*at.y};
        double foot=first?sideLand(0.)+4.68:157.2,end=first?162.49:166.20;
        if(first)part.z.pin(5.05,160.6,end,c,48);
        else{
            part.z.turn({{0.,160.},{7.15,160.},{7.15,161.6},{6.65,165.8},{6.25,end},{0.,end}},48);
            part.z.add.back().center=c;
        }
        part.z.bore({{0.,foot-1.},{3.22,foot-1.},{3.22,foot},{3.08,foot+.14},
                     {3.08,end-.22},{3.30,end},{3.30,end+1.},{0.,end+1.}},c,48);
    }
}
void fixings(Model& m){
    for(const auto& item:hardware()){
        bool chin=item.label.starts_with("Chin screw ");
        bool edge=item.label.starts_with("Tray edge ")&&!item.label.starts_with("Tray edge screw ");
        bool keeper=item.label.starts_with("Tray seat keeper ")||item.label.starts_with("Tray service collar ");
        m.add("Underbody",item.label,item.finish,
              profile::fromAxes(item.x,item.y,item.z,item.label).Transform(item.frame),Print::Skip,
              chin?"Eight lower screws. PF5x20 catalogue candidate. Seats, receiver, drive and shank relief inferred. No threads":
              item.label.starts_with("Tray side ")?
              "Original estimate for side clip, bridge or guide. Smooth clearances. No verified hardware, material or retention":
              edge?"Estimated removable guide, spacer and flanged receiver. Smooth clearance only. No verified hardware or thread":
              keeper?"Estimated service collar and support sleeve stack. No verified part, material or thread form":
              item.label.starts_with("Tray seat screw ")?"Front guard M6x21.5 candidate. Drive and seats inferred. Smooth shank":
              "Front tray fastener study. All dimensions and seats approximate");
    }
}
} // namespace
std::vector<Fastener> hardware(){
    std::vector<Fastener> parts;
    auto fixture=[&](const std::string& key,P at,double z)->profile::Recipe&{
        manifold::mat3x4 tr{{1.,0.,0.},{0.,1.,0.},{0.,0.,1.},{at.x,at.y,z}};
        parts.push_back({key,Graphite,tr,{},{},{}});
        return parts.back().z;
    };
    auto fastener=[&](const std::string& key,P at,double z,double r,double depth,double stem=2.88,
                      double lead=1.7,double tip=1.55){
        auto& blank=fixture(key,at,z);
        blank.turn({{0,-4.1},{r*.53,-4.1},{r*.88,-3.55},{r,-2.4},
             {r,-.55},{r-.56,0.},{stem,0.},{stem,depth-lead},{tip,depth},{0.,depth}},48);
        Poly socket;
        for(int j=0;j<48;j++)socket.push_back(polar(2.33+.38*std::cos(pi*j/4.),pi*j/24.));
        blank.cut.push_back({profile::Feature::Extrusion,socket,{},-4.8,-1.9});
    };
    int i=0;
    bothSides(arc,[&](P at){
        fastener("Chin screw "+std::to_string(++i),at,bearing(at)-.12,7.48,20.,2.5);
    });
    i=0;
    bothSides(mainFix,[&](P at){
        auto number=std::to_string(++i);
        double z=serviceZ(at.x,std::abs(at.y))-2.9;
        // MY24 underfloor panels, item 35. Keep the seven original wells.
        fastener("Tray seat screw "+number,at,z,10.9,21.5,3.,.5,2.5);
        auto g=grip(at);
        fixture("Tray seat keeper "+number,at,z);
        if(at.x==686.)railKeeper(parts.back().z,g);
        else formedKeeper(parts.back(),g,at);
        parts.back().finish=Seal;
        guide(fixture("Tray service collar "+number,at,z),g);
        parts.back().finish=Seal;
    });
    i=0;
    auto edgeScrew=[&](P at){
        double z=serviceZ(at.x,std::abs(at.y))-.88;
        fastener("Tray edge screw "+std::to_string(++i),at,z,6.9,17.1);
        return z;
    };
    bothSides(sideFix,edgeScrew);
    bothSides(aftFix,[&](P at){
        double z=edgeScrew(at);
        auto n=std::to_string(i);
        edgeGuide(fixture("Tray edge service collar "+n,at,z));
        parts.back().finish=Washer;
        edgeSpacer(fixture("Tray edge service spacer collar "+n,at,z));
        parts.back().finish=Seal;
        edgeKeeper(fixture("Tray edge keeper "+n,at,z));
        parts.back().finish=Alloy;
    });
    fixture("Tray centre retainer",{1014.,84.},152.05).turn({{0.,-2.8},{5.6,-2.8},{8.,-1.4},{8.,0.},{3.5,0.},
                        {3.5,12.},{4.,13.},{2.3,16.2},{0.,16.2}},36);
    parts.back().finish=Black;
    i=0;
    bothSides(sideFix,[&](P at){
        fixture("Tray side service collar "+std::to_string(++i),at,serviceZ(at.x,std::abs(at.y))-.88);
        sideGuide(parts.back(),at.x==sideFix.front().x);
        parts.back().finish=Washer;
    });
    for(int n:{1,2}){
        fixture("Tray side keeper "+std::to_string(n),{},0.);
        sideClip(parts.back(),n==1?1.:-1.);
        fixture("Tray side service keeper "+std::to_string(n),{},0.);
        sideKeeper(parts.back(),n==1?1.:-1.);
    }
    return parts;
}
void bosses(const std::string& part,std::vector<openings::Slot>& additions){
    if(part!=guard)return;
    // Circular screw receivers and aft webs on the inner face of the
    // removed air guide. Bore is a smooth inspection clearance for the
    // PF5 envelope. No inference of screw preload or material modulus.
    bothSides(arc,[&](P p){
        V start{p.x,p.y,heel(p.x)+5.95};
        additions.push_back({{start,{0,0,1}},ellipse({0,0},{5.75,5.75},36),backSeat(p)+.12-start.z,16.6});
        additions.push_back({{start,{0,-1,0}},
                {{3.85,1.55},{13.9,.94},{13.9,5.1},{5.8,14.55},{3.85,14.55}},-1.05,1.05});
    });
}
void addHoles(const std::string& part,std::vector<openings::Hole>& out){
    auto hole=[&](P p,double z,double r){out.push_back({{p.x,p.y,z},{0,0,1},r});};
    if(part==guard||part=="Lower front lip")
        bothSides(arc,[&](P p){
            hole(p,heel(p.x)+11.,part==guard?2.64:3.18);
            if(part!=guard){
                out.push_back({{p.x,p.y,bearing(p)-5.},{0,0,1},7.96,5.,64});
                out.push_back({{p.x,p.y,backSeat(p)+4.},{0,0,1},6.19,4.,64});
            }
        });
    if(part==guard){
        bothSides(mainFix,[&](P p){if(p.x<460.)hole(p,flare(p.x,std::abs(p.y)),9.15);});
        for(double y:{-372.,-246.,-123.,0.,123.,246.,372.}){
            for(double x:{132.,240.})hole({x,y},flare(x,std::abs(y)),3.4);
        }
        for(double y:{-549.,549.})for(double x:{221.,318.})hole({x,y},flare(x,std::abs(y)),3.4);
    }
    if(part==duct){
        bothSides(mainFix,[&](P p){if(p.x<460.)hole(p,base(p.x)+27.,5.2);});
    }
    if(part==tray){
        bothSides(mainFix,[&](P p){hole(p,base(p.x)+9.,5.4);});
        bothSides(sideFix,[&](P p){hole(p,base(p.x)+7.,3.85);});
        for(auto p:rearSeats)hole(p,base(p.x)+6.,11.1);
    }
    if(part==stay||part==tray){
        bothSides(aftFix,[&](P p){hole(p,159.,3.85);});
        hole({1014.,84.},159.,4.55);
    }
}
void addSlots(const std::string& part,std::vector<openings::Slot>& out){
    if(part!=guard)return;
    // The single vent lies on picture-right in the front, upward-facing
    // view. With the nose at the top of the photo this maps to vehicle L.
    for(int i=-2;i<=2;i++){
        double half=29.-std::abs(i)*3.85;
        out.push_back({{{386.+i*11.,-712.,185.},{0.,0.,1.}},rect(-3.48,-half,3.48,half,2.,3),-33.,33.});
    }
    for(double dir:{-1.,1.})
        out.push_back({{{406.,dir*607.,179.},{0.,0.,1.}},rect(-5.1,-13.,5.1,13.,2.5),-32.,32.});
}
std::vector<BodyPanel> frontShields(){
    return {shield(),service(),support(),transverse()};
}
void addFrontShields(Model& m){
    for(auto& p:frontShields()){
        auto solid=openings::pierce(sampleBand(p.faces,3,3),p.name);
        if(solid.Decompose().size()!=1)throw std::runtime_error("Loose shield fragment "+p.name);
        m.add("Underbody",p.name,p.name==guard?WheelWell:Graphite,solid,Print::Skip,
              "MY24 workshop sequence and 32132078 donor views. Plate, slot and hole geometry provisional");
    }
    fixings(m);
}
} // namespace p2::foredeck
