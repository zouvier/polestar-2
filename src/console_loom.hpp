#pragma once
#include "console.hpp"
#include "moulded.hpp"
#include "p2/surface.hpp"

namespace p2::tunnel::loom {
// GR-474462 position 1 illustrates a branched assembly. SJ 1001860P identifies
// equipment groups. The model stops inside the console. Neither
// external handoff is located. All sizes, splits and restraints are estimates.
constexpr V up{0.,0.,1.},right{0.,1.,0.},aft{1.,0.,0.};
constexpr V top{1837.,-42.,682.},audio{1880.,-42.,645.},selector{1932.,-42.,645.};
constexpr V split{2380.,-55.,539.},rear{2430.,-55.,539.};
constexpr V usb{2498.,-44.,561.5},keys{2490.,42.,561.5},towardPanel{.8,-.6,0.};
constexpr double chargeU=16.,chargeW=-15.68,bootDepth=12.75;
constexpr V elbow{-6.,0.,-7.6};
constexpr double jacket=4.25,chargerR=2.1,audioR=2.25,selectorR=2.45;
constexpr double usbR=2.25,keysR=2.1;

// Local +Z points out along the branch. The flat end of each swept lead
// sits inside a blind recess, leaving room for the separate display meshes.
template<class Tools> auto cuff(V p,V axis,double r){
    const auto side=axis.z==0.?up:aft;
    auto shape=Tools::turned({{0.,-3.4},{r+1.15,-3.4},{r+2.65,-1.35},{r+2.65,1.25},
        {r+1.65,2.4},{r+1.65,3.5},{r+2.17,3.81},{r+2.17,4.85},{r+1.65,5.18},
        {r+1.65,6.6},{r+1.28,7.},{r+.48,7.},{r+.48,-.52},{0.,-.52}},24);
    return shape.Transform({side,cross(axis,side),axis,p});
}

// The charger opens along the sloping shelf. Step below the centre card
// before turning down, clear of the passenger-side USB block.
inline V chargePoint(double u,double w){
    const double c=std::cos(slope*deg),s=std::sin(slope*deg);
    return tray+V{-c*u-s*w,-34.35,-s*u+c*w};
}
// Use the case sketch only to register the two mouth planes. Dimensions
// below are already in vehicle mm. Keep the blade and insert independent.
inline V mouth(bool gear){
    return deckPoint(gear?V{1828.3,0.,557.6}:V{1789.5,0.,558.});
}

constexpr auto charging="SJ 1001860P p. 117, optional wireless charger. Header shape and placement estimated.";
constexpr auto switches="SJ 1001860P pp. 94 and 101, centre switch group. Socket geometry estimated.";
constexpr auto shifting="SJ 1001860P p. 90, selector group. Socket geometry estimated.";

template<class Tools> struct Fixtures {
    using Body=typename Tools::Body;
    static Body block(double a,double b,double half,double bottom,double cap,double r,double edge){
        return Tools::plate(a,-half,b,half,r,5,bottom,cap,edge);
    }
    static Body charger(){
        auto body=block(-10.6,-.46,9.1,-5.9,1.14,1.35,.56);
        auto nose=block(-1.6,1.09,8.04,-1.17,1.17,.64,.22)
                 +block(.45,4.55,7.72,-1.15,-.41,.61,.16);
        auto boot=cuff<Tools>(elbow,-up,chargerR);
        return (body+nose+boot).Rotate(0.,slope,trayYaw).Translate(chargePoint(chargeU,chargeW));
    }
    static Body plug(bool gear){
        double x=gear?7.54:9.76,y=gear?10.14:8.32;
        auto body=block(-x,x,y,-10.7,-.5,1.85,.72);
        auto grip=block(-x-.46,x+.46,y+.46,-8.85,-7.32,2.12,.33);
        auto nose=gear?
            block(-4.94,4.94,8.08,-1.6,1.58,.95,.26)+block(-6.72,-4.1,2.94,-1.3,1.46,.55,.23):
            (block(-7.04,7.04,5.56,-1.6,4.95,.87,.32)+block(6.4,8.31,1.46,-1.3,3.9,.56,.21))
                 -block(-4.76,4.76,1.42,2.04,6.1,.63,.23);
        auto boot=cuff<Tools>(-bootDepth*up,-up,gear?selectorR:audioR);
        return (body+grip+nose+boot).Rotate(0.,deckRise).Translate(mouth(gear));
    }

    // Open ring and short standoff. The pad follows the uncut inner surface
    // of a fixed console part. The drawing does not establish fastening detail.
    static Body clip(V center,V normal,double distance,double slopeX){
        auto hoop=Tools::cylinder(12.,6.45,40).Translate({0.,0.,-6.})
                  -Tools::cylinder(14.,4.78,40).Translate({0.,0.,-7.});
        hoop=hoop.Rotate(0.,90.)-Tools::box({0.,0.,-6.},{15.,6.9,8.});
        auto foot=Tools::slope(block(-9.,9.,7.,distance-2.3,distance,2.3,.58),slopeX);
        auto web=block(-5.,5.,2.45,5.78,distance-1.,1.1,.38);
        if(distance>17.)web=web-block(-2.8,2.8,4.,-3.,3.,1.6,.58)
            .Rotate(90.).Translate({0.,0.,distance*.5+1.65});
        return (hoop+web+foot).Transform({aft,cross(normal,aft),normal,center});
    }
    template<class Add> static void plugs(Add add){
        add("charger plug",Graphite,charger(),charging);
        add("switch plug",Graphite,plug(false),switches);
        add("selector plug",Graphite,plug(true),shifting);
    }
    template<class Add> static void supports(Add add){
        const auto support="Illustrative clip on a fixed surface. Mounting detail unknown.";
        add("pocket clip",Sill,clip({1906.,-42.,645.},-right,14.5,-.04),support);
        add("side clip",Sill,clip({2145.,-55.,539.},-right,27.1,-.034),support);
        add("storage clip",Sill,clip({2330.,-55.,539.},up,20.48,0.),support);
    }
};

template<class Tools> struct Harness {
    using Body=typename Tools::Body;
    static Body run(const Loop& poles,double r){
        return Tools::cable(openSpline(poles,6),r,16);
    }
    static Body sleeve(){
        // Straight spans at the breakouts and clips. Pass inside the side
        // pocket, then under the storage box, above and beside the air duct.
        auto core=run({top,top-12.*up,{1837.,-42.,645.},{1860.,-42.,645.},
            {1870.,-42.,645.},audio,selector,{1944.,-42.,645.},{1960.,-42.,645.},
            {1994.,-42.,632.},{2054.,-51.,551.},{2092.,-55.,539.},{2120.,-55.,539.},
            {2200.,-55.,539.},{2260.,-55.,539.},{2320.,-55.,539.},split,rear-15.*aft,rear},jacket);
        return core+cuff<Tools>(top+.5*up,up,chargerR)+cuff<Tools>(audio+5.*up,up,audioR)
            +cuff<Tools>(selector+5.*up,up,selectorR)+cuff<Tools>(split+5.*right,right,keysR)
            +cuff<Tools>(rear+.5*aft,aft,usbR);
    }
    // End the jacket short of each rear reference. Both ends are blank.
    static Body tail(const Loop& poles,double r){
        auto end=Tools::endCap({{0.,-9.},{r-.12,-9.},{r+.86,-8.1},{r+.86,-5.8},
            {r+.38,-5.32},{r+.38,-3.74},{r+.86,-3.21},{r+.86,-.71},
            {r+.22,0.},{0.,0.}},24);
        // Both final tangents lie in the horizontal plane.
        auto axis=normalize(poles.back()-poles[poles.size()-2]);
        return run(poles,r)+end.Transform({cross(axis,up),axis,up,poles.back()+2.*axis});
    }
    template<class Add> static void build(Add add){
        using Parts=Fixtures<Tools>;
        add("sleeve",Seal,sleeve(),"Grouped low-voltage leads only. No circuit or vehicle handoff inferred.");
        Parts::plugs(add);
        const double outlet=chargeU+elbow.x;
        add("charger lead",Seal,run({chargePoint(outlet,chargeW+elbow.z),
            chargePoint(outlet,-29.),chargePoint(outlet,-35.),
            {1840.,-35.,728.},{1837.,-41.,713.},top+17.*up,top+9.*up,top+.5*up},chargerR),charging);
        const V down=dialCentre-alongDeck(up);
        auto lead=[&](bool gear,V middle,V bend,V seat,double r){
            V p=mouth(gear);
            return run({p+bootDepth*down,p+20.*down,p+31.*down,middle,bend,
                        seat+22.*up,seat+14.*up,seat+5.*up},r);
        };
        add("switch lead",Seal,lead(false,{1862.,-4.,692.},{1879.,-42.,677.},audio,audioR),switches);
        add("selector lead",Seal,lead(true,{1898.,-5.,688.},{1928.,-41.,677.},selector,selectorR),shifting);
        add("rear USB tail",Seal,tail({rear+.5*aft,rear+9.*aft,rear+17.*aft,{2464.,-53.,543.},
            {2472.,-46.,560.},usb-16.*aft,usb-10.*aft,usb-2.*aft},usbR),
            "SJ 1001860P p. 117. Stops short of the rear port case. No socket location known.");
        // Angle back toward the trim after rounding the air elbow. A straight
        // tail here would finish at the outer edge of the switch surround.
        add("rear switch tail",Seal,tail({split+5.*right,split+14.*right,split+21.*right,
            {2380.,-20.,539.},{2415.,-12.,539.},{2430.,3.,545.},{2432.,43.,555.},
            {2451.,53.,561.5},keys-18.*towardPanel,keys-10.*towardPanel,keys-2.*towardPanel},keysR),
            "SJ 1001860P p. 105. Optional rear switch trim only. Stops short of the panel.");
        Parts::supports(add);
    }
};

struct LoomMesh : mounts::MeshTools {
    static Body cable(const Loop& path,double r,int sides){return tube(path,r,sides);}
    static Body endCap(const Poly& profile,int sides){return revolved(profile,sides);}
};
inline void append(Model& m){
    auto add=[&](const std::string& name,Mat mat,Solid part,const std::string& basis){
        auto clean=part.WithPrecision(5.e-6).RemoveDegenerates().WithPrecision(part.GetPrecision());
        m.add("Centre console","Loom "+name,mat,clean,Print::Skip,
              "Estimated console bundle. GR-474462 covers the assembly. "+basis);
    };
    Harness<LoomMesh>::build(add);
}
} // namespace p2::tunnel::loom
