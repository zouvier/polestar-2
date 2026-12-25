#pragma once

#include "p2/surface.hpp"
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// One layout for portable Manifold and optional native B-rep outputs.
// Every number below is an exterior modelling choice in installed mm.
namespace p2::pack_design {
// Geometry in installed vehicle millimetres. Sparse photographic landmarks
// constrain the high points and the silhouette only. All sections, gauges,
// local returns and clearances are illustrative. No locating patterns.
constexpr double bed=182.5;
constexpr double rim=244.5;
constexpr double top=251.0;

// Keep the corners and signed inset. The portable kernel evaluates the
// original polygon chords. The native kernel keeps the tangent arcs.
struct Outline {
    Poly corners;
    double radius;
    int subdivisions=0; // Positive for the rounded rectangle sampler only.
    double inset=0;
};
inline Outline rect(double x0,double y0,double x1,double y1,double r,int n=5){
    return {{{x0,y0},{x1,y0},{x1,y1},{x0,y1}},r,n};
}
inline Outline fillet(Poly p,double r){
    return {std::move(p),r};
}
inline Outline offset(Outline p,double d){
    p.inset+=d;
    return p;
}
inline double edgeRoll(double t){return std::min(.8,t*.35);}
inline double beadRadius(double width,double h){return .4*std::min(width,h);}

// Circular fillets at the corners of a counterclockwise polygon, including
// re-entrant corners. Each tangent pair has to fit its own straight segment.
template<class F> inline void corners(Poly p,double r,F add) {
    double area=0;
    for(size_t i=0;i<p.size();++i)area+=cross(p[i],p[(i+1)%p.size()]);
    if(area<0)std::reverse(p.begin(),p.end());
    for(size_t i=0,n=p.size();i<n;++i){
        P u=normalize(p[i]-p[(i+n-1)%n]),v=normalize(p[(i+1)%n]-p[i]);
        double angle=std::atan2(cross(u,v),dot(u,v));
        P next=normalize(p[(i+2)%n]-p[(i+1)%n]);
        double turn=std::atan2(cross(v,next),dot(v,next));
        if(r*(std::abs(std::tan(angle*.5))+std::abs(std::tan(turn*.5)))>=length(p[(i+1)%n]-p[i]))
            throw std::logic_error("Corner fillets overlap");
        double radius=std::copysign(r,angle);
        P a=p[i]-u*(radius*std::tan(angle*.5));
        P center=a+P{-u.y,u.x}*radius;
        add(a,center,P{-u.y,u.x},angle);
    }
}

inline Poly chordInset(const Poly& p,double d){
    Poly q;
    for(size_t i=0,n=p.size();i<n;++i){
        P u=normalize(p[i]-p[(i+n-1)%n]),v=normalize(p[(i+1)%n]-p[i]);
        P t=normalize(u+v);
        q.push_back(p[i]+P{-t.y,t.x}*(d/dot(t,u)));
    }
    return q;
}

// A press occupies a hole in a flat. A second press can start on its
// crown, including a depression or a return to the parent height.
struct Draw {
    Outline edge;
    double rise,root,crown,angle;
    std::vector<Draw> detail{};
    double run()const{
        double a=angle*deg;
        return (root+crown)*std::tan(a*.5)+std::abs(rise)/std::tan(a);
    }
    struct Bend {
        double side,a,r,s,w,level,base;
        P foot(double b)const{return {r*std::sin(b),base+side*r*(1.-std::cos(b))};}
        P crest(double b)const{return {w-s*std::sin(b),level-side*s*(1.-std::cos(b))};}
    };
    Bend section(double z,double back) const {
        double side=rise>0?1.:-1.,a=angle*deg;
        double r=root+side*back,s=crown-side*back;
        if(r<=0||s<=0||std::abs(rise)<=(r+s)*(1.-std::cos(a)))
            throw std::logic_error("Invalid draw section");
        return {side,a,r,s,run(),z+rise,z};
    }
};
using Draws=std::vector<Draw>;
inline Poly symmetric(Poly right){
    for(int i=int(right.size())-1;i>=0;--i)right.emplace_back(right[i].x,-right[i].y);
    return right;
}

struct Slope {
    double y=0,x=0,drop=0,span=1;
    double at(double station)const{return y-(station-x)*drop/span;}
};
struct Tube {
    Outline section;
    double x0,x1;
};

template<class Kernel> struct Design : Kernel {
    using Solid=typename Kernel::Body;
    using Kernel::mirror;
    using Kernel::turnX;
    using Kernel::sectionPrism;
    using Kernel::channel;
    using Kernel::inclined;
    using Kernel::box;
    using Kernel::ovalBox;
    using Kernel::roundedPlate;
    using Kernel::curvedPlate;
    using Kernel::pressing;
    using Kernel::bead;
    using Kernel::finishTray;

    static Outline footprint(){
        return fillet(symmetric({{1432,169},{1516,169},{1516,684},{2325,684},
                                 {2325,608},{2730,562},{3254,506}}),34.);
    }
    static Solid tray(const Outline& plan){
        // Continuous open basin, including the two local rises over the
        // existing aft shield returns. These scallops are packaging choices.
        constexpr double t=4.5;
        auto s=pressing(plan,rim,t,{{offset(plan,15.),bed+t-rim,6.,8.,89.}});
        auto boss=roundedPlate(rect(3122,361,3296,451,29,9),184.,228.5,12.);
        boss=boss^box({3120.,403.,205.},{232.,200.,100.});
        auto slot=roundedPlate(rect(3127,366,3291,446,24,9),130.,223.5,7.);
        return finishTray((s+boss+mirror(boss))-slot-mirror(slot));
    }

    static Solid sideRail(){
        auto rail=channel(fillet({{669,183.5},{685,183.5},{685,228.5},{681,233.5},
                                  {669,233.5}},2.),1544,2406);
        for(double z:{186.,209.})
            rail=rail-channel(rect(671.5,z,682.5,z+20.,1.8),1540,2410);
        return rail;
    }
    static Solid outerLip(){
        // Split across the vertical undertray return. The low wing passes
        // below the digital inner sill. No hole or fastener interpretation.
        auto profile=fillet({{694,184},{743,184},{743,191},{737,191},
                             {737,196},{694,196}},1.2);
        auto lip=channel(profile,1544,2406);
        for(double y:{696.,717.})lip=lip-channel(rect(y,186.,y+18.,194.,1.3),1540,2410);
        return lip;
    }
    static Solid rearRail(){
        std::vector<Tube> cuts;
        for(double z:{187.,211.})cuts.push_back({rect(3.,z,21.,z+20.,2.),2742,3244});
        return inclined({rect(0.,184.,24.,234.,2.8),2749,3238},cuts,{548.,2730.,56.,524.});
    }

    // The exposed channels change depth twice alongside the low pockets.
    static Solid shoulderRail(){
        auto s=channel(rect(597.,184.,667.,232.,3.),2358.,2406.);
        for(double z:{187.,209.})for(double y:{600.,633.})
            s=s-channel(rect(y,z,y+30.,z+19.,2.),2350.,2412.);
        return s;
    }
    static Solid waistRail(){
        auto edge=fillet({{0,185},{22,185},{22,193},{25,197},
                               {25,221},{22,225},{22,234},{0,234}},2.);
        return inclined({edge,2410.,2745.},{{rect(3.,188.,19.,231.,2.),2400.,2750.}},
                        {594.,2325.,46.,405.});
    }

    static Solid tailRail(){
        // Transverse hollow section. Continue the two aft baffle reliefs.
        auto s=sectionPrism(rect(3240.,184.,3254.,238.,2.),-503.,503.);
        for(double z:{186.5,212.})
            s=s-sectionPrism(rect(3242.5,z,3251.5,z+23.,1.4),-510.,510.);
        auto slot=roundedPlate(rect(3200,366,3290,446,19.),145.,224.,7.);
        return s-slot-mirror(slot);
    }

    static Outline beadPath(){
        // The forward shoulder changes width near the first bridge.
        return fillet({{1684,180},{1831,180},{1870,208},{2153,208},{2257,294},
                       {2257,599},{1916,599},{1857,577},{1684,577}},32.);
    }
    // Keep the outer perimeter and the broad stamped seat. The observed
    // longitudinal break sits up on the shoulder, returning at both ends.
    // Heights and overlap are modelling choices, not measured interfaces.
    static constexpr double shoulder=295.;
    static Solid forward(){
        auto cover=fillet({{1525,70},{2311,70},{2311,679},{1525,679}},23.);
        Draws relief;
        for(double y:{258.,343.,428.,513.})
            relief.push_back({rect(1608,y-15,1679,y+15,13.),9.,3.,5.,62.});
        for(double y:{272.,347.,422.,497.})
            relief.push_back({rect(1807,y-11,1894,y+11,10.),4.,2.2,3.2,49.});
        relief.push_back({rect(2031,281,2084,499,24.),-4.5,4.,3.,47.});
        relief.push_back({rect(2134,326,2201,541,22.),-3.5,3.5,3.,43.});
        auto blank=pressing(cover,top,2.4,{{rect(1555,86,2297,662,32.),
                                           shoulder-top,4.,10.,76.,relief}});
        auto trim=fillet({{1500,174},{1580,174},{1632,134},{2360,134},
                          {2360,720},{1500,720}},20.);
        return blank^roundedPlate(trim,200.,335.,1.);
    }

    static Solid bridge(){
        Draws ribs;
        for(double y:{285.,405.,494.})
            ribs.push_back({rect(1920,y-11.,1944,y+11.,9.),3.7,2.,3.,46.});
        return pressing(rect(1899,227,1965,551,19.),299.,2.6,
                        {{rect(1904,233,1960,534,17.),23.,3.,5.,79.,ribs}});
    }
    static Solid leadingEdge(){
        return sectionPrism(fillet({{1481,235},{1508,235},{1508,196},{1511,196},
                                    {1511,238},{1481,238}},1.25),207.,675.);
    }

    static Solid pocket(bool right){
        // The two upper panels have different pressings. No terminal or
        // through-interface location is inferred from the coloured projection.
        auto cover=fillet({{2315,134},{2707,134},{2707,558},{2315,601}},22.);
        Draws marks;
        for(double y:{169.,515.})
            marks.push_back({rect(2367,y-11,2653,y+11,10.),3.,2.,3.,44.});
        if(right){
            marks.push_back({rect(2416,278,2614,476,60.),6.,2.,4.,58.});
            marks.push_back({rect(2366,240,2647,265,11.),-3.,3.,2.,44.});
        }else{
            marks.push_back({rect(2372,197,2489,491,23.),4.,2.,3.,48.});
            marks.push_back({rect(2510,211,2555,484,20.),-4.,3.5,2.,50.});
            marks.push_back({rect(2571,218,2657,486,25.),-3.,3.,2.,44.});
        }
        return pressing(cover,top,2.2,{{fillet({{2335,146},{2694,146},{2694,544},
                                                 {2335,584}},19.),-8.,4.,3.,58.,marks}});
    }
    static Solid raisedPocket(){
        return pressing(rect(2440,306,2590,454,44.),256.5,2.5,
                        {{rect(2452,319,2578,441,37.),18.,3.,7.,74.,
                          {{rect(2475,338,2537,422,23.),-13.,4.,3.,68.}}}});
    }

    static Solid spine(){
        auto contour=fillet(symmetric({{1435,165},{1570,164},{1632,147},{2246,147},
                                        {2271,128},{2788,128}}),14.);
        auto ridge=rect(1455,-114,2880,114,58.,12);
        Draw inner{rect(1510,-66,2825,66,34.),13.,3.,6.,63.};
        for(double x:{1750.,2150.,2450.})
            inner.detail.push_back({rect(x,-37,x+76,37,14.),-3.5,3.5,3.,46.});
        // Combine the two outer draws and subtract BOTH offset cavities.
        // A simple union of thin shells leaves two internal curtains.
        auto form=[&](double t){
            auto tunnel=Kernel::die(rect(1410,-206,2920,206,22.),top,t,
                {ridge,147.,5.,27.,86.,{inner}},205.-t);
            auto lap=Kernel::die(rect(1518,-242,2335,242,18.),247.,t,
                {rect(1547,-213,2304,213,32.),shoulder+3.6-247.,4.,10.,76.},212.-t);
            return tunnel+lap;
        };
        return (form(0.)-form(2.7))^roundedPlate(contour,227.,435.,2.);
    }
    static Solid spineRail(){
        // A distinct flanged section over the centre flat.
        return channel(fillet({{-63,412.5},{-60.5,412.5},{-60.5,421.5},{60.5,421.5},
                               {60.5,412.5},{63,412.5},{63,424},{-63,424}},1.),1570,2644);
    }

    static Solid transition(){
        // A thin return along the arched opening, following the outer spine.
        // Deliberate reveal around the spine. No assumption of a sealed assembly.
        return channel(fillet({{113,253},{130,253},{130,409},{126,412.5},
                               {62,412.5},{62,406},{69,401},{83,400},{95,394},
                               {103,381},{108,358},{112,270}},1.35),2742.,2745.5);
    }

    static Solid deck(){
        auto flange=fillet(symmetric({{2712,557},{3248,499}}),26.);
        auto shoulder=fillet(symmetric({{2730,507},{3231,476}}),85.);
        Draws patterns{{rect(3020,-114,3169,114,30.),-7.,4.,4.,53.}};
        for(double y:{-232.,232.})
            patterns.push_back({rect(3028,y-108,3063,y+108,16.),-4.,4.,3.,45.});
        auto s=pressing(flange,top,2.9,{{shoulder,167.,8.,31.,86.,patterns}});
        // The cropped spine slips below this arch, preserving the continuous
        // raised outline and the two distinct open undersides.
        return s-box({2700,0,300},{184.,264.,228.});
    }

    // Long, open, arched end covers. The bright seam separates the curled upper
    // case from the shallow lower frame. Use tangent-aligned XZ rolls to keep
    // the arch visible all the way to both ends.
    static Poly roofLine(){
        return openSpline(Poly{{2777,449},{2777,465},{2784,472},{2808,475},
                                {2823,494},{2845,504},{2870,508},{2901,505},
                                {2931,497},{2967,481},{2983,472},{3001,471},
                                {3004,465},{3004,449}},5);
    }
    static Solid cowl(){
        constexpr double t=3.2;
        auto arch=roofLine();
        std::reverse(arch.begin(),arch.end());
        auto back=chordInset(arch,t);
        // The cavity extends past the lip to leave the mouth open.
        back.front().y=430.;back.back().y=430.;
        auto roof=turnX(curvedPlate(arch,false,-366.,-54.,4.3));
        auto hollow=turnX(curvedPlate(back,false,-366.+t,-54.-t,1.2));
        auto lip=roundedPlate(rect(2766,44,3016,376,17.),445.5,454.5,2.);
        return (lip+roof)-hollow;
    }
    static Solid crownPad(double x0,double x1,double y0,double y1,double rise){
        auto line=roofLine();
        auto z=[&](double x){
            for(size_t i=1;i<line.size();++i)if(line[i].x>=x)
                return mix(line[i-1].y,line[i].y,(x-line[i-1].x)/(line[i].x-line[i-1].x));
            throw std::logic_error("Outside the aft crown");
        };
        Poly pad{{x0,z(x0)+1.}};
        for(auto p:line)if(p.x>x0+1.5&&p.x<x1-1.5)pad.emplace_back(p.x,p.y+1.);
        pad.emplace_back(x1,z(x1)+1.);
        for(int i=int(pad.size())-1;i>=0;--i)pad.emplace_back(pad[i].x,pad[i].y+rise);
        return turnX(curvedPlate(pad,true,-y1,-y0,.65));
    }
    static Solid crossLink(){
        return pressing(rect(2769,-41,3015,41,18.),451.,3.,
                        {{rect(2779,-37,3005,37,24.),39.,4.,8.,81.,
                          {{rect(2830,-16,2900,16,12.),-6.,4.,3.,52.}}}});
    }

    // Rolled edge detail and open outboard frame on the observed end faces.
    // The right extension is intentionally blind and has no mating geometry.
    static Solid endFrame(){
        auto edge=fillet({{2794,456},{2986,456},{2986,468},{2965,469},
                           {2927,486},{2855,492},{2824,477},{2794,468}},5.);
        return turnX(bead(edge,-373.5,4.,6.));
    }
    static Solid endExtension(){
        auto edge=fillet({{2779,446},{2937,446},{2937,478},{2897,491},{2843,491},{2779,470}},11.);
        auto inside=offset(edge,3.5);
        return turnX(roundedPlate(edge,-427.,-378.,3.)-roundedPlate(inside,-423.,-376.,1.));
    }

    template<class Emit> static void build(Emit add){
        auto both=[&](const std::string& title,Mat mat,const Solid& shape){
            add(title+" R",mat,shape);
            add(title+" L",mat,mirror(shape));
        };
        auto plan=footprint();
        add("Battery tray",Chrome,tray(plan));
        add("Perimeter seal",Seal,bead(offset(plan,3.),245.3,10.,2.1));
        both("Forward side extrusion",Chrome,sideRail());
        both("Forward outer lip",Chrome,outerLip());
        both("Shoulder extrusion",Chrome,shoulderRail());
        both("Footwell side channel",Graphite,waistRail());
        both("Aft side extrusion",Chrome,rearRail());
        add("Aft return",Chrome,tailRail());

        both("Leading return",Alloy,leadingEdge());
        both("Forward cover",Black,forward());
        both("Forward rim bead",Seal,bead(beadPath(),296.,17.,12.));
        both("Forward bridge",Alloy,bridge());
        add("Footwell cover L",Black,mirror(pocket(false)));
        add("Footwell cover R",Black,pocket(true));
        add("Pocket collar R",Chrome,bead(rect(2430,295,2600,462,48.),250.,12.,3.));
        add("Pocket top relief R",Graphite,raisedPocket());
        add("Pocket strip L",Graphite,roundedPlate(rect(2389,-432,2475,-404,4.),248.,249.5,.5));
        add("Pocket strip R",Graphite,roundedPlate(rect(2535,194,2621,222,4.),244.,245.5,.5));
        add("Spine top cover",Black,spine());
        add("Spine ridge",Graphite,spineRail());

        add("Spine top band",Seal,channel(fillet({{-80,403},{-80,418},{80,418},{80,403},
                                                 {77.5,403},{77.5,415.5},{-77.5,415.5},
                                                 {-77.5,403}},1.),2663,2686));
        both("Spine aft return",Seal,transition());
        add("Aft top cover",Black,deck());
        both("Aft reinforcing strip",Graphite,ovalBox({3161,264,426},{18,262,13.},6.));
        both("Aft top plate",Chrome,roundedPlate(rect(3076,169,3146,403,12.),419.,421.5,1.));
        both("Aft top pad",Seal,roundedPlate(rect(3104,276,3138,310,4.),422.5,430.,1.5));
        both("Aft saddle",Graphite,bead(rect(2798,76,3004,351,25.),419.5,18.,16.));
        both("Aft upper seam",Chrome,bead(rect(2767,45,3015,375,18.),436.5,16.,8.));
        both("Aft top arch",Alloy,cowl());
        both("Aft arch flange",Chrome,endFrame());
        both("Aft arch inner bead",Chrome,crownPad(2800,2986,63,72,3.));
        both("Aft arch outer bead",Chrome,crownPad(2800,2986,347,356,3.));
        add("Aft arch extension R",Graphite,endExtension());
        both("Aft inboard pad",Seal,crownPad(2935,2970,224,263,6.));
        both("Aft outboard pad",Seal,crownPad(2860,2897,304,344,5.));
        both("Aft top patch",Chrome,crownPad(2854,2890,142,202,2.));
        add("Aft arch link",Chrome,crossLink());

        // Eleven small heads visible along the outer edge of each black
        // forward lid. The bright rail lies farther outboard. No openings,
        // shanks or drive geometry. The pitch is a visual average and the
        // circular relief suggests the observed highlight and shadow.
        const Poly face={{0.,.5},{6.15,.5},{6.8,.95},{6.8,1.65},{6.35,2.1},
                         {4.7,2.1},{4.7,3.25},{4.1,3.8},{2.4,3.8},
                         {1.85,3.2},{0.,3.2}};
        for(int i=0;i<11;++i){
            auto label=std::string("Forward rim head ")+(i<9?"0":"")+std::to_string(i+1);
            both(label,Alloy,Kernel::rimHead({1554.+74.*i,670.5,top},face));
        }
    }
};
} // namespace p2::pack_design
