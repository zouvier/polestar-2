#include "rear_retention.hpp"
#include "tail_catch.hpp"
#include <cmath>
#include <stdexcept>

namespace p2::aftTrim {
// Cosmetic estimate, in mm. Relax the inset beside the threshold rail,
// then taper to the original corner before the liftback split turns up.
double loadingInset(double y){
    double u=clamp(y/408.),run=clamp((y-408.)/68.);
    return (27.-13.*u*u*u-3.25*run*(2.-run))*ease((595.-y)/127.);
}
namespace {
using Frame=manifold::mat3x4;
using Parts=std::vector<Detail>;
using Slots=std::vector<openings::Slot>;
constexpr V X{1,0,0},Y{0,1,0},Z{0,0,1};
const Frame vehicle{X,Y,Z,V(0.)};
Frame hand(Frame f,bool left){
    if(left)for(int i=0;i<4;++i)f[i]=mirrorY(f[i]);
    return f;
}
const char* suffix(bool left){return left?" L":" R";}
Frame local(Frame f,V p){
    f[3]+=f[0]*p.x+f[1]*p.y+f[2]*p.z;
    return f;
}
openings::Plane plane(Frame t,int axis){
    openings::Plane p(t[3],t[axis]);
    p.u=t[axis==0?1:0];
    p.v=t[axis==2?1:2];
    return p;
}
Detail& add(Parts& out,std::string name,Mat mat,Frame f){
    return out.emplace_back(Detail{std::move(name),mat,f,{},{},{}});
}
// Convert a plan to the profile convention rotated around X.
Poly plan(Poly p){for(auto& q:p)q.y=-q.y;return p;}
void window(profile::Recipe& r,Poly p,double lo,double hi){
    r.cut.push_back({profile::Feature::Extrusion,std::move(p),{},lo,hi});
}
Poly drive(double r){
    Poly p;
    for(int k=0;k<36;++k)p.push_back(polar(r*(.867+.133*std::cos(k*pi/3.)),k*pi/18.));
    return p;
}

// Local construction only. Geometry follows our existing cover edges,
// not measured repair coordinates. 31663654 is visible on the removed
// assembly. Keep the ribbed strip with the cover, not the crash beam.
constexpr double yoke[]={96.,277.};
Frame screwFrame(bool left){
    V n=normalize(V{1.,-.241,.307}),u=normalize(V{.241,1.,0.});
    return hand({n,u,cross(n,u),{4428.33,585.,760.}},left);
}
Frame buffer(bool left){
    double a=35.*pi/180.;
    return hand({V{std::cos(a),0.,-std::sin(a)},Y,V{std::sin(a),0.,std::cos(a)},
                 {4458.,507.,734.}},left);
}
void sill(Slots& add){
    // Fill only the missing turned edge. Follow the rolled rim below
    // the paint break, with a pair of ramps up to the existing stops.
    Poly lip{{4594.,0.},{4593.82,60.},{4593.1,120.},{4591.88,180.},
        {4589.95,240.},{4587.03,300.},{4584.42,340.},{4581.12,380.},
        {4576.46,420.},{4573.58,440.},{4570.18,460.},{4566.,480.},
        {4560.9,500.},{4554.5,520.},{4547.1,540.},{4538.79,560.},
        {4529.62,580.},{4519.,600.},{4506.6,620.},{4492.2,640.},
        {4484.1,650.},{4475.7,660.},{4462.5,660.},{4458.,655.},{4456.,602.},
        {4455.,551.},{4471.6,528.},{4471.6,485.},{4459.4,459.},{4463.,393.},
        {4469.7,333.},{4478.74,237.},{4484.7,112.},{4486.8,0.}};
    // Shorten only the exposed rim, preserving the inboard catches.
    for(auto& p:lip){
        if(p.y>=595.)break;
        p.x-=loadingInset(p.y);
    }
    for(int i=int(lip.size())-2;i>0;--i)lip.push_back({lip[i].x,-lip[i].y});
    add.push_back({plane(vehicle,2),lip,718.15,720.45});
    // Conceal the top fingers behind the deck. The free ends pass
    // through windows in this downturned edge, not the loading surface.
    add.push_back({plane(vehicle,0),rect(-353.,705.8,353.,719.39,2.4,4),4516.93,4519.25});
    for(bool left:{false,true}){
        auto f=buffer(left);
        // Carry the inclined seat past the ferrule towards the jamb web.
        // The inferred shoulder ends at |Y| = 547, short of the 551 lip turn.
        add.push_back({plane(f,2),roundCorners({{-20.,-13.},{-13.,-20.},{23.,-20.},
                       {26.,-16.},{26.,36.},{23.,40.},{-13.,40.},{-20.,33.}},5.,4),-3.72,-1.34});
        // Fold the lip back into the lower jamb below the access trim.
        // The short cross web takes the washer on the screw axis.
        auto t=screwFrame(left);
        add.push_back({plane(t,0),roundCorners({{-12.5,-11.75},{12.5,-11.75},{12.5,4.},
                               {6.,10.5},{-6.,10.5},{-12.5,4.}},3.,4),1.53,4.21});
        add.push_back({plane(t,1),{{3.03,-8.83},{9.,-9.9},{25.,-23.34},
                       {46.,-38.8},{49.5,-57.95},{47.01,-58.88},{43.82,-40.12},
                       {22.24,-24.35},{7.5,-11.91},{3.18,-11.15}},-11.16,11.19});
        for(double y:{-12.2,10.2}){
            add.push_back({plane(t,1),{{2.2,-3.8},{7.,-5.2},{22.,-21.},
                {41.,-32.8},{52.,-44.},{54.,-58.},{43.,-56.},{14.,-30.},
                {2.97,-11.18}},y,y+2.05});
        }
    }
}
void stops(Parts& out,bool left){
    std::string side=suffix(left);
    // Separate base under the existing rubber face. The keyed profile
    // is an illustrative interpretation of the partial-turn release.
    auto& peg=add(out,"Apron buffer shoe"+side,Graphite,buffer(left));
    peg.z.turn({{0.,-26.38},{7.,-26.38},{8.12,-25.11},{8.12,-1.03},{14.36,-1.03},
               {14.36,-.29},{0.,-.29}},56);
    for(double s:{-1.,1.})peg.z.extrude(plan(rect(-2.92,s*10.-2.95,2.92,s*10.+2.95,1.12,4)),-25.13,-22.78);
    // The model stop was suspended above the channel. Carry the foot
    // through both the deck and this keyed ferrule on the inclined jamb.
    auto b=buffer(left);
    auto& cup=add(out,"Apron buffer ferrule"+side,Seal,
        {normalize(b[0]+Y),normalize(Y-b[0]),b[2],b[3]});
    cup.z.turn({{9.01,-22.37},{15.35,-22.37},{15.35,-11.31},{17.7,-11.31},
               {17.7,-9.15},{16.15,-8.35},{16.15,-4.14},{9.01,-4.14}},64);
    window(cup.z,plan(rect(-3.93,-13.98,3.93,13.98,1.43,4)),-25.,-2.5);
    auto f=screwFrame(left);
    auto& seat=add(out,"Apron jamb socket"+side,Graphite,f);
    seat.x.turn({{2.94,-10.8},{4.37,-10.8},{5.25,-10.15},{5.25,-6.74},
        {7.86,-6.05},{7.86,-4.22},{4.91,-4.22},{4.91,.72},
        {7.,.72},{7.,1.21},{2.94,1.21}},48);
    auto& ring=add(out,"Apron jamb washer"+side,Alloy,f);
    ring.x.turn({{3.14,4.51},{7.68,4.51},{7.68,5.32},{7.38,5.62},{3.14,5.62}},48);
    // 8 mm across flats refers to the depicted tool. The pilot and
    // threaded engagement envelope are entirely illustrative.
    auto& screw=add(out,"Apron jamb screw"+side,Chrome,f);
    screw.x.turn({{0.,-10.48},{1.95,-10.48},{2.54,-9.78},{2.54,5.93},
                  {6.53,5.93},{6.53,7.15},{5.98,7.53},{0.,7.53}},44);
    Poly hex;
    for(int i=0;i<6;++i)hex.push_back(polar(8./std::sqrt(3.),i*pi/3.));
    screw.x.extrude(hex,7.27,11.7);
    screw.x.bore(profile::axis(2.96,10.89,12.),{},36);
}
void spine(Parts& out){
    auto& rail=add(out,"Apron threshold carrier",Sill,vehicle);
    // The backs of the four pairs of sprung fingers are visible on the
    // 2024 takeoff. Distinguish these from the four body-side shoes.
    rail.y.extrude(rect(4521.,714.74,4560.,717.8,.58,3),-407.,407.);
    rail.y.extrude(rect(4521.,690.3,4559.,692.65,.59,3),-403.,403.);
    rail.y.extrude(rect(4556.6,691.4,4559.15,716.1,.52,3),-400.,400.);
    for(int i=-18;i<=18;++i){
        double y=i*21.6;
        double a=(i<0?-1.:1.)*7.;
        rail.z.extrude(plan({{4521.6,y-.86},{4557.4,y+a-.86},{4557.4,y+a+.86},
                             {4521.6,y+.86}}),691.45,715.84);
    }
    // Open lower carrier. Leave the camera and plate-light rail alone.
    rail.y.extrude(rect(4523.,659.25,4549.,661.63,.62,3),-331.,331.);
    for(double s:{-1.,1.}){
        for(P y:Poly{{47.,67.},{175.,212.},{291.,325.}}){
            double a=s*y.x,b=s*y.y;
            rail.y.extrude(rect(4545.42,660.1,4548.56,691.25,.69,3),std::min(a,b),std::max(a,b));
            for(double v:{a,b})
                rail.y.extrude({{4524.,660.65},{4546.8,660.65},{4546.8,691.5},
                              {4530.,691.5},{4524.,680.}},v-1.,v+1.);
        }
        for(double y:yoke){
            // Tapered forward guide, sliding through a window in the
            // separate hatch ledge. Leave the tip free in the cavity.
            double start=y<150.?4487.:4476.;
            double centre=y*s;
            rail.y.extrude({{start,698.8},{start+4.,697.85},{4540.,697.85},
                       {4540.,702.15},{start+4.,702.15},{start,701.2}},centre-13.,centre+13.);
            for(double v:{centre-12.,centre+12.})
                rail.y.extrude({{4516.3,700.},{4521.8,691.5},{4546.,691.5},
                               {4546.,715.6},{4522.,715.6},{4520.,704.4}},v-.92,v+.92);
            for(double j:{-1.,1.}){
                double c=centre+j*20.;
                rail.y.extrude({{4513.11,710.16},{4524.,710.16},{4524.,716.13},
                    {4521.46,716.13},{4521.46,713.2},{4516.51,713.2},{4516.51,715.91},
                    {4515.58,715.91},{4513.11,713.23}},c-6.,c+6.);
            }
        }
    }
}

// Both spurs follow the sweep of the quarter, with the arch screw on
// the separate transverse axis under the existing flare.
Frame wing(bool left){
    V a=normalize(V{1.,-.306,0.});
    return hand({a,cross(Z,a),Z,{3835.,877.,0.}},left);
}
Frame wheelTip(bool left){
    return hand({X,Y,Z,{3838.,891.,694.}},left);
}
struct Seat {
    double t,z,k,half,reach;
    P at(double d,double lift)const{return {t+d,z+k*d+lift};}
    Poly wall(double low,double high)const{
        return {at(-half,low),at(half,low),at(half,high),at(-half,high)};
    }
};
// The first two seats run below the flat hem. The third follows the
// kick into the lamp pocket. The last tab is under the lamp return.
constexpr Seat seats[]={{74.,710.29,.041,18.,53.8},{130.,713.38,.061,21.,55.91},
    {250.,767.65,.817,30.,49.12},{367.,821.72,.011,27.,46.8}};
constexpr P guides[]={{145.,610.},{269.,716.}};
void skirt(Slots& added,bool left){
    auto f=wing(left);
    for(auto s:seats)
        added.push_back({plane(f,1),s.wall(-4.32,-2.04),12.,s.reach});
    // Paired concealed catches in the deep wheel leg. Keep the
    // backing seat as an open U rather than filling the wing cavity.
    for(double s:{-1.,1.}){
        auto p=[s](double v,double h){return P{v,478.+s*h};};
        added.push_back({plane(f,0),{p(47.94,1.62),p(17.11,1.62),p(17.11,3.26),
                         p(20.31,6.06),p(21.38,6.06),p(21.38,3.68),
                         p(47.94,3.68)},193.21,199.56});
        added.push_back({plane(f,1),rect(190.68,478.+s*7.-1.25,201.9,478.+s*7.+1.25,.61,3),
                         25.07,48.18});
    }
    // Hollow spigot up to the concealed screw. Keep the exterior skin
    // and clearance to the existing flare, with no cut in the flare.
    auto t=wheelTip(left);
    auto outer=rect(-8.45,-8.45,8.45,8.45,8.,6);
    added.push_back({plane(t,1),outer,.54,23.91});
    for(double a:{-1.,1.})
        added.push_back({plane(t,0),{{.95,1.},{20.,-10.},{23.8,-10.},{23.8,4.},{.95,4.}},
                         a*7.6-.92,a*7.6+.92});
}
void flange(Slots& added,bool left){
    // Only local shelf folds in the hidden face of the quarter. The
    // stamps are conditional, not OE sheet gauges or hole centres.
    auto t=wheelTip(left);
    added.push_back({plane(t,2),rect(-10.7,-2.,11.,24.,2.,4),19.27,20.91});
    added.push_back({plane(t,1),roundCorners({{-10.7,20.4},{-10.7,-6.},{-6.,-11.},
                        {6.,-11.},{11.,-6.},{11.,20.4}},2.,4),-2.,0.});
    auto f=wing(left);
    for(bool high:{false,true}){
        Seat s=high?Seat{269.,783.24,.817,19.,48.1}:Seat{145.,714.62,.091,18.,55.49};
        P g=guides[high];
        added.push_back({plane(f,1),s.wall(6.45,8.32),-2.,s.reach});
        added.push_back({plane(f,1),roundCorners({s.at(-s.half,7.62),
            {s.t-s.half,g.y+13.},{s.t-14.,g.y-9.},{s.t-6.,g.y-16.},
            {s.t+6.,g.y-16.},{s.t+14.,g.y-9.},{s.t+s.half,g.y+13.},
            s.at(s.half,7.62)},4.,4),-2.,0.});
        for(double a:{-1.,1.}){
            double d=a*14.6;
            added.push_back({plane(f,1),{s.at(d-1.,6.8),{s.t+d-1.,g.y+7.},
                          {s.t+d+1.,g.y+7.},s.at(d+1.,6.8)},-8.,-1.18});
        }
    }
}
void skirtCuts(Slots& cut,bool left){
    auto f=wing(left);
    for(auto s:seats)
        cut.push_back({plane(f,2),rect(s.t-12.,23.,s.t+12.,32.,1.45,4),s.z-21.,s.z+18.});
}
void wingBores(std::vector<openings::Hole>& cut,bool left,bool metal){
    auto t=wheelTip(left);
    if(metal){
        cut.push_back({t[3]-t[1],t[1],4.63,5.});
        for(P p:guides){
            auto f=local(wing(left),{p.x,-1.,p.y});
            cut.push_back({f[3],f[1],8.27,6.});
        }
    }else cut.push_back({t[3]+t[1]*13.,t[1],3.2,18.});
}
void fixture(Parts& out,bool left){
    auto t=wheelTip(left);
    std::string side=suffix(left);
    auto& nut=add(out,"Apron arch receiver"+side,Graphite,t);
    nut.y.turn({{2.81,-10.6},{5.18,-10.6},{6.08,-9.8},{6.08,-4.12},{7.66,-3.57},
                {7.66,-2.32},{4.21,-2.32},{4.21,.13},{2.81,.13}},44);
    auto& screw=add(out,"Apron arch screw"+side,Graphite,t);
    screw.y.turn({{0.,-9.7},{1.8,-9.7},{2.42,-8.8},{2.42,26.05},{6.05,26.05},
                  {6.05,27.06},{5.14,27.58},{4.75,29.36},{4.2,29.77},{0.,29.77}},52);
    window(screw.y,drive(2.31),27.36,31.22);
}
void capture(Detail& bracket,Parts& out,bool left,bool high){
    auto p=guides[high];
    // The pale takeoff features face inboard. Keep the clip and
    // receiving ferrule separate, with a coaxial opening in each land.
    auto f=local(wing(left),{p.x,0.,p.y});
    std::string side=std::string(high?" upper":" lower")+suffix(left);
    auto& seat=add(out,"Apron guide liner"+side,Seal,f);
    seat.y.turn({{5.19,-5.62},{8.47,-5.62},{9.61,-4.59},{9.61,-2.38},
                 {7.86,-2.38},{7.86,.36},{10.82,.36},{10.82,2.6},
                 {6.,2.6},{5.19,1.8}},56);
    auto& stem=add(out,"Apron locator"+side,PlaqueWhite,f);
    stem.y.turn({{0.,-13.4},{2.03,-13.4},{4.64,-8.55},{4.64,24.96},{7.96,24.96},
                 {7.96,26.84},{7.39,27.43},{0.,27.43}},48);
    // Conditional capture: two opposing lances engage a relief in the
    // carrier. Only the plain tip enters the elastomer on the quarter.
    for(double s:{-1.,1.})
        stem.z.extrude(plan({{s*3.75,5.96},{s*4.44,5.96},{s*5.91,8.05},
                            {s*5.91,9.47},{s*3.75,9.47}}),-1.37,1.37);
    window(stem.z,plan(rect(-1.29,-15.,1.29,17.4,1.14,5)),-6.,6.);
    bracket.y.pin(10.24,3.04,22.85,p,56);
    bracket.y.bore({{0.,1.},{5.11,1.},{5.11,5.38},{6.58,5.38},
                    {6.58,10.09},{5.11,10.09},{5.11,27.},{0.,27.}},p,52);
}


void shoulders(Parts& out,bool left){
    fixture(out,left);
    Detail r{std::string("Apron corner carrier")+suffix(left),Sill,wing(left),{},{},{}};
    // 3166365x corner family. The arch toe, window and lamp shelf
    // belong to the removable cover in the 2024 takeoff views.
    // Extend the toe over the arch screw, below the quarter flange.
    r.y.extrude(roundCorners({{21.,698.},{-1.,704.},{-1.,712.42},{10.,712.42},
                 {14.,716.3},{46.,717.8},{50.,715.5},{53.,701.1},{69.,702.3},
                 {130.,704.45},{163.,708.},{189.,716.4},{211.,728.9},{279.,782.6},
                 {316.,810.9},{393.,811.8},
                 {393.,798.},{331.,786.},{315.,753.},{312.,704.},{279.,697.},
                 {248.,679.},{244.,636.},{183.,627.},{180.,593.},{208.,551.},
                 {223.,442.},{175.,442.},{158.,486.},{127.,542.},{87.,607.}},
                6.,4),21.8,24.6);
    window(r.y,roundCorners({{181.,643.},{233.,649.},{235.,684.},{186.,691.}},
                            8.,4),12.,30.);
    window(r.y,roundCorners({{247.,719.},{287.,742.},{289.,767.},{250.,737.}},
                            4.,3),12.,30.); // clearance around the top guide below
    window(r.y,rect(191.96,473.44,200.78,482.56,1.01,4),10.,27.);
    auto bead=[&](P p,P q,double h=13.46,double end=22.81){
        P d=normalize(P{q.y-p.y,p.x-q.x})*1.19;
        r.y.extrude({p-d,p+d,q+d,q-d},h,end);
    };
    Poly rim{{32.,694.},{84.,624.},{145.,531.},{178.,449.},{216.,449.},
          {201.,550.},{173.,593.},{177.,636.},{240.,642.},{244.,689.},
          {276.,705.},{306.,712.},{310.,758.},{326.,791.},{384.,803.}};
    for(size_t i=1;i<rim.size();++i)bead(rim[i-1],rim[i]);
    for(double h:{467.,489.,511.,533.})
        bead({178.-(h-450.)*.35,h},{216.-(h-450.)*.154,h},11.7);
    bead({190.,450.},{175.,550.});bead({175.,550.},{145.,610.});
    bead({133.,550.},{200.,547.});bead({113.,585.},{175.,555.});
    bead({112.,586.},{172.,587.});bead({88.,625.},{172.,588.});
    bead({81.,630.},{176.,634.});bead({84.,626.},{122.,699.});
    bead({79.,700.},{155.,610.});bead({150.,612.},{157.,701.});
    bead({175.,632.},{178.,703.});bead({173.,698.},{242.,688.});
    bead({242.,689.},{239.,742.});bead({308.,757.},{255.,760.});
    for(auto s:seats){
        r.y.extrude(s.wall(-14.5,-4.86),15.,34.);
        for(double a:{-1.,1.}){
            // Barbs with a relief on both sides of each window.
            auto p=[=](double d,double h){return s.at(d*a,h);};
            r.y.extrude({p(8.26,-7.6),p(10.55,-7.6),p(10.55,-1.45),
                         p(13.7,-1.45),p(13.7,-.53),p(10.51,2.19),
                         p(8.26,2.19)},24.65,30.26);
        }
    }

    // Turn the carrier toward the cover between the tab seats. The
    // channel follows the model hems. Its section and reach are estimates.
    auto fold=[&](P p,P q){bead(p,q,23.,35.7);};
    fold({40.,706.},{49.,706.35});fold({96.,702.1},{105.,702.5});
    fold({155.,705.7},{180.,712.2});fold({180.,712.2},{216.,731.1});
    fold({284.,785.2},{314.,808.1});fold({314.,808.1},{335.,809.6});
    // Leave 2 mm at each end of a tab and 0.60 mm vertically over it.
    auto relief=[](int i,double side){
        const auto& s=seats[i];
        return s.at((s.half+2.)*side,-1.44);
    };
    r.y.extrude(roundCorners({{39.,717.5},{122.,721.1},{126.,718.5},{163.,721.9},
        {175.,728.3},{193.,735.3},{218.,750.4},{249.,772.45},{289.,805.13},
        {315.,824.},{330.,829.3},{352.,829.4},{352.,820.3},{338.,820.1},
        {338.,807.1},{314.,805.3},{282.,781.2},relief(2,1.),relief(2,-1.),
        {218.,729.4},{181.,709.9},{153.,702.6},relief(1,1.),relief(1,-1.),
        {107.,700.1},{94.,699.5},relief(0,1.),relief(0,-1.),{54.,702.6},
        {39.,702.}},1.45,3),34.2,36.6);
    // Return the lip over the three side tabs, clear of the barb windows.
    // Increase its vertical section on the diagonal to follow the incline.
    Poly lip{{40.,707.5},relief(0,-1.),relief(0,1.),relief(1,-1.),relief(1,1.),
        {167.,716.8},{181.,721.1},{194.,726.9},{207.,733.92},relief(2,-1.),
        relief(2,1.),{300.,806.1},{313.,814.65},{323.,818.31},{338.,819.96},{349.,820.15}};
    for(int i=int(lip.size())-1;i>=0;--i){
        double t=lip[i].x;
        double rise=ease((t-161.)/58.)*ease((330.-t)/40.);
        lip.push_back(lip[i]+P{0.,3.1+1.2*rise});
    }
    r.y.extrude(lip,35.32,52.);
    // Trim the free edge in plan inside the rolled bumper hem.
    window(r.z,plan({{37.,38.},{52.,43.6},{72.,48.1},{96.,50.5},{124.,51.},
        {155.,50.25},{219.,46.15},{260.,43.57},{284.,42.64},{321.,41.87},
        {353.,41.1},{353.,55.},{37.,55.}}),699.,825.);
    for(bool high:{false,true})capture(r,out,left,high);
    out.push_back(std::move(r));
}
} // namespace
void returns(const std::string& name,Slots& add){
    tailCatch::returns(name,add);
    if(name=="Rear bumper cover"){
        sill(add);
        for(bool left:{false,true})skirt(add,left);
    }else if(name=="Rear quarter and roof rail R"||name=="Rear quarter and roof rail L")flange(add,name.ends_with(" L"));
}
void slots(const std::string& name,Slots& cut){
    tailCatch::slots(name,cut);
    if(name=="Tailgate latch ledge"){
        for(double y:yoke)for(double s:{-1.,1.})
            cut.push_back({plane(vehicle,0),rect(y*s-15.,696.4,y*s+15.,703.6,1.8,4),4471.,4518.});
    }
    if(name!="Rear bumper cover")return;
    for(double y:yoke)for(double s:{-1.,1.})for(double j:{-1.,1.}){
        double c=y*s+j*20.;
        cut.push_back({plane(vehicle,0),rect(c-7.46,708.81,c+7.46,714.54,1.27,4),4516.,4520.});
    }
    for(bool left:{false,true}){
        auto f=buffer(left);
        auto r=normalize(f[0]+Y),b=normalize(Y-f[0]);
        cut.push_back({plane({r,b,f[2],f[3]},2),rect(-3.9,-13.86,3.9,13.86,1.4,4),-9.,1.});
        skirtCuts(cut,left);
    }
}
void holes(const std::string& name,std::vector<openings::Hole>& cut){
    tailCatch::holes(name,cut);
    for(bool left:{false,true}){
        auto t=screwFrame(left);
        if(name=="Rear bumper cover"){
            cut.push_back({t[3],t[0],3.54,8.});
            t=buffer(left);
            cut.push_back({t[3],t[2],8.96,8.});
            wingBores(cut,left,false);
        }else if(name==std::string("Tailgate channel")+suffix(left)){
            cut.push_back({t[3],t[0],5.66,14.});
            t=buffer(left);
            cut.push_back({t[3]-17.*t[2],t[2],15.98,10.,64});
        }else if(name==std::string("Rear quarter and roof rail")+suffix(left))
            wingBores(cut,left,true);
    }
}
Parts fittings(){
    Parts out;
    spine(out);
    for(bool left:{false,true}){
        stops(out,left);
        shoulders(out,left);
    }
    return out;
}
V pocket(V p,double row){
    // Carry only the removable lower edge over the jamb screw. The
    // original channel and the upper portion of its cover stay fixed.
    const auto t=screwFrame(false);
    double u=dot(p-t[3],t[1]);
    double band=ease((43.-std::abs(u))/24.);
    double drop=std::max(0.,30.7-.545*u)*ease(1.-row/.257);
    double dome=14.22*ease((.163-row)/.111);
    return band*(dome*t[0]-drop*t[2]);
}
void install(Model& m){
    for(auto& d:fittings()){
        auto shape=profile::fromAxes(d.x,d.y,d.z,d.label);
        if(shape.Decompose().size()!=1)throw std::logic_error("Disconnected "+d.label);
        m.add("Rear bumper",d.label,d.finish,shape.Transform(d.frame),Print::Skip,
              "Rear retention reconstruction. Donor topology, inferred dimensions and joints. No fit data");
    }
}
} // namespace p2::aftTrim
