#include "pack_pumps.hpp"
#include "pump_brace.hpp"

namespace p2 {
namespace {
// MY24 E400V36 battery cooling drawing GR-495577, positions 1, 2, 18,
// 19 and 28. Opposed pumps, a common support and dissimilar straps.
// Location, orientation and sections are estimates in vehicle mm.
// Existing shelf bores constrain this hypothesis. Their use is unknown.
using Pieces=std::vector<Solid>;
struct Pump {
    double x,radius,neck;
    bool forward;
    V centre()const{return {x,-114.,669.};}
    double bore()const{return radius+.5;}
    double screwY()const{return forward?-50.:pumpBrace::boltZ;}
};
constexpr Pump first{986.,pumpBrace::barrel,10.5,false},second{930.,38.,12.,true};
constexpr P feet[]={{886.,54.},{886.,-54.},{1007.,-132.}};
constexpr double base=596.7+.17,deck=604.;

Solid turn(const Poly& section,int n=80){
    return revolved(section,n).Rotate(0.,0.,-90.);
}
Solid post(P p,double r,double a,double b){
    return Solid::Cylinder(b-a,r,r,{48}).Translate({p.x,p.y,a});
}
Solid socket(){
    // Keyed shroud with a closed back. No pins, feed or harness implied.
    auto shell=prism(rect(-25.6,-10.6,-12.4,10.6,2.6),26.,28.);
    auto flange=roundedPlate(rect(-26.5,-11.6,-11.5,11.6,3.),39.,42.,.65);
    auto toe=roundedPlate(rect(-26.1,-11.2,-11.9,11.2,2.8),51.,53.5,.6);
    auto voids=prism(rect(-24.,-8.,-14.,8.,1.65),43.,14.)+
               prism(rect(-14.8,1.,-13.,5.,.5),44.,12.);
    return (shell+flange+toe)-voids;
}
// Short lands, a bead and lead-in at each open mouth. Both mouths reach
// the same hollow volute. The motor end remains a sealed envelope.
Solid neck(double r,double a,double b){
    return revolved({{0.,a},{r+1.,a},{r+1.,b-22.},{r+2.7,b-21.},
        {r+2.7,b-19.4},{r,b-18.5},{r,b-6.2},{r+1.15,b-5.1},
        {r+1.15,b-3.4},{r,b-.6},{r-.45,b},{0.,b}},56);
}
Solid pump(Pump p){
    double r=p.radius,t=p.neck,q=t-2.6;
    // From the back cap across the registration groove to the scalloped
    // end cover. The two shoulders straddle the band and saddle together.
    auto shell=turn({{0.,-25.8},{r-13.,-25.8},{r-12.,-26.6},{r-9.,-26.6},
        {r-6.,-25.8},{r-3.,-23.5},{r-2.,-21.},{r-2.,-17.8},{r,-16.},
        {r,-14.5},{r+2.,-13.8},{r+2.,-11.},{r,-11.},{r,11.},{r+2.,11.},
        {r+2.,13.5},{r-.5,14.3},{r-.5,16.},{r+2.5,17.},{r+3.8,18.1},
        {r+3.8,20.9},{r+2.,21.7},{r+2.,33.},{r+1.,36.2},
        {r-2.,38.},{r-8.,39.5},{t+5.,39.5},{t+3.,40.8},{0.,40.8}});
    auto key=ovalBox({0.,0.,-r-.8},{8.,7.,4.8},.8,12);
    Pieces mould{shell,key,socket(),neck(t,37.,67.).Rotate(0.,0.,-90.)};
    for(int k=0;k<9;++k){
        auto spoke=sectionPrism({{37.,t+1.},{44.2,t+1.},{41.2,r-8.},{36.1,r-4.}},-1.15,1.15);
        mould.push_back(spoke.Rotate(40.*k+9.));
    }
    auto branch=[&](Solid s){
        return p.forward?s.Translate({28.,0.,23.}):s.Rotate(90.).Translate({28.,19.,0.});
    };
    mould.push_back(branch(neck(t,4.,65.)));
    auto chamber=turn({{0.,20.},{r-5.,20.},{r-2.,23.},{r-2.,31.},
                       {r-5.,35.},{r-9.,36.},{0.,36.}});
    auto eye=turn({{0.,30.},{q,30.},{q,66.},{q+.9,68.},{0.,68.}},56);
    auto leg=branch(cylinderY(q,0.,67.,0.,0.,56));
    auto s=unite(mould)-(chamber+eye+leg);
    return (p.forward?s.Mirror({1.,0.,0.}):s).Translate(p.centre());
}
// Wider continuous strap on the 110 W body. Its hooked end and the shared
// 50 W brace both index into open-top pockets before the screw end seats.
Solid broadBrace(){
    auto hoop=turn({{38.5,-9.8},{39.2,-10.5},{42.8,-10.5},{43.6,-9.7},
        {43.6,-7.6},{42.,-6.5},{42.,6.5},{43.6,7.6},{43.6,9.7},
        {42.8,10.5},{39.2,10.5},{38.5,9.8}});
    hoop=hoop^box({0.,0.,23.4},{24.,90.,46.});
    auto lug=roundedPlate(rect(-10.5,-58.,10.5,-39.,3.8),.4,9.35,.7);
    auto tongue=sectionPrism(rect(-7.,-9.5,7.,4.,1.4),39.1,42.1);
    auto spine=turn({{41.,-1.5},{44.1,-1.5},{44.1,1.5},{41.,1.5}})
              ^box({0.,0.,26.},{5.,90.,42.});
    return unite({hoop,lug,tongue,spine})-post({0.,second.screwY()},3.4,-2.,14.);
}
Solid saddle(Pump p){
    double r=p.bore(),lug=p.screwY();
    auto half=turn({{r,-10.5},{r+5.5,-10.5},{r+5.5,-8.},{r+4.,-6.8},
          {r+4.,6.8},{r+5.5,8.},{r+5.5,10.5},{r,10.5}})
          ^box({0.,0.,-24.4},{24.,100.,48.});
    auto ear=roundedPlate(rect(-10.5,lug-8.,10.5,-r-1.,3.5),-20.,-.4,1.);
    auto catchBlock=roundedPlate(rect(-10.5,r+.12,10.5,r+7.,1.5),-16.,-.4,.55);
    auto relief=box({0.,r+2.1,-4.},{14.7,3.7,12.});
    auto root=roundedPlate(rect(-10.,-12.,10.,12.,2.5),-67.,-r-1.,.75);
    Pieces legs{half,ear,catchBlock,root};
    for(double side:{-1.,1.}){
        auto web=prism(roundCorners({{-35.,-66.5},{35.,-66.5},{r+4.6,-14.},
                       {r+1.,-14.},{19.,-r},{-19.,-r},{-r-1.,-16.},{-r-6.,-16.}},2.),0.,4.);
        web=web-prism(rect(-24.,-60.,24.,-r-7.,4.),-1.,6.);
        legs.push_back(web.Rotate(90.,0.,90.).Translate({side*7.5-2.,0.,0.}));
    }
    auto pocket=box({0.,0.,-p.radius-1.6},{8.8,7.8,4.2});
    auto clear=turn({{0.,-13.},{r,-13.},{r,13.},{0.,13.}});
    return (unite(legs)-clear-relief-pocket-post({0.,lug},3.2,-16.8,2.)).Translate(p.centre());
}
Solid carrier(){
    // Three independent bosses on the existing shelf. The web rises
    // clear of the casting, leaving only the circular feet at seat height.
    Pieces rail{roundedPlate(rect(900.,-150.,998.,-78.,9.),599.,deck,1.2)};
    // The closer hole at X868 overlaps the existing support ring at
    // head height. Triangulate the bridge to the pair across the spine.
    P roots[]={{925.,-90.},{906.,-121.},{985.,-132.}};
    Pieces drill;
    for(int i=0;i<3;++i){
        P a=feet[i];
        rail.push_back(post(a,8.75,base,deck));
        rail.push_back(Solid::Hull({post(a,8.6,599.,deck),post(roots[i],10.,599.,deck)}));
        drill.push_back(post(a,4.4,595.,616.));
    }
    rail.push_back(roundedPlate(rect(879.,-54.,893.,54.,6.),599.,deck,.9));
    rail.push_back(roundedPlate(rect(887.,-39.,890.5,37.,1.5),603.,610.,.7));
    for(double y:{-144.,-84.}){
        auto rib=sectionPrism(roundCorners({{913.,603.},{923.,617.},{938.,616.},
            {954.,610.},{963.,610.},{978.,616.},{994.,616.},{996.,603.}},1.8),y-2.,y+2.);
        rail.push_back(rib);
    }
    rail.push_back(saddle(first));rail.push_back(saddle(second));
    for(auto cut:{rect(946.,-139.,970.,-89.,6.),rect(906.,-130.,917.,-98.,4.)})
        drill.push_back(prism(cut,594.,21.));
    return unite(rail)-unite(drill);
}
Solid carrierScrew(P p){
    // Item 21 M8 x 40 smooth nominal envelope. The screw enters the
    // existing open tower from above. No thread or grip claim.
    auto pin=revolved({{0.,-40.},{3.35,-40.},{4.,-39.2},{4.,0.},{7.6,0.},
        {8.,.4},{8.,1.7},{7.4,2.1},{0.,2.1}},48);
    auto head=revolved({{0.,1.75},{7.5,1.75},{7.5,6.7},{6.55,7.5},{0.,7.5}},6);
    return (pin+head).Rotate(90.).Translate({p.x,p.y,deck+.2});
}
} // namespace

void addPackPumps(Model& m){
    static constexpr auto note="Battery cooling drawing. Seat choice, geometry and orientation estimated. No verified fit";
    auto add=[&](std::string suffix,Mat finish,Solid shape,const char* basis=note){
        m.add("Cooling","Battery pump "+suffix,finish,shape,Print::Skip,basis);
    };
    add("carrier",WheelWell,carrier());
    for(Pump p:{first,second}){
        std::string watts=p.forward?"110 W":"50 W";
        add(watts,Graphite,pump(p));
        m.parts.back().tone=[p](V q,V){
            double a=(q.x-p.x)*(p.forward?-1.:1.);
            return std::uint8_t(a>16.?104:a>13.5?48:205);
        };
        auto cap=p.forward?broadBrace():pumpBrace::band().Rotate(-90.);
        add("brace "+watts,Seal,cap.Translate(p.centre()));
        add("brace screw "+watts,Chrome,pumpBrace::closure().Rotate(-90.)
            .Translate(p.centre()+V{0.,p.screwY()-pumpBrace::boltZ,0.}),
            "Original M6 x 25 envelope. Replacement length, retention and placement unverified");
    }
    for(int i=0;i<3;++i)add("carrier screw "+std::to_string(i+1),Alloy,carrierScrew(feet[i]),
        "M8 x 40 smooth envelope. Placement, threads and retention unverified");
}
} // namespace p2
